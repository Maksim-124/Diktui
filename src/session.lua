-- Evaluated by hyprctl. Keep the handles so only our own bindings are removed.
if diktui_session then
  for _, binding in ipairs(diktui_session) do binding:remove() end
end
diktui_session = {}
local function bind(keys, callback, options)
  table.insert(diktui_session, hl.bind(keys, callback, options))
end

local count = 0
local function push_to_talk(hold)
  if hold == "" then return end
  local alt = hold == "Alt_R"
  if alt then hold = "ALT + Alt_R" end
  local held = false
  bind(hold, function()
    if held then return end
    held = true
    count = count + 1
    if count > 1 then return end
    hl.exec_cmd(command .. " start")
  end, { description = "Diktui session: start", ignore_mods = alt })
  bind(hold, function()
    if not held then return end
    count = count - 1
    if count == 0 then hl.exec_cmd(command .. " stop") end
    held = false
  end, { description = "Diktui session: stop", release = true,
         transparent = true, non_consuming = true, ignore_mods = true })
end
push_to_talk(hold)
push_to_talk(alternate)
if toggle ~= "" then
  bind(toggle, function() hl.exec_cmd(command .. " toggle") end,
    { description = "Diktui session: toggle" })
end
