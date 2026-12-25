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
base=https://raw.githubusercontent.com/Maksim-124/Diktui/191e632eb34585de53372bc87d7640aadf13a585/downloads
pkg=diktui-testing-0.2.5-1-x86_64.pkg.tar.zst
sha=a8d0b0c4a7fdb571cb9349cf6c0b93bd78865dd73458c238a1ac3d6c03008b90
dir=$(mktemp -d)
trap 'rm -f -- "$dir/$pkg"; rmdir -- "$dir"' EXIT
cd "$dir"
echo 'Загружаю Диктуй · Бета для Omarchy…'
curl --proto '=https' -fL# --retry 2 -o "$pkg" "$base/$pkg"
printf '%s  %s\n' "$sha" "$pkg" | sha256sum --check -
sudo pacman -U "./$pkg"
echo 'Откройте «Диктуй · Бета» в меню приложений Omarchy.'
