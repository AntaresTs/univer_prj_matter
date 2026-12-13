/**
 * @file RobotArmController.ino
 * @brief Прошивка контроллера робо-руки на базе Arduino Nano и PCA9685.
 * @details Реализует управление сервоприводами через джойстик или UART команды.
 *          Поддерживает динамическое изменение I2C адреса, проверку целостности
 *          команд через XOR checksum, и аппаратное прерывание для опроса джойстика.
 * @version 3.2
 * @date 2026-12-14
 */

#include <Wire.h>
#include <EEPROM.h>
#include <avr/wdt.h>
#include <Adafruit_PWMServoDriver.h>

/** @brief Позиция в EEPROM для хранения I2C адреса PCA9685. */
#define EEPROM_ADDR_POS 0

/** @brief Дефолтный I2C адрес PCA9685 при первом запуске. */
#define DEFAULT_I2C_ADDR 0x42

/** @brief Максимальное количество аргументов в одной команде. */
#define MAX_ARGS 5

/** @brief Размер буфера для приема UART команд. */
#define BUF_SIZE 64

/** @brief Указатель на объект драйвера PCA9685. */
Adafruit_PWMServoDriver* pwm = nullptr;

/** @brief Текущий I2C адрес устройства PCA9685. */
uint8_t i2cAddr = DEFAULT_I2C_ADDR;

/**
 * @struct PotCalib
 * @brief Структура калибровки одного канала сервопривода.
 * @details Содержит все параметры для маппинга аналогового значения
 *          джойстика в длину ШИМ импульса для конкретного сервопривода.
 */
struct PotCalib {
  uint8_t pin;            ///< Пин Arduino для чтения джойстика/кнопки
  int     minVal;         ///< Минимальное сырое значение с аналогового входа (0-1023)
  int     maxVal;         ///< Максимальное сырое значение с аналогового входа (0-1023)
  uint8_t channel;        ///< Номер канала на PCA9685 (0-15)
  int     minPulse;       ///< Минимальная длина импульса в тиках (0-4095)
  int     maxPulse;       ///< Максимальная длина импульса в тиках (0-4095)
};

/** @brief Массив конфигураций для 5 сервоприводов (4 сустава + 1 захват). */
PotCalib pots[] = {
  { A6, 167, 854, 0, 102, 512 }, ///< Серво основания
  { A3, 174, 883, 1, 102, 512 }, ///< Серво #3
  { A2, 796, 101, 2, 102, 512 }, ///< Серво #2 (инвертированное)
  { A1, 150, 838, 3, 102, 512 }, ///< Серво #1
  { 8,  0,   1,   4, 90,  512 }  ///< Серво захвата (кнопка)
};

/** @brief Количество управляемых сервоприводов. */
const uint8_t NUM_SERVOS = sizeof(pots) / sizeof(pots[0]);

/** @brief Флаг режима управления: false = джойстик, true = ПК (UART). */
bool pcControlEnabled = false;

/**
 * @typedef CmdFunc
 * @brief Тип указателя на функцию-обработчик команды.
 * @param argc Количество переданных аргументов.
 * @param argv Массив значений аргументов (целые числа).
 */
typedef void (*CmdFunc)(uint8_t argc, int argv[]);

/**
 * @struct Command
 * @brief Дескриптор команды для диспетчеризации.
 * @details Используется в таблице команд для связывания строкового идентификатора
 *          с функцией-обработчиком и минимальным количеством требуемых аргументов.
 */
struct Command {
  const char* id;       ///< Строковый идентификатор команды (например, "ctrl", "move")
  uint8_t     minArgs;  ///< Минимально необходимое количество аргументов
  CmdFunc     handler;  ///< Указатель на функцию-обработчик
};

