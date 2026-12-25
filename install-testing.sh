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
base=https://raw.githubusercontent.com/Maksim-124/Diktui/18221cfbdea2fdcb37e0cdc84668eaeabff05598/downloads
pkg=diktui-testing-0.2.8-1-x86_64.pkg.tar.zst
sha=695412fa1deef19f275c8161705f60fd69522c93f0b623759f576ae0c0a370ef
dir=$(mktemp -d)
trap 'rm -f -- "$dir/$pkg"; rmdir -- "$dir"' EXIT
cd "$dir"
echo 'Загружаю Диктуй · Бета для Omarchy…'
curl --proto '=https' -fL# --retry 2 -o "$pkg" "$base/$pkg"
printf '%s  %s\n' "$sha" "$pkg" | sha256sum --check -
sudo pacman -U "./$pkg"
echo 'Откройте «Диктуй · Бета» в меню приложений Omarchy.'
