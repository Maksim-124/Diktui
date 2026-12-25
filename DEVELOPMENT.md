# Сборка и разработка «Диктуй · Бета» (0.2.9)

Техническая документация текущей бета-версии из ветки `main`. Бета-версия ставится
отдельным пакетом `diktui-testing` и хранит настройки и модель отдельно от
основной версии. Имя приложения определяется именем исполняемого файла:
бинарник `diktui-testing` работает как бета, `diktui` — как основная версия.
Поэтому для запуска беты из сборки файл нужно назвать `diktui-testing`.

## Требования

### Для работы

Пакет собран для Omarchy x86_64 (Hyprland/Wayland). Зависимости из
`pkgbuild/testing/PKGBUILD`:

- `qt6-base`, `qt6-declarative`, `qt6-svg`, `qt6-wayland` — приложение;
- `gtk4`, `gtk4-layer-shell` — рамка и индикатор записи (`diktui-glow`);
- `pipewire-pulse`, `libpulse` — запись с микрофона (`parec`, `pactl`);
- `wl-clipboard`, `wtype` — вставка текста;
- `hyprland` — активное окно, терминал и привязки клавиш;
- `vulkan-icd-loader` — распознавание на GPU; драйвер Vulkan необязателен,
  без него приложение считает на CPU;
- `jq` — скрипт настроек интеграции (`preferences.sh`).

Для виджета на панели и системной диктовки нужна оболочка Omarchy
(`omarchy-shell`, `omarchy-plugin-*`, `omarchy-dictation-*`).

### Для сборки

- Qt 6 с `qmake6` и модулями из `diktui.pro`: Core, Network, Gui, Qml, Quick,
  QuickControls2, Widgets, Svg; `Qt6Test` — для тестов;
- `make`, компилятор C++17 (`g++`), `pkg-config`;
- `gcc`, `gtk4` и `gtk4-layer-shell` (заголовки и `pkg-config`-файлы) — для `diktui-glow`;
- `cmake`, `git`, компилятор C11/C++17 — для движка `transcribe.cpp`;
- для Vulkan-сборки движка (по умолчанию): `vulkan-headers`, `spirv-headers`,
  `glslc` (`shaderc`) — `transcribe.cpp` ищет Vulkan с компонентом `glslc`;
- для тестов: `jq`, `hyprland` (`hyprland --verify-config`), `ffmpeg` (при
  `TEST_MODEL`), файлы темы Omarchy
  (`/usr/share/omarchy/themes/hackerman/colors.toml`);
- для выпуска: `makepkg` (base-devel, fakeroot), `bsdtar`, `zstd`, `tar`,
  `binutils` (`ld`, `strip`), `g++`, `pkg-config`, Qt 6 Widgets и Network.

`vendor/` и `build/` создаются скриптами и в репозиторий не входят.

## Сборка из исходников

Сборка запускается из корня репозитория. `BUILD_DIR` задаёт каталог сборки
(по умолчанию `build/`; для выпуска и изолированных сборок удобнее абсолютный путь).
`JOBS` задаёт число параллельных задач (по умолчанию 2).

```sh
bin/build              # движок + приложение + рамка записи
bin/build --app-only   # только приложение и рамка (движок уже собран)
VULKAN=OFF bin/build   # движок без Vulkan, только CPU
```

Порядок работы `bin/build`:

1. `bin/fetch-asr` скачивает закреплённый `transcribe.cpp` v0.6.0 (коммит
   `fcdf11ce393741db1bf7a84c9d3b6d74c6684866`) из
   `https://github.com/handy-computer/transcribe.cpp.git` в `vendor/transcribe.cpp`.
   Повторный запуск с тем же коммитом ничего не скачивает.
2. `bin/build-asr` конфигурирует CMake в `$BUILD_DIR/asr` с
   `TRANSCRIBE_BUILD_TESTS=OFF`, `TRANSCRIBE_X86_CONSERVATIVE=ON` и
   `TRANSCRIBE_VULKAN=${VULKAN:-ON}` и собирает цель `transcribe-cli`.
   Пути сборки перемапливаются через `-ffile-prefix-map`, чтобы в бинарнике
   не было локальных путей.
3. `qmake6 diktui.pro && make` в `$BUILD_DIR` собирает приложение.
4. `bin/build-glow` компилирует `glow/glow.c` на GTK4 layer-shell.

Результаты:

- `build/diktui` — приложение;
- `build/diktui-glow` — рамка и индикатор записи;
- `build/asr/bin/transcribe-cli` — CLI движка распознавания.

`bin/build-glow` и `bin/build-asr` можно запускать отдельно.