// Прототипы функций-обработчиков команд
void cmd_control(uint8_t argc, int argv[]);
void cmd_move(uint8_t argc, int argv[]);
void cmd_read_pwm(uint8_t argc, int argv[]);
void cmd_read_freq(uint8_t argc, int argv[]);
void cmd_reset(uint8_t argc, int argv[]);
void cmd_status(uint8_t argc, int argv[]);
void cmd_addr(uint8_t argc, int argv[]);
void cmd_help(uint8_t argc, int argv[]);

/** 
 * @brief Таблица зарегистрированных команд (Command Dispatch Table).
 * @details Порядок команд в таблице не влияет на производительность,
 *          так как поиск осуществляется линейным перебором.
 */
const Command cmdTable[] = {
  { "ctrl",  1, cmd_control },   ///< Переключение режима управления
  { "move",  2, cmd_move },      ///< Установка позиции сервопривода
  { "rpwm",  1, cmd_read_pwm },  ///< Чтение текущего значения ШИМ
  { "rfreq", 0, cmd_read_freq }, ///< Чтение частоты ШИМ
  { "rst",   0, cmd_reset },     ///< Принудительный ресет МК
  { "stat",  0, cmd_status },    ///< Получение статуса системы
  { "addr",  1, cmd_addr },      ///< Установка I2C адреса
  { "help",  0, cmd_help }       ///< Вывод списка команд
};

/** @brief Количество зарегистрированных команд в таблице. */
const uint8_t CMD_COUNT = sizeof(cmdTable) / sizeof(cmdTable[0]);

/** @brief Статический буфер для приема UART команд (избегает фрагментации кучи). */
char cmdBuffer[BUF_SIZE];

/** @brief Текущий индекс записи в буфер cmdBuffer. */
uint8_t cmdIndex = 0;

/** @brief Флаг прерывания Timer1 для периодического опроса джойстика. */
volatile bool joystickFlag = false;

/** @brief Таймер для периодических фоновых задач (используется millis()). */
unsigned long lastMillis = 0;

/**
 * @brief Инициализация драйвера PCA9685 с указанным I2C адресом.
 * @param addr I2C адрес устройства PCA9685 (0x40-0x4F).
 * @details Освобождает предыдущий объект драйвера (если существует),
 *          создает новый экземпляр и настраивает частоту ШИМ на 50 Гц.
 */
void setupPWM(uint8_t addr) {
  if (pwm) {
    delete pwm;
  }
  pwm = new Adafruit_PWMServoDriver(addr);
  pwm->begin();
  pwm->setPWMFreq(50);
}

/**
 * @brief Инициализация периферии и системных переменных.
 * @details Настраивает последовательный порт, EEPROM, Timer1 для прерываний,
 *          Watchdog для автоматического ресета при зависании.
 */
void setup() {
  wdt_disable();
  
  uint8_t storedAddr = EEPROM.read(EEPROM_ADDR_POS);
  if (storedAddr < 0x40 || storedAddr > 0x4F) {
    storedAddr = DEFAULT_I2C_ADDR;
    EEPROM.update(EEPROM_ADDR_POS, storedAddr);
  }
  i2cAddr = storedAddr;
  
  pinMode(pots[4].pin, INPUT_PULLUP);
  
  Serial.begin(115200);
  setupPWM(i2cAddr);
  
  noInterrupts();
  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1  = 0;
  OCR1A  = 31249;
  TCCR1B |= (1 << WGM12);
  TCCR1B |= (1 << CS11) | (1 << CS10);
  TIMSK1 |= (1 << OCIE1A);
  interrupts();
  
  wdt_enable(WDTO_2S);
  
  delay(10);
  Serial.println("SYS:READY");
}

/**
 * @brief Главный цикл программы.
 * @details Выполняет сброс watchdog, обработку UART команд,
 *          проверку флага прерывания Timer1 и периодические задачи.
 */
void loop() {
  wdt_reset();
  
  processSerial();
  
  if (joystickFlag) {
    joystickFlag = false;
    if (!pcControlEnabled) {
      updateFromJoystick();
    }
  }
  
  unsigned long currentMillis = millis();
  if (currentMillis - lastMillis >= 100) {
    lastMillis = currentMillis;
  }
}

