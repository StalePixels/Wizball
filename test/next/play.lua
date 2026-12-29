-- Plays the game with keys and random numbers of its own, changes the state now
-- and then, and writes each call of the rules with the state that it found.
-- play.py makes the same calls on the computer.
local pinesy = ...
local at = {}
for line in io.lines(os.getenv("WIZBALL_MAP")) do
  local n, a = line:match("^_([%w_]+)%s+=%s+%$(%x+)")
  if n then at[n] = tonumber(a, 16) end
end
local names = {}
for n in os.getenv("WIZBALL_NAMES"):gmatch("%S+") do names[#names + 1] = n end
local cpu = manager.machine.devices[":maincpu"]
local mem, ports = cpu.spaces["program"], cpu.spaces["io"]
local out = io.open(os.getenv("WIZBALL_LOG"), "w")
local started, pass, down, calls = false, 0, 0, 0
local seed = 12345
local function random(n)
  seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
  return (seed >> 12) % n
end
local ENEMIES, FIRST = 4, 0
local CHOICES = { 1, 2, 0, 8, 4, 17, 18, 16, 16, 9, 6, 20, 26 }
local LEVELS = { 2, 4, 3, 5, 1, 0 }

local function set(name, i, v)
  mem:write_u8(at[name] + i, v)
  out:write(string.format("set %s %d %d\n", name, i, v))
end

local function call()
  local what = mem:read_u8(cpu.state["SP"].value + 2)
  if not started then                   -- not before the menu: NextZXOS runs here too
    if what ~= FIRST or manager.machine.time:as_double() < 15 then return end
    started = true
  else
    out:write("state")
    for _, n in ipairs(names) do out:write(" " .. mem:read_u8(at[n])) end
    out:write(string.format(" %d %d\n", mem:read_u16(at.scroll), mem:read_u16(at.late)))
  end
  if what == ENEMIES then
    pass = pass + 1
    if pass % 9 == 1 then down = CHOICES[1 + random(#CHOICES)] end
    local k = pass % 250
    if k == 0 then                      -- another level, by way of a lost ball
      set("level_open", 0, 5)
      set("level", 0, LEVELS[1 + (pass // 250 - 1) % 6])
      set("lives", 0, 5)
      set("shield", 0, 0)
      set("hit", 0, 255)
    elseif k == 5 then                  -- every weapon, and many shots of the enemies
      set("mode", 0, 4)
      set("flags", 0, (pass // 250) % 2 == 0 and 0x5D or 0x69)
      set("icon", 2, 9)
      set("cat_x", 0, 60)
      set("cat_y", 0, 60)
      set("fire_rate", 0, 25)
      set("fire_wait", 0, 5)
      set("shield", 0, 255)
      set("lives", 0, 5)
    end
  end
  local r = random(256)
  mem:write_u8(at.rules_rand, 0x2E)     -- ld l,r / ret
  mem:write_u8(at.rules_rand + 1, r)
  mem:write_u8(at.rules_rand + 2, 0xC9)
  calls = calls + 1
  out:write(string.format("call %d %d %d\n", what, mem:read_u8(at.keys), r))
  if calls % 200 == 0 then out:flush() end
end

rules_tap = mem:install_read_tap(at.rules, at.rules, "rules", function()
  if cpu.state["PC"].value == at.rules then call() end
end)

-- The keys of choice 4: I, O, A, Q, P.
local KEYS = { [0xDF] = { { 4, 1 }, { 2, 2 }, { 1, 16 } }, [0xFD] = { { 1, 4 } }, [0xFB] = { { 1, 8 } } }
port_tap = ports:install_read_tap(0x00FE, 0xFFFE, "ports", function(a, v)
  if not started or a & 0xFF ~= 0xFE then return end
  local bits = 0
  for _, k in ipairs(KEYS[a >> 8] or {}) do
    if down & k[2] ~= 0 then bits = bits | k[1] end
  end
  return (v | 0x1F) & ~bits
end)
closing = emu.add_machine_stop_notifier(function() out:close() end)
