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

Нужны `cmake`, `ninja`, `vulkan-headers`, `spirv-headers`, `shaderc`:

```sh
omarchy-pkg-add cmake ninja vulkan-headers spirv-headers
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
./build/diktui status    # JSON: состояние, текст, ошибка
./build/diktui transcribe FILE.wav   # прогнать готовый WAV (для проверки)
```

Иконка в трее закреплена в баре Omarchy; клик открывает настройки.
Запись идёт 16 кГц моно, тишина отбрасывается по порогу амплитуды.
После распознавания текст кладётся в буфер и вставляется через `wtype`
(Ctrl+V, в терминалах Ctrl+Shift+V).