/**
 * @brief Обработчик команды переключения режима управления.
 * @param argc Количество аргументов (должно быть >= 1).
 * @param argv argv[0] = 0 (джойстик) или 1 (ПК).
 * @details Устанавливает флаг pcControlEnabled и отправляет подтверждение в UART.
 */
void cmd_control(uint8_t argc, int argv[]) {
  pcControlEnabled = (argv[0] == 1);
  Serial.print("M:");
  Serial.println(pcControlEnabled ? "PC" : "JOY");
}

/**
 * @brief Обработчик команды движения сервопривода.
 * @param argc Количество аргументов (должно быть >= 2).
 * @param argv argv[0] = номер канала (0-4), argv[1] = значение ШИМ (0-4095).
 * @details Устанавливает указанную позицию для заданного канала с учетом
 *          ограничений из таблицы калибровки. Отправляет подтверждение или ошибку.
 */
void cmd_move(uint8_t argc, int argv[]) {
  uint8_t ch = argv[0];
  int val = argv[1];
  
  if (ch < NUM_SERVOS) {
    int safeVal = constrain(val, pots[ch].minPulse, pots[ch].maxPulse);
    pwm->setPWM(ch, 0, safeVal);
    Serial.print("OK:MOVE "); Serial.print(ch); Serial.print(" "); Serial.println(safeVal);
  } else {
    Serial.println("ERR:CH");
  }
}

/**
 * @brief Обработчик запроса текущего значения ШИМ из регистра PCA9685.
 * @param argc Количество аргументов (должно быть >= 1).
 * @param argv argv[0] = номер канала (0-4).
 * @details Считывает регистры LEDx_OFF_L и LEDx_OFF_H напрямую по I2C,
 *          обеспечивая точную обратную связь о реальном состоянии выхода.
 */
void cmd_read_pwm(uint8_t argc, int argv[]) {
  uint8_t ch = argv[0];
  if (ch < NUM_SERVOS) {
    Wire.beginTransmission(i2cAddr);
    Wire.write(0x08 + (ch * 4));
    Wire.endTransmission(false);
    Wire.requestFrom(i2cAddr, 2);
    
    if (Wire.available() >= 2) {
      uint8_t offL = Wire.read();
      uint8_t offH = Wire.read();
      int pwmValue = offL | (offH << 8);
      Serial.print("R:PWM "); Serial.print(ch); Serial.print(" "); Serial.println(pwmValue);
    } else {
      Serial.println("ERR:I2C");
    }
  }
}

/**
 * @brief Обработчик запроса текущей частоты ШИМ из регистра PRESCALE.
 * @param argc Количество аргументов (не используется).
 * @param argv Массив аргументов (не используется).
 * @details Считывает регистр PRESCALE (0xFE) и вычисляет частоту по формуле:
 *          freq = 25000000 / (4096 * (prescale + 1)).
 */
void cmd_read_freq(uint8_t argc, int argv[]) {
  Wire.beginTransmission(i2cAddr);
  Wire.write(0xFE);
  Wire.endTransmission(false);
  Wire.requestFrom(i2cAddr, 1);
  
  if (Wire.available()) {
    uint8_t prescale = Wire.read();
    float freq = 25000000.0 / (4096.0 * (prescale + 1));
    Serial.print("R:FREQ "); Serial.println(freq, 2);
  }
}

/**
 * @brief Обработчик команды принудительного ресета микроконтроллера.
 * @param argc Количество аргументов (не используется).
 * @param argv Массив аргументов (не используется).
 * @details Отправляет подтверждение и входит в бесконечный цикл,
 *          вызывая срабатывание Watchdog через 2 секунды.
 */
void cmd_reset(uint8_t argc, int argv[]) {
  Serial.println("RST:OK");
  delay(50);
  while(1);
}

