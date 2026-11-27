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

На сайте johang.se v razdele sd-card-images est obrazy dlya Banana pro

Sdelat inna


# 2026-11-19
На плату успешно установилась ОС, но возникли следующие проблеммы:
- Нет изображения на номитор
    - Монитор гаснет, картинки нет
    - вероятно тут проблемма с тем что плата выводит картинку куда то не туда
- Не понятно как управлять пинами
    - Пины были активированны через прямую запись в файл, однако используя код python этого сделать не удалось
        - Ошибка говорила о том что пин занят

# 2026-11-25
При сканировании через nmap, утилита по MAC определяет плату как `Ampak Technology`
```
sudo nmap -sS -p 22 <IP address>
```

В виду малого объема ОЗУ, желательно установить swap файл, где то 1-2Gib 

Распиновка этой платы, такая же как у Pasbery PI

