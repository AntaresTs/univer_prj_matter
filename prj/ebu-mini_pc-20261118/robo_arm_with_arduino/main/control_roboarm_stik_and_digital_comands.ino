#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x42);

// --- 1. Конфигурация сервоприводов ---
struct PotCalib {
  uint8_t pin;
  int minVal, maxVal;
  uint8_t channel;
  int minPulse, maxPulse;
};

PotCalib pots[] = {
  { A6, 167, 854, 0, 102, 512 },
  { A3, 174, 883, 1, 102, 512 },
  { A2, 796, 101, 2, 102, 512 },
  { A1, 150, 838, 3, 102, 512 },
  { 8,  0,   1,   4, 90,  512 }
};
const uint8_t NUM_SERVOS = sizeof(pots) / sizeof(pots[0]);

bool pcControlEnabled = false;

// --- 2. Архитектура таблицы команд ---
#define MAX_ARGS 5
typedef void (*CmdFunc)(uint8_t argc, int argv[]);

struct Command {
  const char* id;       // Идентификатор команды (1-2 символа, например "c", "mv")
  uint8_t     minArgs;  // Минимальное количество аргументов
  CmdFunc     handler;  // Указатель на функцию
};

// Объявления функций-обработчиков
void cmd_control(uint8_t argc, int argv[]);
void cmd_move(uint8_t argc, int argv[]);
void cmd_read_pwm(uint8_t argc, int argv[]);
void cmd_read_freq(uint8_t argc, int argv[]);

// РЕЕСТР КОМАНД (Легко добавлять новые)
const Command cmdTable[] = {
  {"c",  1, cmd_control},    // c 1 (вкл ПК), c 0 (вкл джойстик)
  {"mv", 2, cmd_move},       // mv <channel> <value>  (или mv 1 2 4 как в примере)
  {"rp", 1, cmd_read_pwm},   // rp <channel> (запросить текущий ШИМ канала)
  {"rf", 0, cmd_read_freq}   // rf (запросить частоту PCA9685)
};
const uint8_t CMD_COUNT = sizeof(cmdTable) / sizeof(cmdTable[0]);

// --- 3. Парсер и буфер ---
#define BUF_SIZE 40
char cmdBuffer[BUF_SIZE];
uint8_t cmdIndex = 0;

void setup() {
  pinMode(pots[4].pin, INPUT_PULLUP);
  Serial.begin(115200); // Высокая скорость для бинарных/потоковых данных
  
  pwm.begin();
  pwm.setPWMFreq(50);
  delay(10);
  Serial.println("SYS:READY");
}

void loop() {
  processSerial();
  
  if (!pcControlEnabled) {
    updateFromJoystick();
  }
  delay(15);
}

// --- 4. Обработчики команд (Реализация) ---

// Переключение режима
void cmd_control(uint8_t argc, int argv[]) {
  pcControlEnabled = (argv[0] == 1);
  Serial.print("M:");
  Serial.println(pcControlEnabled ? "PC" : "JOY");
}

// Управление серво. Поддерживает как "mv 0 300", так и "mv 1 2 4" (игнорируя лишнее или используя как нужно)
void cmd_move(uint8_t argc, int argv[]) {
  if (argc >= 2) {
    uint8_t ch = argv[0];
    int val = argv[1];
    
    if (ch < NUM_SERVOS) {
      int safeVal = constrain(val, pots[ch].minPulse, pots[ch].maxPulse);
      pwm.setPWM(ch, 0, safeVal);
      Serial.print("OK:MV "); Serial.print(ch); Serial.print(" "); Serial.println(safeVal);
    } else {
      Serial.println("ERR:CH");
    }
  }
}

// Чтение текущего значения ШИМ из регистра PCA9685 (Обратная связь)
void cmd_read_pwm(uint8_t argc, int argv[]) {
  uint8_t ch = argv[0];
  if (ch < NUM_SERVOS) {
    // Читаем напрямую из I2C регистров PCA9685
    // Регистры LEDx_ON_L находятся по адресу 0x06 + (ch * 4)
    // Регистры LEDx_OFF_L находятся по адресу 0x08 + (ch * 4)
    Wire.beginTransmission(0x42);
    Wire.write(0x08 + (ch * 4)); // Читаем OFF_L (младший байт значения)
    Wire.endTransmission(false);
    Wire.requestFrom(0x42, 2);   // Запрашиваем 2 байта (OFF_L и OFF_H)
    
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

// Чтение частоты из регистра PRESCALE
void cmd_read_freq(uint8_t argc, int argv[]) {
  Wire.beginTransmission(0x42);
  Wire.write(0xFE); // Регистр PRESCALE
  Wire.endTransmission(false);
  Wire.requestFrom(0x42, 1);
  
  if (Wire.available()) {
    uint8_t prescale = Wire.read();
    // Формула частоты: 25000000 / (4096 * (prescale + 1))
    float freq = 25000000.0 / (4096.0 * (prescale + 1));
    Serial.print("R:FREQ "); Serial.println(freq, 2);
  }
}

// --- 5. Движок парсинга (Легковесный, без String) ---
void processSerial() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (cmdIndex > 0) {
        cmdBuffer[cmdIndex] = '\0';
        executeCommand(cmdBuffer);
        cmdIndex = 0;
      }
    } else {
      if (cmdIndex < BUF_SIZE - 1) {
        cmdBuffer[cmdIndex++] = c;
      }
    }
  }
}

void executeCommand(char* str) {
  // 1. Находим команду в таблице
  const Command* matchedCmd = nullptr;
  for (uint8_t i = 0; i < CMD_COUNT; i++) {
    // Простое сравнение без тяжелого strcmp
    if (str[0] == cmdTable[i].id[0] && str[1] == cmdTable[i].id[1]) {
      matchedCmd = &cmdTable[i];
      break;
    }
  }

  if (!matchedCmd) {
    Serial.println("ERR:UNK");
    return;
  }

  // 2. Парсим аргументы
  int argv[MAX_ARGS];
  uint8_t argc = 0;
  
  char* ptr = str;
  // Пропускаем саму команду (1 или 2 символа)
  ptr += (matchedCmd->id[1] == '\0') ? 1 : 2; 

  while (*ptr != '\0' && argc < MAX_ARGS) {
    // Пропускаем пробелы
    while (*ptr == ' ') ptr++;
    if (*ptr == '\0') break;

    // Парсим число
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

  // 3. Проверка и вызов
  if (argc < matchedCmd->minArgs) {
    Serial.print("ERR:ARG "); Serial.println(matchedCmd->id);
  } else {
    matchedCmd->handler(argc, argv);
  }
}

// --- 6. Логика джойстика ---
void updateFromJoystick() {
  for (uint8_t i = 0; i < NUM_SERVOS; i++) {
    if (pots[i].pin >= A0 && pots[i].pin <= A7) {
      int v = analogRead(pots[i].pin);
      int pulse = map(v, pots[i].minVal, pots[i].maxVal, pots[i].minPulse, pots[i].maxPulse);
      pwm.setPWM(pots[i].channel, 0, constrain(pulse, pots[i].minPulse, pots[i].maxPulse));
    }
  }
  
  int button = digitalRead(pots[4].pin);
  int half = (pots[4].minPulse + pots[4].maxPulse) / 2;
  pwm.setPWM(4, 0, (button == LOW) ? half : pots[4].minPulse * 2);
}
