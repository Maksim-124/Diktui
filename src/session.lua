-- Evaluated by hyprctl. Keep the handles so only our own bindings are removed.
if diktui_session then
  for _, binding in ipairs(diktui_session) do binding:remove() end
end
diktui_session = {}
local function bind(keys, callback, options)
  table.insert(diktui_session, hl.bind(keys, callback, options))
end

if hold ~= "" then
  local held = false
  bind(hold, function()
    held = true
    hl.exec_cmd(command .. " start")
  end, { description = "Diktui session: start" })
  bind(hold, function()
    if held then hl.exec_cmd(command .. " stop") end
    held = false
  end, { description = "Diktui session: stop", release = true,
         transparent = true, non_consuming = true, ignore_mods = true })
end
if toggle ~= "" then
  bind(toggle, function() hl.exec_cmd(command .. " toggle") end,
    { description = "Diktui session: toggle" })
end
