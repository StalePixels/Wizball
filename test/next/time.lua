-- The time of each part of a frame, in T-states at 28 MHz, while the ball rolls
-- through a level with every weapon. Prints the mean and the most.
local pinesy = ...
local at = {}
for line in io.lines(os.getenv("WIZBALL_MAP")) do
  local n, a = line:match("^_?([%w_]+)%s+=%s+%$(%x+)")
  if n then at[n] = tonumber(a, 16) end
end
local cpu = manager.machine.devices[":maincpu"]
local mem = cpu.spaces["program"]
local function now() return manager.machine.time:as_double() end
local sum, most, count = {}, {}, {}
local open_name, open_at
local function close()
  if not open_name then return end
  local t = (now() - open_at) * 28e6
  sum[open_name] = (sum[open_name] or 0) + t
  count[open_name] = (count[open_name] or 0) + 1
  most[open_name] = math.max(most[open_name] or 0, t)
  open_name = nil
end
local function part(address, name)
  local t
  t = mem:install_read_tap(address, address, name, function()
    if cpu.state["PC"].value ~= address or now() < 34 then return end
    local n = name
    if name == "rules" or name == "view" then n = name .. " " .. mem:read_u8(cpu.state["SP"].value + 2) end
    close()
    open_name, open_at = n, now()
  end)
  return t
end
taps = { part(at.rules, "rules"), part(at.view, "view"), part(at.tick_wait, "idle"), part(at.keys_read, "keys") }
-- Inside a call of the view: the sprites end at the last write to their port,
-- then the columns, then the panel.
local ports, last_sprite, columns = cpu.spaces["io"]
sprite_tap = ports:install_write_tap(0x0057, 0xFF57, "sprite", function(a) if a & 0xFF == 0x57 then last_sprite = now() end end)
local panel = at.panel_frame & 0xFFFF
panel_tap = mem:install_read_tap(panel, panel, "panel", function()
  if cpu.state["PC"].value ~= panel or not open_name or open_name ~= "view 2" then return end
  local t = now()
  local function add(n, d)
    d = d * 28e6
    sum[n], count[n], most[n] = (sum[n] or 0) + d, (count[n] or 0) + 1, math.max(most[n] or 0, d)
  end
  add(" sprites", last_sprite - open_at)
  add(" columns", t - last_sprite)
  close()
  open_name, open_at = " panel", t
end)
local set = false
setter = emu.add_machine_frame_notifier(function()
  if now() > 33.5 and not set then
    set = true
    for n, v in pairs{ mode = 4, flags = 0x5D, cat_x = 60, cat_y = 60, fire_rate = 25, fire_wait = 5, ball_vx = 0x20 } do mem:write_u8(at[n], v) end
    mem:write_u8(at.icon + 2, 9)
  end
  if set then mem:write_u8(at.shield, 200) end
end)
stopper = emu.add_machine_stop_notifier(function()
  for n, s in pairs(sum) do
    print(string.format("time: %-10s mean %7.0f most %7.0f of 560000, %d times", n, s / count[n], most[n], count[n]))
  end
  print("time: late " .. mem:read_u16(at.late))
end)