/**
 * @brief Обработчик команды получения статуса системы.
 * @param argc Количество аргументов (не используется).
 * @param argv Массив аргументов (не используется).
 * @details Выводит текущий I2C адрес, режим управления и значения
 *          всех каналов (аналоговые входы или статус кнопки).
 */
void cmd_status(uint8_t argc, int argv[]) {
  Serial.print("STAT:ADDR=0x");
  Serial.println(i2cAddr, HEX);
  Serial.print("STAT:MODE=");
  Serial.println(pcControlEnabled ? "PC" : "JOY");
  
  for (uint8_t i = 0; i < NUM_SERVOS; i++) {
    Serial.print("STAT:CH"); Serial.print(i); Serial.print("=");
    if (pots[i].pin >= A0 && pots[i].pin <= A7) {
      int v = analogRead(pots[i].pin);
      int pulse = map(v, pots[i].minVal, pots[i].maxVal, pots[i].minPulse, pots[i].maxPulse);
      Serial.println(constrain(pulse, pots[i].minPulse, pots[i].maxPulse));
    } else {
      Serial.println("BTN");
    }
  }
}

/**
 * @brief Обработчик команды установки нового I2C адреса.
 * @param argc Количество аргументов (должно быть >= 1).
 * @param argv argv[0] - новый адрес (0x40-0x4F).
 * @details Сохраняет адрес в EEPROM и выполняет перезагрузку МК
 *          через Watchdog для применения изменений.
 */
void cmd_addr(uint8_t argc, int argv[]) {
  uint8_t newAddr = (uint8_t)argv[0];
  
  if (newAddr < 0x40 || newAddr > 0x4F) {
    Serial.println("ERR:RANGE");
    return;
  }
  
  EEPROM.update(EEPROM_ADDR_POS, newAddr);
  Serial.print("OK:ADDR 0x");
  Serial.println(newAddr, HEX);
  delay(50);
  
  while(1);
}

/**
 * @brief Обработчик команды вывода списка доступных команд.
 * @param argc Количество аргументов (не используется).
 * @param argv Массив аргументов (не используется).
 * @details Выводит в UART список всех зарегистрированных команд с их
 *          синтаксисом и кратким описанием назначения.
 */
void cmd_help(uint8_t argc, int argv[]) {
  Serial.println("=== AVAILABLE COMMANDS ===");
  Serial.println("ctrl <0|1>      - Switch control mode (0=joystick, 1=PC)");
  Serial.println("move <ch> <val> - Set servo position (ch:0-4, val:0-4095)");
  Serial.println("rpwm <ch>       - Read current PWM value from PCA9685");
  Serial.println("rfreq           - Read current PWM frequency");
  Serial.println("rst             - Force reset microcontroller");
  Serial.println("stat            - Get system status");
  Serial.println("addr <0x40-0x4F>- Set PCA9685 I2C address");
  Serial.println("help            - Show this help message");
  Serial.println("==========================");
}

/**
 * @brief Вычисление XOR checksum для проверки целостности команды.
 * @param str Указатель на строку команды.
 * @param len Длина строки в байтах.
 * @return XOR всех байт строки.
 * @details Используется для верификации команд, полученных по UART.
 *          Формат команды с checksum: "cmd args*XX\n", где XX - hex checksum.
 */
uint8_t calcChecksum(const char* str, uint8_t len) {
  uint8_t checksum = 0;
  for (uint8_t i = 0; i < len; i++) {
    checksum ^= str[i];
  }
  return checksum;
}

/**
 * @brief Побайтовое чтение UART и накопление команды в буфер.
 * @details Читает доступные байты из Serial, накапливает их в cmdBuffer
 *          до символа новой строки, затем вызывает executeCommand().
 *          Поддерживает опциональную проверку XOR checksum.
 */
