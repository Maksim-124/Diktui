# Интеграция Диктуя с Omarchy

Здесь лежат файлы, которые не входят в бинарник, но нужны для работы
системной диктовки, панели в баре и автозапуска.

Обычно всё это устанавливается автоматически: `./bin/install` из репозитория
или `diktui-setup` после установки пакета. Ниже — ручная установка.

## 1. Бинарники

После сборки:

```sh
sudo install -Dm755 build/diktui /usr/bin/diktui
sudo install -Dm755 build/diktui-glow /usr/lib/diktui/diktui-glow
sudo install -Dm755 build/asr/bin/transcribe-cli /usr/bin/diktui-transcribe
```

Без установки в систему все три бинарника можно положить в `~/.local/bin`
и добавить его в `PATH`.

## 2. Адаптер Omarchy

```sh
sudo install -Dm755 integration/omarchy-dictation-diktui /usr/bin/omarchy-dictation-diktui
omarchy-dictation-use diktui
```

Штатные `Alt+Space` и `Alt+Alt_R` после `hyprctl reload` будут вызывать
`diktui start/stop/toggle`.

## 3. Hyprland: Mouse 5 и плавающее окно

```sh
install -Dm644 integration/hotkeys.lua ~/.config/diktui/hotkeys.lua
```

В `~/.config/hypr/bindings.lua` добавьте:

```lua
-- Diktui managed shortcuts BEGIN
dofile((os.getenv("HOME") or "") .. "/.config/diktui/hotkeys.lua")
-- Diktui managed shortcuts END
```

Затем `hyprctl reload`. Mouse 5 — это `mouse:276` (в X11 — кнопка 9).

## 4. Панель в баре

```sh
mkdir -p ~/.config/omarchy/plugins/diktui-panel
cp integration/panel/manifest.json integration/panel/Panel.qml \
   ~/.config/omarchy/plugins/diktui-panel/
omarchy plugin enable diktui.panel right
omarchy restart shell
```

Иконка микрофона появится в баре. Клик открывает панель, правый клик —
настройки.

## 5. Автозапуск и лаунчер

```sh
install -Dm644 integration/diktui-autostart.desktop ~/.config/autostart/diktui.desktop
install -Dm644 integration/diktui.desktop ~/.local/share/applications/diktui.desktop
install -Dm644 src/icons/diktui.svg ~/.local/share/icons/hicolor/scalable/apps/diktui.svg
```

Если бинарник лежит не в `/usr/bin`, поправьте `Exec=` на его путь.

## 6. Отключение Superwhisper (по желанию)

```sh
systemctl --user disable --now superwhisper.service
omarchy-dictation-use diktui
```

Superwhisper останется установленным. Вернуться можно так:

```sh
systemctl --user enable --now superwhisper.service
omarchy-dictation-use superwhisper
```
