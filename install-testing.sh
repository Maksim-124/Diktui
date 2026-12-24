#!/usr/bin/env bash
# Run as the desktop user. Only pacman needs administrator privileges.
set -euo pipefail
if (( EUID == 0 )); then
  echo 'Запустите команду без sudo. Установщик сам запросит пароль.' >&2
  exit 1
fi
if [[ $(uname -m) != x86_64 ]] || ! command -v pacman >/dev/null; then
  echo 'Этот пакет предназначен для Omarchy x86_64.' >&2
  exit 1
fi
base=https://raw.githubusercontent.com/Maksim-124/Diktui/5cbe5b7772fe88a109ace0773ba3e30357e2f4ab/downloads
pkg=diktui-testing-0.2.3-1-x86_64.pkg.tar.zst
sha=3f0a00823df8c4fdfac1306ed6ea491917e753867dff939da3477e603f25986f
dir=$(mktemp -d)
trap 'rm -f -- "$dir/$pkg"; rmdir -- "$dir"' EXIT
cd "$dir"
echo 'Загружаю Диктуй · Тест для Omarchy…'
curl --proto '=https' -fL# --retry 2 -o "$pkg" "$base/$pkg"
printf '%s  %s\n' "$sha" "$pkg" | sha256sum --check -
sudo pacman -U "./$pkg"
echo 'Откройте «Диктуй · Тест» в меню приложений Omarchy.'
