-- Managed by Diktui. Loaded from ~/.config/hypr/bindings.lua.
-- Diktui must be in PATH, or replace "diktui" with an absolute path.
local diktui = "diktui"

-- The recording glow draws itself; Hyprland's layer fade would hold back its
-- first frame.
hl.layer_rule({ match = { namespace = "^diktui-edge-glow$" }, no_anim = true, animation = "none" })

-- The settings window is a dialog, not another tiled document.
o.window("diktui", { float = true, center = true, size = { 960, 660 } })

-- Mouse 5 in Superwhisper's UI is X11 button 9 / evdev 276 in Hyprland.
hl.unbind("mouse:276")

hl.bind("mouse:276", function()
  hl.exec_cmd("'" .. diktui .. "' start")
end, { description = "Diktui: start" })

hl.bind("mouse:276", function()
  hl.exec_cmd("'" .. diktui .. "' stop")
end, {
  description = "Diktui: stop",
  release = true,
  non_consuming = true,
  ignore_mods = true,
  transparent = true,
})
