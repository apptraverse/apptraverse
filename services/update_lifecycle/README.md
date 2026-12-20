# Публикация и получение выпусков UpdateLab

`update_lab_pack publish` готовит каталог `catalog.bin`, полные образы,
дельты и компоненты. Сценарии сборки Windows и Linux используют этот
упаковщик. Классический UpdateLab по умолчанию читает локальный каталог.
Укажите `-Provider <UID_Æther>` при запуске для получения обновлений через
Æther. Оператор поставщика сообщает UID и ID приложения. [Руководство UpdateLab](../../docs/update_lab.md)

## Публикация с Windows

```powershell
./tools/publish_update_lifecycle.ps1 -Endpoint https://publish.example.org -App lifecycle-demo -Through 3
./tools/publish_update_lifecycle.ps1 -Endpoint https://publish.example.org -App lifecycle-artwork-presets -DevicePresets -NoBuild
```

Для HTTPS-публикации нужен `curl.exe` 7.76 или новее. Получите токен
приложения у оператора и передайте его через `APPTRAVERSE_PUBLISH_TOKEN`.
`-CaCertificate` принимает доверенный корневой сертификат в формате PEM.
`-NoBuild` использует готовые EXE, а `-LinuxBinaries` включает сборки из
каталога `update-lab-package`. Режим, выбранный через `-BitmapCache` и
`-DevicePresets`, должен совпадать с режимом приложения у оператора.

Для существующего SSH-процесса публикации скрипт принимает `-Remote USER@HOST`
и `-IdentityFile`. Используйте хост и учётную запись, выданные оператором.

## Протокол публикации HTTPS

`POST /v1/apps/<id>/publications` использует `Authorization: Bearer <token>`
и тип содержимого `application/vnd.apptraverse.publication`. Тело содержит
четырёхбайтовую длину UTF-8-манифеста в little-endian, JSON с полями `through`,
`mode` и упорядоченным списком `files` (пары `name`, `size`), затем байты
файлов в том же порядке. Режимы — `classic`, `bitmap` и `bitmap-presets`.
Ответ `201` сообщает ID приложения и последний опубликованный выпуск.

[Канон дистрибуции](../../docs/architecture/DistributionCanon.md)