-- Prints some variables of the game each second, by their names in the link map.
local pinesy = ...
local address = {}
for line in io.lines(os.getenv("WIZBALL_MAP")) do
  local n, a = line:match("^_([%w_]+)%s+=%s+%$(%x+)")
  if n then address[n] = tonumber(a, 16) end
end
local page = { [2] = 10, [3] = 11, [4] = 4, [5] = 5 }
local function byte(name, at)
  local a = address[name] + (at or 0)
  return pinesy.ram_read(0x40000 + page[a >> 13] * 0x2000 + (a & 0x1FFF), 1):byte()
end
-- WIZBALL_POKES: "SECOND:name+offset=value ..."
local pokes = {}
for t, n, i, v in (os.getenv("WIZBALL_POKES") or ""):gmatch("([%d.]+):([%w_]+)%+?(%d*)=(%d+)") do
  pokes[#pokes + 1] = { t = tonumber(t), a = address[n] + (tonumber(i) or 0), v = tonumber(v) }
end
local cpu = manager.machine.devices[":maincpu"]
local last = -1
wizball_state = emu.add_machine_frame_notifier(function()
  local time = manager.machine.time:as_double()
  for i = #pokes, 1, -1 do
    if time >= pokes[i].t then
      cpu.spaces["program"]:write_u8(pokes[i].a, pokes[i].v)
      table.remove(pokes, i)
    end
  end
  local now = math.floor(manager.machine.time:as_double())
  if now == last or now < 8 then return end
  last = now
  local out = {}
  for _, n in ipairs{"ticks", "control", "lives", "level", "ball_y", "ball_vx", "ball_vy", "keys", "piece_count"} do
    if address[n] then out[#out + 1] = n .. " " .. byte(n) end
  end
  print(string.format("state: %d s pc %04X scroll %d %s", now, cpu.state["PC"].value,
    byte("scroll") + 256 * byte("scroll", 1), table.concat(out, " ")) .. " late " .. byte("late") + 256 * byte("late", 1))
end)

-- A Kempston joystick: fire at 18 s, then down, up, right, left, fire, 2 s each.
if os.getenv("WIZBALL_STICK") == "1" then
  local ports = cpu.spaces["io"]
  stick_tap = ports:install_read_tap(0x001F, 0xFF1F, "stick", function(a, v)
    if a & 0xFF ~= 0x1F then return end
    local t = manager.machine.time:as_double()
    if t >= 18 and t < 19 then return 16 end
    local n = math.floor((t - 26) / 2)
    return n >= 0 and n < 5 and (t - 26) % 2 < 1.6 and ({ 4, 8, 1, 2, 16 })[n + 1] or 0
  end)
end
