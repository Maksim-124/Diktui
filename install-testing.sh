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
base=https://raw.githubusercontent.com/Maksim-124/Diktui/16ce9302150fe72f46b507b8f6544a845fa0986e/downloads
pkg=diktui-testing-0.2.1-1-x86_64.pkg.tar.zst
sha=8fc4d009b00dda819f4e3b47b165f2850fff65ec54481ed0e1056b80b82f98ee
dir=$(mktemp -d)
trap 'rm -f -- "$dir/$pkg"; rmdir -- "$dir"' EXIT
cd "$dir"
echo 'Загружаю Диктуй · Тест для Omarchy…'
curl --proto '=https' -fL# --retry 2 -o "$pkg" "$base/$pkg"
printf '%s  %s\n' "$sha" "$pkg" | sha256sum --check -
sudo pacman -U "./$pkg"
echo 'Откройте «Диктуй · Тест» в меню приложений Omarchy.'
