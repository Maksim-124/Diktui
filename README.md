# Диктуй

Локальная диктовка для Omarchy: удерживаешь Mouse 5 (или свою клавишу),
говоришь, отпускаешь — текст вставляется в активное поле. GigaAM v4, GPU,
без облака.

План и решения: [PLAN.md](PLAN.md).

## Состояние

M0 пройден: GigaAM v4 Q8_0 работает на GTX 1650 через Vulkan.

- 11 секунд речи → 1,14 с (14x realtime), текст с пунктуацией;
- 33,8 секунды → 2,1 с;
- загрузка модели в процессе — около 0,2 с;
- первый запуск после установки компилирует Vulkan-шейдеры (~5 с), дальше быстро.

В системе два Vulkan-устройства (AMD iGPU и NVIDIA GTX 1650), поэтому в приложении
нужно явно выбирать NVIDIA: `--device 1`.

## Сборка ASR

Нужны `cmake`, `ninja`, `vulkan-headers`, `spirv-headers`, `shaderc`,
`gtk4-layer-shell`:

```sh
omarchy-pkg-add cmake ninja vulkan-headers spirv-headers gtk4-layer-shell
bin/build-asr
```

Модель (243 МиБ, Q8_0):

```sh
mkdir -p ~/.local/share/diktui/models
curl -L -o ~/.local/share/diktui/models/gigaam-v4-e2e-rnnt-Q8_0.gguf \
  https://huggingface.co/70sh1/gigaam-v4-e2e-rnnt-gguf/resolve/main/gigaam-v4-e2e-rnnt-Q8_0.gguf
```

Проверка:

```sh
bin/test-asr vendor/transcribe.cpp/samples/ru.wav
```

## Приложение

Собрать и запустить:

```sh
bin/build
setsid ./build/diktui >/tmp/diktui.log 2>&1 &
./build/diktui show
```

Управление из терминала:

```sh
./build/diktui start     # начать запись
./build/diktui stop      # остановить и распознать
./build/diktui toggle
./build/diktui show      # окно настроек
./build/diktui status    # JSON: состояние, текст, ошибка, движок, устройства
./build/diktui reset     # сбросить ошибку и заново выбрать устройство
./build/diktui refresh   # перечитать список устройств
./build/diktui clear-error
./build/diktui transcribe FILE.wav   # прогнать готовый WAV (для проверки)
```

Иконка в трее закреплена в баре Omarchy; клик открывает панель, из неё —
настройки. Окно настроек плавающее, в стиле Superwhisper, с цветами текущей
темы Omarchy.

Запись идёт 16 кГц моно, тишина отбрасывается по коротким громким кадрам.
После распознавания текст кладётся в буфер и вставляется через `wtype`
(Ctrl+V, в терминалах Ctrl+Shift+V).

Во время записи вокруг активного окна рисуется пульсирующая рамка цвета
акцента темы (`build/diktui-glow`, GTK4 layer-shell, клики проходят сквозь).

## Если движок упал

`Диктуй` держит ASR не в своём процессе: каждая диктовка запускает
`diktui-transcribe`. Если выбранный GPU/Vulkan-девайс пропал, приложение не
должно падать: оно берёт другой Vulkan-девайс, а если такого нет — переходит
на CPU и продолжает работу.

Что показывает диагностика:

- в настройках, страница «Модель → Вычисления», видны выбранный движок и
  список устройств из `diktui-transcribe --list-devices`;
- `diktui status` отдаёт поля `backend`, `device`, `compute`, `devices`,
  `error`;
- кнопки «Сбросить ошибку» и «Сбросить движок» очищают состояние и заново
  выбирают устройство;
- CLI: `diktui reset` (сброс движка), `diktui refresh` (перечитать устройства),
  `diktui clear-error`.

Типичный случай: после обновления NVIDIA `nvidia-smi` падает с
`Driver/library version mismatch`, Vulkan видит только AMD/CPU, а старый
индекс `--device 1` начинает указывать на CPU. `Диктуй` замечает это при
старте, выбирает оставшийся Vulkan-девайс (AMD) или CPU и пишет об этом в
«Вычислениях». Для возврата GTX 1650 нужен перезапуск системы (или
перезагрузка модулей NVIDIA), а не перезапуск приложения: ASR-процесс
создаётся заново на каждую диктовку. На CPU GigaAM v4 Q8_0 даёт около
8x realtime — медленнее GPU, но диктовка остаётся рабочей.

## Интеграция с Omarchy

Диктуй выбран системной диктовкой (`omarchy-default-dictation` → `diktui`),
Superwhisper остановлен и убран из автозапуска, но остался установленным.
Mouse 5 (в X11 — кнопка 9, в Hyprland — `mouse:276`) привязан на удержание:
нажал — запись, отпустил — распознавание. Штатные `Alt+Space` и `Alt+Alt_R`
тоже работают через `omarchy-dictation`.

Файлы интеграции (не входят в бинарник):

- `~/.config/diktui/hotkeys.lua` — бинды и правила Hyprland;
- `~/.config/hypr/bindings.lua` — строка `dofile` на этот файл;
- `~/.local/bin/omarchy-dictation-diktui` — адаптер Omarchy;
- `~/.config/omarchy/plugins/diktui-panel/` — панель в баре;
- `~/.config/autostart/diktui.desktop` — запуск при входе.

Сборка светящейся рамки требует `gtk4-layer-shell` и `gtk4` (заголовки и
`pkg-config`); в Omarchy они уже стоят вместе с Superwhisper.

Готовые файлы для повторной установки лежат в [`integration/`](integration/README.md).
