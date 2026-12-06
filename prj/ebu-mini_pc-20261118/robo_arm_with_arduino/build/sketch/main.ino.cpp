#include <Arduino.h>
#line 1 "/home/vulpes/Projects/04-University/TUSUR/Project_glob/1.UPD/prj/ebu-mini_pc-20261118/robo_arm_with_arduino/main/main.ino"
#include <Wire.h>

const uint8_t pins[] = {A6, A3, A2, A1};
const uint8_t N = sizeof(pins) / sizeof(pins[0]);

int minVal[4];
int maxVal[4];

#line 9 "/home/vulpes/Projects/04-University/TUSUR/Project_glob/1.UPD/prj/ebu-mini_pc-20261118/robo_arm_with_arduino/main/main.ino"
void setup();
#line 22 "/home/vulpes/Projects/04-University/TUSUR/Project_glob/1.UPD/prj/ebu-mini_pc-20261118/robo_arm_with_arduino/main/main.ino"
void loop();
#line 9 "/home/vulpes/Projects/04-University/TUSUR/Project_glob/1.UPD/prj/ebu-mini_pc-20261118/robo_arm_with_arduino/main/main.ino"
void setup() {
  Serial.begin(9600);
  while (!Serial) {}

  // Инициализация текущими значениями
  for (uint8_t i = 0; i < N; i++) {
    int v = analogRead(pins[i]);
    minVal[i] = v;
    maxVal[i] = v;
  }
  Serial.println(F("Крутите потенциометры. Отправьте любой символ для вывода результата."));
}

void loop() {
  // Обновляем min/max
  for (uint8_t i = 0; i < N; i++) {
    int v = analogRead(pins[i]);
    if (v < minVal[i]) minVal[i] = v;
    if (v > maxVal[i]) maxVal[i] = v;
  }

  // Вывод по команде из Serial
  if (Serial.available()) {
    while (Serial.available()) Serial.read();
    Serial.println(F("---- min / max ----"));
    for (uint8_t i = 0; i < N; i++) {
      Serial.print(F("A"));
      Serial.print(pins[i] == A6 ? "6" : pins[i] == A3 ? "3" : pins[i] == A2 ? "2" : "1");
      Serial.print(F(": min="));
      Serial.print(minVal[i]);
      Serial.print(F("  max="));
      Serial.println(maxVal[i]);
    }
  }

  delay(5);
}

