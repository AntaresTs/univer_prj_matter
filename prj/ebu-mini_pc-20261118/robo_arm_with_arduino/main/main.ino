#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

// Создаем объект для работы с PCA9685, явно указывая адрес 0x42
Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x42);

// Значения калибровки (типичные для SG90/MG996R)
// 0 градусов и 180 градусов (в тиках ШИМ из 4096)
#define SERVOMIN  150 // Минимальная длина импульса
#define SERVOMAX  600 // Максимальная длина импульса

void setup() {
  Serial.begin(9600);
  pwm.begin();
  
  // Частота ШИМ для сервоприводов обычно 50 Гц
  pwm.setPWMFreq(50);  
  
  delay(10);
}

void loop() {
  int v = analogRead(A6);
  int val = map(v, 167, 854, SERVOMIN, SERVOMAX);
  //int pulse = map(val, 0, 180, SERVOMIN, SERVOMAX);
  pwm.setPWM(4, 0, val);

  delay(20);
}
