/**
 * @file RobotArmController.ino
 * @brief Прошивка контроллера робо-руки на базе Arduino Nano и PCA9685.
 * @version 3.1
 * @date 2026-12-14
 */

#include <Wire.h>
#include <EEPROM.h>
#include <avr/wdt.h>
#include <Adafruit_PWMServoDriver.h>

/** @brief EEPROM адрес для хранения I2C адреса PCA9685. */
#define EEPROM_ADDR_POS 0

/** @brief Дефолтный I2C адрес PCA9685. */
#define DEFAULT_I2C_ADDR 0x42

/** @brief Указатель на объект драйвера PCA9685. */
Adafruit_PWMServoDriver* pwm = nullptr;

/** @brief Текущий I2C адрес устройства. */
uint8_t i2cAddr = DEFAULT_I2C_ADDR;

/**
 * @struct PotCalib
 * @brief Конфигурация канала сервопривода.
 */
struct PotCalib {
  uint8_t pin;
  int     minVal;
  int     maxVal;
  uint8_t channel;
  int     minPulse;
  int     maxPulse;
};

/** @brief Конфигурация сервоприводов. */
PotCalib pots[] = {
  { A6, 167, 854, 0, 102, 512 },
  { A3, 174, 883, 1, 102, 512 },
  { A2, 796, 101, 2, 102, 512 },
  { A1, 150, 838, 3, 102, 512 },
  { 8,  0,   1,   4, 90,  512 }
};

const uint8_t NUM_SERVOS = sizeof(pots) / sizeof(pots[0]);

bool pcControlEnabled = false;

#define MAX_ARGS 5

typedef void (*CmdFunc)(uint8_t argc, int argv[]);

/**
 * @struct Command
 * @brief Дескриптор команды.
 */
struct Command {
  const char* id;
  uint8_t     minArgs;
  CmdFunc     handler;
};

void cmd_control(uint8_t argc, int argv[]);
void cmd_move(uint8_t argc, int argv[]);
void cmd_read_pwm(uint8_t argc, int argv[]);
void cmd_read_freq(uint8_t argc, int argv[]);
void cmd_reset(uint8_t argc, int argv[]);
void cmd_status(uint8_t argc, int argv[]);
void cmd_addr(uint8_t argc, int argv[]);

/** @brief Таблица команд. */
const Command cmdTable[] = {
  { "ctrl",  1, cmd_control },
  { "move",  2, cmd_move },
  { "rpwm",  1, cmd_read_pwm },
  { "rfreq", 0, cmd_read_freq },
  { "rst",   0, cmd_reset },
  { "stat",  0, cmd_status },
  { "addr",  1, cmd_addr }
};

const uint8_t CMD_COUNT = sizeof(cmdTable) / sizeof(cmdTable[0]);

#define BUF_SIZE 64
char cmdBuffer[BUF_SIZE];
uint8_t cmdIndex = 0;

volatile bool joystickFlag = false;
unsigned long lastMillis = 0;

/**
 * @brief Инициализация драйвера PCA9685.
 * @param addr I2C адрес устройства.
 */
void setupPWM(uint8_t addr) {
  if (pwm) {
    delete pwm;
  }
  pwm = new Adafruit_PWMServoDriver(addr);
  pwm->begin();
  pwm->setPWMFreq(50);
}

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

void cmd_control(uint8_t argc, int argv[]) {
  pcControlEnabled = (argv[0] == 1);
  Serial.print("M:");
  Serial.println(pcControlEnabled ? "PC" : "JOY");
}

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

void cmd_reset(uint8_t argc, int argv[]) {
  Serial.println("RST:OK");
  delay(50);
  while(1);
}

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
 * @brief Установка нового I2C адреса.
 * @param argc Количество аргументов.
 * @param argv argv[0] - новый адрес (hex или decimal).
 * @details Сохраняет адрес в EEPROM и выполняет перезагрузку.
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

uint8_t calcChecksum(const char* str, uint8_t len) {
  uint8_t checksum = 0;
  for (uint8_t i = 0; i < len; i++) {
    checksum ^= str[i];
  }
  return checksum;
}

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

ISR(TIMER1_COMPA_vect) {
  joystickFlag = true;
}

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
