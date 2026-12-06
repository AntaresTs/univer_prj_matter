
Перед началом надо убедится что пользователь в группе `dialout`
```bash
sudo usermod -a -G dialout $USER
```

Устанавливаем утилиту `arduino-cli`
Дальше настраиваем прокси, т.к. сайт ардуино заблокировал доступ для "не тех стран". В примере показан пример для tor-proxy на порту `9050`
```
arduino-cli config set network.proxy socks5://127.0.0.1:9050
```

Инициализируйте конфиг и обновите индексы ядер:
```
arduino-cli core update-index
arduino-cli core install arduino:avr
```

> По специфике файл скета для arduino должен находится в папке названной по имени файла скетча
```
main
└── main.ino
```

компилируем код командой
```bash
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328old main/main.ino
```

И получаем вывод:
```
Sketch uses 924 bytes (3%) of program storage space. Maximum is 30720 bytes.
Global variables use 9 bytes (0%) of dynamic memory, leaving 2039 bytes for local variables. Maximum is 2048 bytes.
```
И в конце прошиваем плату. Для примера прошиваем arduino nano (old)
```
arduino-cli upload -p /dev/ttyUSB0 --fqbn arduino:avr:nano:cpu=atmega328old main/main.ino
```

### Использование Make-файла
```bash
# Первичная настройка окружения
nix-shell
make deps

# Собрать
make compile

# Прошить (автоматически соберёт, если нужно)
make upload

# Другой порт
make upload PORT=/dev/ttyACM0

# Другой FQBN (например, обычный Nano с новым загрузчиком)
make upload FQBN=arduino:avr:nano

# Открыть монитор порта
make monitor
```

### Установка библиотек
- Поиск: `arduino-cli lib search <ключевое_слово>`
- Установка (последняя версия): `arduino-cli lib install "НазваниеБиблиотеки"`
- Установка конкретной версии: `arduino-cli lib install "НазваниеБиблиотеки@1.2.3"`
- Список установленных: `arduino-cli lib list` (добавьте `--all`, чтобы увидеть и встроенные библиотеки ядра)
- Обновление индекса: `arduino-cli lib update-index`
- Удаление: `arduino-cli lib uninstall "НазваниеБиблиотеки"`

Если библиотеки нет в официальном индексе, её можно поставить из Git-репозитория или ZIP-архива:
Но сначала нужно разрешить установку: `arduino-cli config set library.enable_unsafe_install true`
```
# Из Git (можно указать конкретный тег/коммит через #)
arduino-cli lib install --git-url https://github.com/arduino-libraries/WiFi101.git

# Из ZIP-файла
arduino-cli lib install --zip-path /path/to/library.zip
```

## Установка библиотек для работы с PCA9685

Сначала устаноим основную библиотеку
```bash
arduino-cli config set library.enable_unsafe_install true
arduino-cli lib install --git-url https://github.com/adafruit/adafruit-pwm-servo-driver-library

# Установим транзитивную зависимость
arduino-cli lib install "Adafruit BusIO"
```

Скомпилируем для проверки корректности кода
```bash
make compile
```

Получаем положительный вывод
```
arduino-cli --no-color compile \
	--fqbn arduino:avr:nano:cpu=atmega328old \
	--build-path build \
	--output-dir dist \
	--warnings all \
	main
Sketch uses 7030 bytes (22%) of program storage space. Maximum is 30720 bytes.
Global variables use 419 bytes (20%) of dynamic memory, leaving 1629 bytes for local variables. Maximum is 2048 bytes.
```


