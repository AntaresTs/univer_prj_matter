Плата: Banana Pro lemaker
Оффициальный сайт: https://banana-pi.org/

Архетектура `armhf`

[Видимо образы](https://armbian.com/boards/bananapipro)

[Информация с сайта OpenWRT](https://openwrt.org/toh/lemaker/banana_pro)

https://wiki.debian.org/InstallingDebianOn/Allwinner

Нужно попробоать
- Создать загрузочную флешку и с неё загрузится
- Нужно еще попробовать debian с оффициального сата
- Образ с [Сайт с прошивками](https://www.lemaker.org/resources/9-38/image_files.html)
- [Сайт с прошивками 2](https://armbian.com/boards/bananapipro)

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
