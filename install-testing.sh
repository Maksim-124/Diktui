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
base=https://raw.githubusercontent.com/Maksim-124/Diktui/3c2ba1a29de823ddbfa3630c1b01ed0d33f15a3c/downloads
pkg=diktui-testing-0.2.6-1-x86_64.pkg.tar.zst
sha=08ef5ebb59bc0d4b731267a1f35db3758c85794e1955892fb2e0d643c82821c0
dir=$(mktemp -d)
trap 'rm -f -- "$dir/$pkg"; rmdir -- "$dir"' EXIT
cd "$dir"
echo 'Загружаю Диктуй · Бета для Omarchy…'
curl --proto '=https' -fL# --retry 2 -o "$pkg" "$base/$pkg"
printf '%s  %s\n' "$sha" "$pkg" | sha256sum --check -
sudo pacman -U "./$pkg"
echo 'Откройте «Диктуй · Бета» в меню приложений Omarchy.'
