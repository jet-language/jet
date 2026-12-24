-- A recursive-descent JSON reader into tables: Lua's standard library has none.
local file = assert(io.open(arg[1], "rb"))
local text = file:read("*a")
file:close()

local find, sub, byte, char = string.find, string.sub, string.byte, string.char
local escapes = { ['"'] = '"', ["\\"] = "\\", ["/"] = "/", b = "\b", f = "\f", n = "\n", r = "\r", t = "\t" }
local null = {}

local function utf8_of(point)
  if point < 0x80 then return char(point) end
  local out = {}
  local lead = 0x40
  while true do
    table.insert(out, 1, char(0x80 + point % 64))
    point = math.floor(point / 64)
    lead = lead / 2
    if point < lead then break end
  end
  return char(256 - 2 * lead + point) .. table.concat(out)
end

local function space(at)
  return (find(text, "[^ \n\r\t]", at)) or #text + 1
end

local function hex4(at)
  assert(find(text, "^%x%x%x%x", at), "bad escape")
  return tonumber(sub(text, at, at + 3), 16)
end

local function read_text(at)
  assert(byte(text, at) == 34, "expected a string")
  at = at + 1
  local stop = assert(find(text, '["\\%c]', at), "unterminated string")
  if byte(text, stop) == 34 then return sub(text, at, stop - 1), stop + 1 end
  local parts = {}
  while true do
    parts[#parts + 1] = sub(text, at, stop - 1)
    local mark = byte(text, stop)
    if mark == 34 then return table.concat(parts), stop + 1 end
    assert(mark == 92 or mark == 127, "control byte in string")
    if mark == 127 then
      parts[#parts + 1] = "\127"
      at = stop + 1
    else
      local kind = sub(text, stop + 1, stop + 1)
      at = stop + 2
      if kind == "u" then
        local point = hex4(at)
        at = at + 4
        if point >= 0xD800 and point < 0xDC00 then
          assert(sub(text, at, at + 1) == "\\u", "lone surrogate")
          local low = hex4(at + 2)
          assert(low >= 0xDC00 and low < 0xE000, "lone surrogate")
          at = at + 6
          point = 0x10000 + (point - 0xD800) * 0x400 + (low - 0xDC00)
        end
        parts[#parts + 1] = utf8_of(point)
      else
        parts[#parts + 1] = assert(escapes[kind], "unknown escape")
      end
    end
    stop = assert(find(text, '["\\%c]', at), "unterminated string")
  end
end

local value

local function array(at)
  local out, count = {}, 0
  at = space(at + 1)
  if byte(text, at) == 93 then return out, at + 1 end
  while true do
    count = count + 1
    out[count], at = value(at)
    at = space(at)
    local mark = byte(text, at)
    at = at + 1
    if mark == 93 then return out, at end
    assert(mark == 44, "expected , or ]")
  end
end

local function object(at)
  local out = {}
  at = space(at + 1)
  if byte(text, at) == 125 then return out, at + 1 end
  while true do
    local key
    key, at = read_text(space(at))
    assert(out[key] == nil, "duplicate key")
    at = space(at)
    assert(byte(text, at) == 58, "expected :")
    out[key], at = value(at + 1)
    at = space(at)
    local mark = byte(text, at)
    at = at + 1
    if mark == 125 then return out, at end
    assert(mark == 44, "expected , or }")
  end
end

value = function(at)
  at = space(at)
  local mark = byte(text, at)
  if mark == 34 then return read_text(at) end
  if mark == 123 then return object(at) end
  if mark == 91 then return array(at) end
  if sub(text, at, at + 3) == "true" then return true, at + 4 end
  if sub(text, at, at + 4) == "false" then return false, at + 5 end
  if sub(text, at, at + 3) == "null" then return null, at + 4 end
  local _, stop = find(text, "^-?%d+%.?%d*[eE]?[+-]?%d*", at)
  return assert(tonumber(sub(text, at, assert(stop, "expected a value"))), "bad number"), stop + 1
end

local records = 0
local tree
for _ = 1, 20 do
  local at
  tree, at = value(1)
  assert(space(at) == #text + 1, "extra text")
  records = records + #tree
end
local score, passed, city_bytes = 0, 0, 0
for _, item in ipairs(tree) do
  score = score + item.score
  if item.ok then passed = passed + 1 end
  city_bytes = city_bytes + #item.city
end
io.write(string.format("records %d score %d passed %d city_bytes %d\n", records, score, passed, city_bytes))