## Модель и движок

Профиль движка описан в `src/engine.h`:

- движок: `transcribe.cpp` 0.6.0 (закреплённый коммит `fcdf11c`);
- модель: GigaAM v4 E2E-RNNT, файл `gigaam-v4-e2e-rnnt-Q8_0.gguf`, 243 МиБ
  (255 076 352 байта);
- URL:
  `https://huggingface.co/handy-computer/gigaam-v4-e2e-rnnt-gguf/resolve/main/gigaam-v4-e2e-rnnt-Q8_0.gguf`
- SHA-256:
  `debd6179b9948beba5c60c0944285e577f732610dd50dee1233884e4b46e3e29`.

Приложение при загрузке модели проверяет её размер и SHA-256; модель считается
скачанной, если файл больше 50 МиБ.

Пути беты (с учётом `XDG_CONFIG_HOME` и `XDG_DATA_HOME`):

- модель: `~/.local/share/diktui-testing/models/gigaam-v4-e2e-rnnt-Q8_0.gguf`;
- настройки: `~/.config/diktui-testing/config.json`;
- клавиши: `~/.config/diktui-testing/shortcuts.json`;
- прочие файлы настроек: `~/.config/diktui-testing/setup-complete` (первый
  запуск завершён), `~/.config/diktui-testing/previous-dictation`
  (прежняя системная диктовка);
- временные файлы записи: `$XDG_RUNTIME_DIR/diktui-testing/`.

В `config.json` хранятся, среди прочего, `engine`, `modelPath`, `language`
(по умолчанию `ru`), `computeMode` (`gpu`/`cpu`), `asrDevice`, `inputDevice`,
`indicatorPosition` (`x`/`y` в пределах 0–1000), `speedHistory` (последние
замеры скорости для `gpu` и `cpu`), `widgetPaused`.

Скачать модель вручную:

```sh
mkdir -p ~/.local/share/diktui-testing/models
curl -L -o ~/.local/share/diktui-testing/models/gigaam-v4-e2e-rnnt-Q8_0.gguf \
  https://huggingface.co/handy-computer/gigaam-v4-e2e-rnnt-gguf/resolve/main/gigaam-v4-e2e-rnnt-Q8_0.gguf
sha256sum ~/.local/share/diktui-testing/models/gigaam-v4-e2e-rnnt-Q8_0.gguf
```

## Запуск из сборки и CLI

Чтобы приложение работало как бета, запускайте копию `build/diktui` с именем
`diktui-testing`:

```sh
cp build/diktui build/diktui-testing
./build/diktui-testing                # открыть настройки
./build/diktui-testing --background   # запустить в фоне (трей и интеграция)
./build/diktui-testing status         # JSON-состояние
```

Без установки приложение находит движок рядом с собой — `build/asr/bin/transcribe-cli`
и `build/diktui-glow`. Переопределить пути можно переменными окружения
`DIKTUI_TRANSCRIBE` и `DIKTUI_GLOW`.

Приложение работает в одном экземпляре и слушает Unix-сокет
`diktui-testing-<uid>` в каталоге временных файлов (`/tmp` с учётом `TMPDIR`).
Команды из терминала сами запускают
фоновый процесс, если он не запущен (кроме `status` и `quit`). Без аргументов
открываются настройки; `--background` не показывает окно. `--help` печатает
краткую справку.

| Команда | Действие |
|---|---|
| `start` / `stop` | начать запись / остановить и распознать |
| `toggle` | переключить запись |
| `show` / `hide` | показать / скрыть настройки |
| `status` | вывести состояние в JSON |
| `copy` | скопировать последний распознанный текст |
| `transcribe FILE.wav` | распознать готовый WAV |
| `reset` | сбросить ошибку и заново выбрать движок |
| `refresh` | перечитать устройства и микрофоны |
| `clear-error` | убрать ошибку |
| `quit` | закрыть приложение |

Внутренняя команда `--diktui-session <command>` отправляет команду уже
запущенному экземпляру; её используют привязки клавиш Hyprland.

## Интеграция с Omarchy

Файлы интеграции беты встроены в приложение (`src/resources.qrc`) и
устанавливаются во время работы, а не отдельным установщиком:

