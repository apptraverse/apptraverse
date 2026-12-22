# Book Order Management

Нативное рабочее пространство для книжных заказов по мотивам коммерческого кейса Zavod-IT. Сотрудник оформляет заказ и отмечает его завершение. У менеджеров появляется одна запись во входящих на заказ. Повторное завершение после возврата в работу остаётся в журнале и использует ту же запись во входящих. [Кейс Zavod-IT](https://zavod-it.com/projects/telegram-notification-bot-for-book-order-management/)

## Сборка

Из корня AppTraverse. Используйте C++20, CMake и Debug. CPM загрузит закреплённые зависимости. `APPTRAVERSE_BUILD_BOOK_ORDERS=ON` включает приложение, а `APPTRAVERSE_BUILD_AETHER_LINK=ON` явно включает сетевой клиент и в уже настроенном каталоге.

```powershell
cmake -S . -B build/book-orders -G 'Visual Studio 17 2022' -A x64 `
  -DAPPTRAVERSE_BUILD_BOOK_ORDERS=ON -DAPPTRAVERSE_BUILD_AETHER_LINK=ON `
  -DAPPTRAVERSE_AETHER_STREAM_HIERARCHY=OFF -DAPPTRAVERSE_BUILD_EXAMPLES=OFF `
  -DAPPTRAVERSE_SHARED_NODE_TESTS_ONLY=ON '-DCMAKE_POLICY_VERSION_MINIMUM=3.5'
cmake --build build/book-orders --config Debug --target book_orders book_orders_test book_orders_release_1 book_orders_release_2
ctest --test-dir build/book-orders -C Debug -R '^book_orders_' --output-on-failure
build/book-orders/examples/book_orders/Debug/book_orders.exe
```

На Linux установите GCC, Ninja и заголовки GTK3. Для работы окна нужен сеанс X11 или Wayland.

```sh
cmake -S . -B build/book-orders-linux -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DAPPTRAVERSE_BUILD_BOOK_ORDERS=ON -DAPPTRAVERSE_BUILD_AETHER_LINK=ON \
  -DAPPTRAVERSE_AETHER_STREAM_HIERARCHY=OFF -DAPPTRAVERSE_BUILD_EXAMPLES=OFF \
  -DAPPTRAVERSE_SHARED_NODE_TESTS_ONLY=ON
cmake --build build/book-orders-linux --target book_orders book_orders_test book_orders_release_1 book_orders_release_2
ctest --test-dir build/book-orders-linux -R '^book_orders_' --output-on-failure
build/book-orders-linux/examples/book_orders/book_orders
```

Для Android нужны JDK, SDK 34, Build Tools 36.0.0, NDK 29.0.14206865 и CMake 4.1.2. Используется Gradle Wrapper из AppTraverse.

```powershell
examples/shared_editor/android/gradlew.bat -p examples/book_orders/android :app:assembleDebug
adb install -r examples/book_orders/android/app/build/outputs/apk/debug/app-debug.apk
```

Параметр `-PbookOrdersAbis=armeabi-v7a` собирает APK только для указанной ABI. Для Apple см. [сборку SwiftUI](apple/README.md).

## Работа с заказами

1. Откройте приложение. Локальные заказы доступны сразу. В разделе команды можно загрузить 30 вымышленных заказов.
2. Для совместной работы дождитесь UID Æthernet на обоих клиентах. Второй участник копирует свой UID. Владелец вводит UID, имя и роль, затем копирует сформированное адресное приглашение. Второй участник вставляет его в поле подключения. Первая загрузка пространства требует связи с владельцем.
3. Сотрудники создают, редактируют, завершают и переоткрывают заказы. Менеджеры дополнительно удаляют заказы и читают входящие. Приглашения оформляет владелец пространства. Журнал хранит автора и время принятого изменения.
4. Для двух профилей на одном компьютере запустите настольное приложение дважды с разными `--profile` и `--name`. Флаг `--offline` проверяет старт без транспорта, `--version 1` включает старый интерфейс модели. Для проверки очереди уже зарегистрированного профиля можно временно оборвать соединение и затем вернуть его.

## Архитектура и проверка

Модель и настольные и мобильные представления используют один C++-сеанс. Сеанс клонирует префабы событий, применяет изменения на потоке модели и публикует снимок для представления. Допуск, нативное кодирование объектов, доставка и повторы работают через AppTraverse SharedNode и Æthernet. USER хранит рабочее пространство, историю и очередь доставки. LOCAL хранит настройки, открытый заказ, черновик, фокус, положение списка и отметки прочтения.

`book_orders_scenarios` запускает четыре независимых профиля через встроенный MemoryLink и проверяет офлайн-работу, гонку двух завершений, потерю пакетов, слияние, роли и совместимость. `book_orders_snapshot_versions` запускает два исполняемых файла одной линии развития на одном профиле и проверяет холодное восстановление после аварийного выхода. Версия 2 открывает поле номера продажи, зарезервированное в нативной схеме V1.

Опциональный `book_orders_cloud_probe` использует реальный Æthernet. Запустите два процесса с аргументами `manager COORDINATION_DIR PROFILE_DIR` и `employee COORDINATION_DIR PROFILE_DIR`, задавая разные новые профили и общий пустой каталог координации. В этот каталог проба записывает только адресное приглашение и маркеры готовности. Заказ, правка и завершение передаются через AppTraverse.

Проверенные пакеты и промежуточные файлы удалены после замера MinSizeRel по запросу пользователя. Их можно заново собрать из исходников по командам выше. Журналы и снимки проверок сохранены в `build/book-orders-delivery/evidence`.

Результаты, объём кода и ограничения описаны в [отчёте](REPORT.md).
