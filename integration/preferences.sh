# Embedded in the application. Each invocation changes at most one preference.
set -euo pipefail
app=$1 exe=$2 action=$3 value=$4
config=${XDG_CONFIG_HOME:-$HOME/.config}
prefs=$config/$app
startup=$config/autostart/$app.desktop
panel=$config/omarchy/plugins/$app-panel
id=diktui.panel
if [[ $app == diktui-testing ]]; then id=diktui.testing; fi
current=$(omarchy-default-dictation 2>/dev/null || true)
fail() { echo "$1" >&2; exit 1; }
write() {
    local tmp
    tmp=$(mktemp "$1.XXXXXX")
    printf '%s\n' "$2" > "$tmp"
    chmod 644 "$tmp"
    mv -fT "$tmp" "$1"
}
case "$action:$value" in
  startup:on)
    mkdir -p "$config/autostart"
    bin=${exe//%/%%}
    write "$startup" "[Desktop Entry]
Type=Application
Name=$app
Exec=\"$bin\" --background
Icon=$app
Terminal=false
X-GNOME-Autostart-enabled=true"
    ;;
  startup:off) rm -f -- "$startup" ;;
  widget:on)
    mkdir -p "$panel"
    write "$panel/Panel.qml" "$5"
    write "$panel/manifest.json" "$6"
    omarchy-plugin-validate "$panel" >/dev/null
    omarchy-shell shell rescanPlugins >/dev/null
    omarchy-plugin-enable "$id" right >/dev/null
    ;;
  widget:off) omarchy-plugin-disable "$id" >/dev/null ;;
  system:on)
    command -v "omarchy-dictation-$app" >/dev/null || fail "Установите адаптер диктовки Omarchy."
    if [[ $current != "$app" ]]; then
        mkdir -p "$prefs"
        write "$prefs/previous-dictation" "$current"
        omarchy-dictation-use "$app" >/dev/null
        hyprctl reload >/dev/null
    fi
    ;;
  system:off)
    if [[ $current == "$app" ]]; then
        [[ -f $prefs/previous-dictation ]] || fail "Выберите другую диктовку в настройках Omarchy."
        previous=$(cat "$prefs/previous-dictation")
        if [[ -n $previous ]]; then
            omarchy-dictation-use "$previous" >/dev/null
        else
            # Restore the initial state with no backend selected.
            flock -w 5 "$config/omarchy/defaults/dictation.lock" bash -c '
              if [[ $(omarchy-default-dictation) == "$1" ]]; then rm -f -- "$2"; fi
            ' _ "$app" "$config/omarchy/defaults/dictation"
        fi
        hyprctl reload >/dev/null
    fi
    ;;
  finish:on) mkdir -p "$prefs"; write "$prefs/setup-complete" yes ;;
  read:off) ;;
  *) exit 2 ;;
esac
current=$(omarchy-default-dictation 2>/dev/null || true)
if [[ -f $startup ]] && ! grep -qiE '^(Hidden=true|X-GNOME-Autostart-enabled=false)' "$startup"; then echo startup; fi
if [[ $current == "$app" ]]; then echo system; fi
if [[ -f $prefs/setup-complete ]]; then echo finish; fi
if plugins=$(omarchy-shell shell listPlugins 2>/dev/null); then
    if jq -e --arg id "$id" 'any(.[]; .id == $id and .enabled)' <<<"$plugins" >/dev/null; then echo widget; fi
else
    echo unavailable
fi