- `integration/preferences.sh` — встроенный скрипт настроек. Запускается из
  приложения через `/usr/bin/bash` с действиями:
  - `startup` — создаёт или удаляет `~/.config/autostart/diktui-testing.desktop`
    с `Exec="<путь>" --background`;
  - `widget` — записывает `Panel.qml` и `manifest.json` в
    `~/.config/omarchy/plugins/diktui-testing-panel/` (идентификаторы
    переписываются на `diktui.testing`, команды — на `diktui-testing`),
    проверяет через `omarchy-plugin-validate`, обновляет список плагинов и
    включает виджет `diktui.testing` справа;
  - `system` — включает системную диктовку Omarchy командой
    `omarchy-dictation-use diktui-testing`, сохраняя прежний выбор в
    `previous-dictation`; при выключении возвращает прежний backend;
  - `finish` — записывает `setup-complete`;
  - `read` — возвращает текущие состояния (`startup`, `widget`, `system`,
    `finish`, `unavailable`).
- `integration/panel/Panel.qml` и `manifest.json` — виджет панели Omarchy
  (`diktui.panel`, в бете переименовывается в `diktui.testing`): статус,
  последний текст, запись/остановка, настройки, выход.
- `src/session.lua` — Lua-скрипт для Hyprland. `Shortcuts` (см.
  `src/shortcuts.cpp`) подставляет в него выбранные клавиши и путь к
  `diktui-testing --diktui-session`, передаёт через `hyprctl eval` и при
  `configreloaded` восстанавливает привязки. Привязки помечаются описанием
  `Diktui testing: ...` и удаляются при выходе. Настройки клавиш проверяются
  по `hyprctl -j binds`, чтобы не занять чужие сочетания.
- `integration/omarchy-dictation-diktui-testing` — адаптер системной диктовки
  Omarchy. В пакете это симлинк `/usr/bin/omarchy-dictation-diktui-testing` на
  `diktui-testing`; `omarchy-dictation-use` вызывает его с `start`/`stop`/`toggle`.
- `integration/diktui-testing.desktop` — ярлык «Диктуй · Бета» в меню приложений
  (устанавливается пакетом как `/usr/share/applications/diktui-testing.desktop`).

При выходе (`quit`) приложение отключает виджет панели и при следующем запуске
восстанавливает его.

Файлы старой основной версии 0.1.0 оставлены в репозитории как архив
(см. тег `v0.1.0`): `bin/install`, `bin/uninstall`, `bin/setup-user`,
`pkgbuild/PKGBUILD`, `pkgbuild/diktui.install`, `integration/README.md`,
`integration/hotkeys.lua`, `integration/omarchy-dictation-diktui`,
`integration/diktui.desktop`, `integration/diktui-autostart.desktop`. Для
сборки и установки беты они не используются.

## Тестирование

```sh
bin/test                                  # интерфейс, настройки, клавиши, сокет
TEST_MODEL=/абсолютный/путь/модель.gguf bin/test   # плюс распознавание
bin/test-asr [WAV]                        # проверить движок на WAV
```

`bin/test` сначала запускает `bin/build --app-only`, затем поднимает
изолированное окружение (`HOME`, `XDG_*` во временной папке, offscreen Qt,
заглушки `hyprctl`, `pactl`, `omarchy-*`, `transcribe-cli`). Он компилирует
`tests/ui.cpp` с объектами приложения и проверяет интерфейс, захват и
применение клавиш, настройки интеграции, а затем запускает настоящий дочерний
процесс `diktui-testing` с имитацией микрофона: старт/стоп записи, `status`,
`quit`, сокет и восстановление виджета. В конце проверяется конфигурация
Hyprland через `hyprland --verify-config`. Для тестов нужны `jq`, `hyprland`,
`ffmpeg` (при `TEST_MODEL`) и файлы темы Omarchy.

Если задан `TEST_MODEL` с абсолютным путём к `gigaam-v4-e2e-rnnt-Q8_0.gguf`,
скрипт подключает реальную модель, использует `build/asr/bin/transcribe-cli`
с `VK_DRIVER_FILES=/dev/null` (принудительный CPU) и `vendor/transcribe.cpp/samples/ru.wav`,
дополнительно проверяя пробную запись и историю скорости. Нужны собранный
движок и `ffmpeg`.

`bin/test-asr` запускает `build/asr/bin/transcribe-cli` на одном WAV (по
умолчанию `vendor/transcribe.cpp/samples/ru.wav`). Модель берётся из `MODEL`
(по умолчанию путь основной версии
`~/.local/share/diktui/models/gigaam-v4-e2e-rnnt-Q8_0.gguf`), поэтому для беты
укажите её явно:

```sh
MODEL=$HOME/.local/share/diktui-testing/models/gigaam-v4-e2e-rnnt-Q8_0.gguf \
  bin/test-asr
```

Переменные `BACKEND` и `DEVICE` передают `--backend` и `--device`.

## Выпуск

