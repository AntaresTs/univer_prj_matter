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
  // Плавно поворачиваем сервопривод на 4 канале от 0 до 180 градусов
  for (int angle = 0; angle <= 180; angle += 1) {
    // Преобразуем угол в значение ШИМ (тики)
    int pulse = map(angle, 0, 180, SERVOMIN, SERVOMAX);
    
    // Устанавливаем позицию на канале 4 (нумерация с 0)
    pwm.setPWM(4, 0, pulse); 
    
    delay(15); // Скорость вращения
  }

  // Плавно возвращаем обратно
  for (int angle = 180; angle >= 0; angle -= 1) {
    int pulse = map(angle, 0, 180, SERVOMIN, SERVOMAX);
    pwm.setPWM(4, 0, pulse);
    delay(15);
  }
}
