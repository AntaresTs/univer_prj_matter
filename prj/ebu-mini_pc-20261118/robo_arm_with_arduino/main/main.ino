#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

// Создаем объект для работы с PCA9685, явно указывая адрес 0x42
Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x42);

// Значения калибровки для DS3240
// 0 градусов и 180 градусов (в тиках ШИМ из 4096)
//В вашем коде используется setPWM с 12-битным разрешением (0–4095). При частоте 50 Гц один тик ≈ 4,88 мкс.
#define SERVOMIN  102 // Минимальная длина импульса
#define SERVOMAX  512 // Максимальная длина импульса
                      //
// Таблица калибровки: {пин, min, max, канал PCA9685}
struct PotCalib {
  uint8_t pin;
  int     minVal;
  int     maxVal;
  uint8_t channel;
};

PotCalib pots[] = {
  { A6, 167, 854, 0 }, // серво в основании. #4
  { A3, 174, 883, 1 }, // серво #3
  { A2, 796, 101, 2 }, // серво #2 - Инвертировать
  { A1, 150, 838,  3 }, // серво #1
};

const uint8_t array_size = sizeof(pots) / sizeof(pots[0]);

void setup() {
  Serial.begin(9600);
  pwm.begin();
  
  // Частота ШИМ для сервоприводов обычно 50 Гц
  pwm.setPWMFreq(50);  
  
  delay(10);
}

void loop() {
//  int num_pots = 3;
//
//  int down_pot = analogRead(pots[num_pots].pin);
//  int val = map(down_pot, pots[num_pots].minVal, pots[num_pots].maxVal, SERVOMIN, SERVOMAX);
//  //int pulse = map(val, 0, 180, SERVOMIN, SERVOMAX);
//  pwm.setPWM(4, 0, val);
//
//  delay(20);
  
  for (uint8_t i = 0; i < array_size; i++) {
    int v = analogRead(pots[i].pin);
    int pulse = map(v, pots[i].minVal, pots[i].maxVal, SERVOMIN, SERVOMAX);
    pulse = constrain(pulse, SERVOMIN, SERVOMAX);
    pwm.setPWM(pots[i].channel, 0, pulse);
  }
  delay(15);

}
