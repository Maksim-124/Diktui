# Диктуй

Локальная диктовка для Omarchy: удерживаешь Mouse 5 (или свою клавишу),
говоришь, отпускаешь — текст вставляется в активное поле. GigaAM v4, GPU,
без облака.

План и решения: [PLAN.md](PLAN.md).

## Состояние

M0 — сборка ASR и проверка GigaAM v4.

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