void processSerial() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    
    if (c == '\n' || c == '\r') {
      if (cmdIndex > 0) {
        cmdBuffer[cmdIndex] = '\0';
        
        char* asterisk = strchr(cmdBuffer, '*');
        if (asterisk != nullptr) {
          *asterisk = '\0';
          uint8_t receivedChecksum = strtol(asterisk + 1, nullptr, 16);
          uint8_t calculatedChecksum = calcChecksum(cmdBuffer, strlen(cmdBuffer));
          
          if (receivedChecksum == calculatedChecksum) {
            executeCommand(cmdBuffer);
          } else {
            Serial.println("ERR:CSM");
          }
        } else {
          executeCommand(cmdBuffer);
        }
        
        cmdIndex = 0;
      }
    } else {
      if (cmdIndex < BUF_SIZE - 1) {
        cmdBuffer[cmdIndex++] = c;
      }
    }
  }
}

/**
 * @brief Диспетчеризация и выполнение команды.
 * @param str Указатель на нуль-терминированную строку команды (без checksum).
 * @details Ищет команду в cmdTable по строковому идентификатору, парсит
 *          аргументы в массив int и вызывает соответствующий обработчик
 *          через указатель функции.
 */
void executeCommand(char* str) {
  const Command* matchedCmd = nullptr;
  
  for (uint8_t i = 0; i < CMD_COUNT; i++) {
    uint8_t cmdLen = strlen(cmdTable[i].id);
    if (strncmp(str, cmdTable[i].id, cmdLen) == 0 && 
        (str[cmdLen] == ' ' || str[cmdLen] == '\0')) {
      matchedCmd = &cmdTable[i];
      break;
    }
  }

  if (!matchedCmd) {
    Serial.println("ERR:UNK");
    return;
  }

  int argv[MAX_ARGS];
  uint8_t argc = 0;
  char* ptr = str + strlen(matchedCmd->id);
  
  while (*ptr != '\0' && argc < MAX_ARGS) {
    while (*ptr == ' ') ptr++;
    if (*ptr == '\0') break;

    int val = 0;
    bool isNegative = false;
    if (*ptr == '-') {
      isNegative = true;
      ptr++;
    }
    while (*ptr >= '0' && *ptr <= '9') {
      val = val * 10 + (*ptr - '0');
      ptr++;
    }
    argv[argc++] = isNegative ? -val : val;
  }

  if (argc < matchedCmd->minArgs) {
    Serial.print("ERR:ARG "); Serial.println(matchedCmd->id);
  } else {
    matchedCmd->handler(argc, argv);
  }
}

/**
 * @brief Обработчик прерывания Timer1 (срабатывает каждые 20 мс).
 * @details Устанавливает флаг joystickFlag для периодического опроса
 *          джойстика в главном цикле loop().
 */
ISR(TIMER1_COMPA_vect) {
  joystickFlag = true;
}

/**
 * @brief Обновление позиций сервоприводов на основе аналоговых входов джойстика.
 * @details Вызывается из loop() только когда pcControlEnabled == false.
 *          Читает аналоговые значения, маппит их в диапазон ШИМ и отправляет
 *          в PCA9685. Также обрабатывает кнопку захвата.
 */
void updateFromJoystick() {
  for (uint8_t i = 0; i < NUM_SERVOS; i++) {
    if (pots[i].pin >= A0 && pots[i].pin <= A7) {
      int v = analogRead(pots[i].pin);
      int pulse = map(v, pots[i].minVal, pots[i].maxVal, pots[i].minPulse, pots[i].maxPulse);
      pwm->setPWM(pots[i].channel, 0, constrain(pulse, pots[i].minPulse, pots[i].maxPulse));
    }
  }
  
  int button = digitalRead(pots[4].pin);
  int half = (pots[4].minPulse + pots[4].maxPulse) / 2;
  pwm->setPWM(4, 0, (button == LOW) ? half : pots[4].minPulse * 2);
}