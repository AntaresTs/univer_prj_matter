---
# Основная часть

В проекте будет использоватся плата мини ПК `Banana Pro lemaker` со следующими параметрами:
- CPU - Allwinner A20, 2 ядра ARM Cortex-A7 (ARMv7-A), частота 1 ГГц
- RAM - 1 ГБ DDR3 SDRAM (совместно с GPU)
- Networks:
    - Gigabit Ethernet (10/100/1000 Мбит/с, RJ45)
    - встроенный Wi-Fi 802.11 b/g/n (2,4 ГГц) с поддержкой внешней антенны
    - ИК-приёмник
- Порты:
    - USB - 2 × USB 2.0 host, 1 × micro-USB OTG
    - видео и аудио - HDMI (с выводом звука), аналоговый аудиовыход 3,5 мм, встроенный микрофон, разъёмы для подключения экрана и камеры
    - GPIO - 40-контактный разъём GPIO
    - Питание - 5 В, 2 А через micro-USB (контроллер питания AXP209)

Оффициальный сайт https://banana-pi.org/

Плата как и другие миникомппьютеры не поддержиает обычные ОС, для неё нужна специальная модифичированный образ. Этот образ нужно записать на SD-карту и тогда плата сможет запустится. Образы можно взять на следующих сайтах [Сайт с образами](https://www.lemaker.org/resources/9-38/image_files.html), [Сайт с образами от armbian](https://armbian.com/boards/bananapipro).


На сайте armbial представленны 3 варианта, два для ubuntu и один для debian.

# Настройка 2026-12-10
IP: 192.168.0.108

root@1234
ebu@1234

Далее обновляем все пакеты и систему:
```bash
sudo apt update && sudo sudo apt upgrade -y
sudo sudo apt full-upgrade
```

Дальше установим пакеты
```bash
sudo apt install python3-dev python3-libgpiod python3-venv build-essential clang libgpiod-dev
```

Дальше нужно как то протестировать. Линии на которых светодиоды заняты ядром, так что для начала нужно их отвязать:

Линии со светодиодом можно обнаружить выполнив команду `sudo gpioinfo`:
```
gpiochip0 - 288 lines: ...
line 194:	unnamed         	output consumer=bananapro:blue:usr
line 248:	unnamed         	output consumer=bananapro:green:usr
```

```bash
ls /sys/bus/platform/drivers/leds-gpio/
```

Вывод
```
bind  leds  uevent  unbind
```

Из этого мы поняли что в этой системме за светодиоды отвечает `leds`, так что эо имя нужно прописать в `/sys/bus/platform/drivers/leds-gpio/unbind`. Это сделаем выволнив коанду:
```bash
echo leds | sudo tee /sys/bus/platform/drivers/leds-gpio/unbind
```

После чего убедимя в успехе:
```
sudo gpioinfo | grep "line 248"
```

Вывод:
```
line 248:	unnamed         	output
```

Ошибка с праами. Пользоватеь в группе `gpio` но всеравно не может использовать пины. Проверим какие права у файлов `/dev/gpiochip*`
```bash
ls -l /dev/gpiochip*
```
Вывод:
```
crw------- 1 root root 254, 0 ноя 26 02:51 /dev/gpiochip0
crw------- 1 root root 254, 1 ноя 26 02:51 /dev/gpiochip1
```

Вывод показывает что у них права `root` `root` а значит, по словам ии гугла,
> значит правило 99-gpio.rules не применилось к этому устройству.

Теперь исправим это

В дирректории создадим файл `/etc/udev/rules.d/99-gpio.rules` и запишем в него настройки, а потом сразу их применим. Для этого выполним эти команды:
```bash
echo 'SUBSYSTEM=="gpio", KERNEL=="gpiochip*", GROUP:="gpio", MODE:="0660"' | sudo tee /etc/udev/rules.d/99-gpio.rules
sudo udevadm control --reload-rules
sudo udevadm trigger --subsystem-match=gpio --action=change
```

Теперь проверим результат:
```
ls -l /dev/gpiochip0
```

Вывод:
```
crw-rw---- 1 root gpio 254, 0 дек 10 20:53 /dev/gpiochip0
```

Как видим теперь файл доступен для группы `gpio`
