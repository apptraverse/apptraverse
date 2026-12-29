# Managed Hosting для Guest Counter

Используйте существующую организацию и рабочее пространство. Команды ниже
предназначены для оператора. Для локальной проверки используйте `dry_run.py`,
который подменяет сетевой шлюз и не создаёт развёртывание.

1. Зарегистрируйте служебный UID приложения в Æther. Используйте
   `managed_aether_gateway --provision-service` и приватный профиль C++.
   Передайте этот UID в `workspace_services[app].service_uid` в
   конфигурации direct Hosting. Приложению нужен один слот.
2. Для Google-входа задайте одинаковый ID приложения в `ACCOUNTS_GUEST_APP`,
   `settings.guestApp` кабинета и `AT_APPLICATION_ID` клиентского профиля.
   В `workspace_services[app].accounts` укажите `database` с абсолютным путём к
   базе Accounts и `service_uid` с UID приложения. Контроллер
   проверяет одноразовый код и UID устройства. Воркер получает только
   внутренний идентификатор аккаунта.
3. Запустите нативный прокси по инструкции
   `services/managed_shared_node/README.md` репозитория apptraverse-distribution.
   Для сборки C++ шлюза используйте `cmake/application_aether_config.h`
   из SDK. Прокси подключается к `runtime/rooms.sock`. Рабочий каталог и
   профили C++ хранятся на стороне Hosting.
4. Подготовьте пакет и разверните одну копию воркера. Скопируйте
   `service_uid` из ответа `status` в `AT_APPLICATION_SERVICE_UID` для
   Windows-сборки. Выдавайте сетевую сборку через Distribution после проверки
   двух устройств, выключения Hosting, перезапуска и выхода из комнаты.

## Подготовка пакета на Linux x64

Пример из корня Guest Counter. Укажите каталог с актуальным `counter_supply.h`
из Windows-экспорта. `APP` — идентификатор приложения Hosting, до 48 символов
в нижнем регистре. Используйте актуальную пару SDK и исходников воркера.

```sh
SDK=$(realpath ../..)
COUNTER=$(realpath .)
SUPPLY=$(realpath build/windows)
APP=demo-b8d37331c3af46769ae8ab5ef53acd61
cmake -S "$COUNTER/service" -B worker -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel \
  -DAPPTRAVERSE_SOURCE="$SDK" -DCOUNTER_SUPPLY_DIR="$SUPPLY"
cmake --build worker --target counter_managed
python3 -B "$SDK/tools/publish_managed_shared_node.py" --app "$APP" \
  --manifest service/release/manifest.json --artifacts worker --prepare-envelope worker.pkg
```

Для совместного пакета положите `GuestCounter.exe` рядом с `counter_managed`
и используйте `service/release/manifest-with-client.json`. Входной манифест обходится без
полей `size`, их рассчитывает упаковщик. Укажите новый путь для выходного
файла, так как упаковщик защищает существующий пакет от перезаписи.
Максимальный размер пакета прямой загрузки — 128 МиБ, заголовка — 16 КиБ.
Локальная проверка упаковки и CLI выполняется через `dry_run.py`.

## Команды оператора для существующего рабочего пространства

Эти команды обращаются к инфраструктуре.
Нужны действующий доступ к рабочему пространству приложения, отдельный путь
профиля CLI, родительский UID регистрации и UID сервиса Managed Hosting.
Для прямой загрузки нужны права на загрузку и запуск. Если сервис требует
платёжное подтверждение, используйте согласованный оператором способ запуска.
Здесь приведён путь обычной прямой загрузки без такого требования.

```sh
cmake -S "$SDK" -B gateway-build -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel \
  -DBUILD_TESTING=OFF -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DAPPTRAVERSE_BUILD_LINUX_GUI=OFF \
  -DAPPTRAVERSE_BUILD_AETHER_LINK=ON -DAPPTRAVERSE_BUILD_MANAGED_HOSTING=ON \
  -DAPPTRAVERSE_ENABLE_TELEMETRY=OFF -DAPPTRAVERSE_MINIMUM_64=ON -DAE_SODIUM_ONLY=ON \
  -DAPPTRAVERSE_AETHER_NATIVE_WEBSOCKET=OFF -DAPPTRAVERSE_AETHER_STREAM_HIERARCHY=OFF \
  -DAPPTRAVERSE_AETHER_USER_CONFIG="$SDK/cmake/application_aether_config.h"
cmake --build gateway-build --target apptraverse_hosting_aether
hosting() {
  python3 -B "$SDK/tools/managed_hosting/hosting.py" \
    --gateway gateway-build/apptraverse_hosting_aether --profile "$CLIENT_PROFILE" \
    --root-uid "$ROOT_UID" --service-uid "$HOSTING_UID" --app "$APP" "$@"
}
hosting workspace-status
VERSION=$(hosting upload worker.pkg | python3 -c 'import json,sys; print(json.load(sys.stdin)["version"])')
DEPLOYMENT=$(hosting deploy "$VERSION" --instances 1 | python3 -c 'import json,sys; print(json.load(sys.stdin)["deployment"])')
hosting status "$DEPLOYMENT"
```

Используйте `version` из ответа на загрузку и `deployment` из ответа на запуск.
Проверяйте состояние до `running`. `--service-uid` CLI адресует сам Hosting.
Проверьте, что `service_uid` совпадает с назначенным приложению UID. Если оба
артефакта должны войти в один пакет, соберите сетевой Windows-клиент с
известным UID до упаковки. Для версии с другими параметрами выбирайте новое
имя выпуска.