```sh
bin/release               # собрать всё и упаковать
bin/release --no-build    # упаковать уже собранное из build/
```

`bin/release` использует `pkgbuild/testing/PKGBUILD` (версия 0.2.9, `pkgrel=1`,
только готовые бинарники). Переменные: `BUILD_DIR` (по умолчанию `build/`),
`OUTPUT_DIR` (по умолчанию `BUILD_DIR`). Порядок:

1. Собирает проект через `bin/build` (если не передан `--no-build`).
2. Запускает `makepkg --nosign --noconfirm` в отдельном каталоге, убирает
   `.BUILDINFO` из `.MTREE` и перепаковывает содержимое с владельцем `root`,
   проверяя, что в пакете нет домашних путей.
3. Кладёт пакет `diktui-testing-0.2.9-1-x86_64.pkg.tar.zst` в `OUTPUT_DIR`.
4. Встраивает пакет в GUI-установщик (`installer/main.cpp`, символы
   `_binary_payload_pkg_*`), собирает `diktui-testing-setup`, кладёт рядом
   `diktui-testing-setup.desktop` и упаковывает оба файла в
   `Diktui-Testing-Omarchy.tar.gz`.
5. Записывает `SHA256SUMS` для пакета и архива.

`pkgbuild/testing/PKGBUILD` раскладывает бинарники в
`/usr/lib/diktui-testing/` (`diktui-testing`, `diktui-transcribe`,
`diktui-glow`), создаёт симлинки `/usr/bin/diktui-testing` и
`/usr/bin/omarchy-dictation-diktui-testing`, ставит ярлык, иконку и лицензии
(`LICENSE`, `transcribe.cpp`, `ggml`) в `/usr/share/licenses/diktui-testing`.
Ему нужны переменные `BUILD_DIR` и `DIKTUI_SOURCE` (их выставляет `bin/release`);
каталог лицензий движка можно переопределить через `DIKTUI_LICENSE_DIR`.

`installer/main.cpp` — окно установщика: записывает встроенный пакет во
временный файл и устанавливает его через
`omarchy-shell -q omarchy.polkit expect` и `pkexec pacman -U --needed --noconfirm`,
затем запускает `/usr/bin/diktui-testing`.

`downloads/` содержит опубликованные артефакты текущего выпуска:
`diktui-testing-0.2.9-1-x86_64.pkg.tar.zst`, `Diktui-Testing-Omarchy.tar.gz`
и `SHA256SUMS`. Скрипт установки одной командой `install-testing.sh` скачивает пакет с
закреплённого коммита `880983da0f0d79f163982d9038830e5029ed7c44` (не с ветки),
сверяет SHA-256 `3cbbd1af589097fd454db0cf053fa4d4fb09b08beb8dd4e5ed66ae0345c4b231`
и запускает `sudo pacman -U`. При новом выпуске обновляются артефакты в
`downloads/` и закреплённые коммит и SHA-256 в `install-testing.sh`.

## Структура проекта

- `src/` — приложение Qt 6: `main.cpp` (CLI и сокет), `backend.*` (запись,
  распознавание, модель, настройки), `shortcuts.*` (клавиши Hyprland),
  `theme.*` (тема Omarchy), `tray.*`, `engine.h` (профиль движка),
  `Main.qml`, `session.lua`, `resources.qrc`, `icons/`;
- `glow/glow.c` — рамка и индикатор записи на GTK4 layer-shell;
- `tests/ui.cpp` — UI-тест для `bin/test`;
- `installer/` — исходник GUI-установщика и его `.desktop`;
- `integration/` — встраиваемые `preferences.sh`, `panel/`, ярлык беты и
  legacy-файлы 0.1.0;
- `bin/` — сборка (`build`, `build-asr`, `build-glow`, `fetch-asr`), тесты
  (`test`, `test-asr`), выпуск (`release`); legacy `install`, `uninstall`,
  `setup-user`;
- `pkgbuild/testing/PKGBUILD` — PKGBUILD беты; `pkgbuild/` также хранит
  legacy-файлы 0.1.0;
- `docs/` — снимки интерфейса для документации;
- `downloads/` — опубликованные пакеты и контрольные суммы;
- `diktui.pro`, `install-testing.sh`, `LICENSE`.

## Лицензии

Проект распространяется под MIT, текст в [LICENSE](LICENSE). Движок
`transcribe.cpp` и библиотека `ggml` также под MIT; модель GigaAM v4
(включая GGUF-квантизацию `handy-computer/gigaam-v4-e2e-rnnt-gguf`) — под MIT.
Лицензии движка устанавливаются пакетом в `/usr/share/licenses/diktui-testing/`.
