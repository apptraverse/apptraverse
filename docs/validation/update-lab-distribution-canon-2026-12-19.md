# Аудит UpdateLab

Исходная ревизия `d53afc86c42e7e5b39ad455d260aadd50156b843`. Область проверки — классический UpdateLab, именованная демонстрация жизненного цикла и их поставки, launcher и тестовый клиент дистрибуции. [ApplicationCanon](../architecture/ApplicationCanon.md) · [PrefabAndClone](../architecture/PrefabAndClone.md) · [UIArchitectureCanon](../architecture/UIArchitectureCanon.md) · [UIComponentCanon](../architecture/UIComponentCanon.md) · [UIBehaviorContracts](../architecture/UIBehaviorContracts.md) · [DistributionCanon](../architecture/DistributionCanon.md)

## Инвентаризация окон до правок

| Окно | Windows | Linux |
| --- | --- | --- |
| Главное, классический режим | Приветствие. Язык и версия в двух колонках. Заметка и сохранение. Список клонов, добавление клона. Медленное соединение, прогресс и статус. Экспорт, импорт, пробный сбой | Те же действия, но добавление клона отдельной строкой. Были предусмотрены места для двух Bitmap. |
| Главное, именованный режим | Приветствие, установленный R/E и до двух Bitmap. Язык и версия в двух колонках. Проверка и предложение обновления. Кнопки для данных и EXE. Прогресс, пауза и статус | Использовалась классическая композиция. Кнопок проверки, раздельного обновления и паузы не было. |
| Экспорт USER | Системный диалог сохранения файла, подтверждение или отмена | Системный GTK-диалог сохранения файла, подтверждение или отмена |
| Импорт USER | Системный диалог выбора файла, открытие или отмена | Системный GTK-диалог выбора файла, открытие или отмена |

Состав и порядок сверены с Windows-исходниками и GTK-исходниками. Оба исходных окна Windows открыты из исторических тестовых поставок с новыми профилями. Дерево Windows показало, что список языков ошибочно получал имя «Version», список релизов был без имени. Из GTK получено исходное AT-SPI-дерево обоих режимов. Исторические сборки дают сравнительные наблюдения, а зафиксированная ревизия задаёт исходный код аудита.

## Изменения

- **Модель.** Типизированные ленивые ссылки на префаб текста и префабы трёх Events входят во встроенный граф приложения. Клоны и Events создаются через API Clone. Replay использует существующее native-представление. USER и LOCAL остаются отдельными. В S1 принадлежность слоя определяется native provenance, чтобы обновлённое значение префаба дошло до старого клона, а пользовательское переопределение пережило переход и возврат. Старт полной R3-поставки сначала открывает активное состояние и затем создаёт начальные клоны.
- **UI.** Одна декларация секций для Win32 и GTK передаётся решателю AppTraverse. Обе платформы показывают одинаковые действия для соответствующего режима, сохраняют строки списков при публикации прогресса, публикуют активную локаль только после установки, именуют интерактивные поля для средств доступности. Ввод идёт через `ModelObjectProxy` к модели, изменения состояния — через Events. GTK использует библиотечное монтирование контролов, Win32 — библиотечные настройки среды и именование доступности. UpdateLab сохраняет свой опубликованный `LabView` и адаптеры нативных контролов, поэтому перенос всего окна на дистиллированные `UiPresentedWindow` и per-control presenters остаётся отдельной частью соответствия канону.
- **Обновление.** Launcher держит предыдущий релиз и сохранённое состояние до подтверждения здоровья кандидата. Сбой пробного запуска восстанавливает предыдущую установку, USER и LOCAL. После подтверждения более поздний сбой выходит с ошибкой и оставляет активную версию и уже сохранённые пользовательские правки.

## Воспроизведение

Для тестов используйте отдельные каталоги установки и профиля и новый файловый каталог поставки. Файловый транспорт прогоняет запросы плана и блоков через тот же обработчик `Serve()`, который использует сервис дистрибуции. Все проверки этой страницы рассчитаны на локальный транспорт и не требуют учётных данных или подключения к облачному Æther.

Windows x64, PowerShell из корня worktree.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build_update_lab.ps1 -BuildDirectory build/win-canon -BuildOnly
$bin = Join-Path $PWD 'build/win-canon/examples/update_lab/Debug'
$store = Join-Path $PWD 'build/win-canon/test-store'
& "$bin/update_lab_pack.exe" publish --out $store --through 3 --windows-x64-launcher "$bin/update_lab_launcher.exe" --windows-x64-e0 "$bin/update_lab_e0.exe" --windows-x64-e1 "$bin/update_lab_e1.exe" --windows-x64-e2 "$bin/update_lab_e2.exe"
python tools/test_update_lab.py --windows-bin $bin --store $store --run build/win-canon/process-run
& "$bin/update_lab_launcher.exe" --seed "$bin/update_lab_e0.exe" --install build/win-canon/native-install --profile build/win-canon/native-profile --store $store --native-smoke --auto-close-ms 60000
if ($LASTEXITCODE -or !(Test-Path build/win-canon/native-profile/native-smoke.ok)) { throw 'Native smoke failed' }
```

Linux x64, GDK/X11. Для именованной демонстрации при публикации и запуске добавьте одинаковый `--app canon-demo`. Для проверки пакетов Bitmap передайте **оба** конвертера E0 и E1 издателю через параметры `--linux-x64-e0-bitmap-cache` и `--linux-x64-e1-bitmap-cache` либо соответствующие `--windows-x64-…`.

```sh
export UPDATE_LAB_STORE=/tmp/update-lab-canon-store
bash tools/build_update_lab_linux.sh /tmp/update-lab-canon-build
bin=/tmp/update-lab-canon-build/examples/update_lab
python3 tools/test_update_lab.py --linux-bin "$bin" --store "$UPDATE_LAB_STORE" --run /tmp/update-lab-canon-process
xvfb-run -a "$bin/update_lab_launcher" --seed "$bin/update_lab_e0" --install /tmp/update-lab-canon-native-install --profile /tmp/update-lab-canon-native-profile --store "$UPDATE_LAB_STORE" --native-smoke --auto-close-ms 60000
test -s /tmp/update-lab-canon-native-profile/native-smoke.ok
```

## Отдельная проверка границы отката

В WSL запущены launcher исходной ревизии и изменённый launcher. Тестовые дочерние процессы записывали фиктивные USER/LOCAL, затем завершались с ошибкой. Исходный launcher откатил даже подтверждённую установку. Изменённый launcher вернул код дочернего процесса 19 и после повторного запуска сохранил подтверждённую версию и оба состояния. При ошибке до подтверждения вернул код 3 и восстановил прежние USER/LOCAL. Здесь проверен реальный нативный launcher со сценарными дочерними процессами, а не полная цепочка приложения.
