-- mistakes in types and in the example graph: each one has to stop the script with a message and the line in this file
-- no window is opened

local rn = require "raynode"

local count, failed_count = 0, 0

-- f has to fail with a message that contains expected
local function fails(expected, f, ...)
   local is_ok, message = pcall(f, ...)
   local is_good = not is_ok and message:find(expected, 1, true) and (message:find("mistakes.lua:%d+:") ~= nil)
   count = count + 1
   if not is_good then
      failed_count = failed_count + 1
      print("FAIL", expected, "->", message)
   end
end

-- a function that adds the type, with a new name if it has none
local type_count = 0
local function add(description)
   type_count = type_count + 1
   description.name = description.name or ("T" .. type_count)
   return function() rn.add_type(description) end
end

-- a function that opens the window with this graph
local function open(graph)
   return function() rn.run(graph) end
end

-- types
fails("table expected",                  function() rn.add_type("x") end)
fails("'name' is missing",               function() rn.add_type {} end)
fails("unknown field 'colour'",          add { colour = "red" })
fails("unknown color 'rosa'",            add { color = "rosa" })
fails("'name' has to be a string",       add { name = 5 })
fails("'action' has to be a function",   add { action = 5 })
fails("row 1 has to be a table",         add { 5 })
fails("row 1 needs one of",              add { {} })
fails("unknown field 'typ'",             add { { input = "A", typ = "number" } })
fails("unknown pin type 'foo'",          add { { input = "A", type = "foo" } })
fails("name is used twice",              add { { input = "A" },  { number = "A" } })
fails("name is used twice",              add { { output = "A" }, { display = "A" } })
fails("name is used twice",              add { { input = "A" },  { input = "A" } })
fails("'default' is not between",        add { { number = "A", default = 500 } })
fails("'min' is larger",                 add { { number = "A", min = 5, max = 1 } })
fails("'step' has to be",                add { { number = "A", step = 0 } })
fails("'default' has to be a number",    add { { number = "A", default = "1" } })
fails("has to be true or false",         add { { bool = "A", default = 1 } })
fails("has to be a list",                add { { select = "A" } })
fails("'items' is empty",                add { { select = "A", items = {} } })
fails("list of strings",                 add { { select = "A", items = {1, 2} } })
fails("is not one of the items",         add { { select = "A", items = {"a"}, default = "b" } })
fails("'preview' has to be a function",  add { { display = "A", preview = 1 } })
fails("only one display",                add { { display = "A", preview = print }, { display = "B", preview = print } })
fails("'width' has to be",               add { { display = "A", width = -1 } })
fails("'type' has to be text or image",  add { { display = "A", type = "video" } })

rn.add_type { name = "Same" }
fails("already a type", function() rn.add_type { name = "Same" } end)

-- pin types
rn.add_pin_type("mask", "pink")
rn.add_pin_type("plain")
fails("already a pin type", function() rn.add_pin_type("mask") end)
fails("already a pin type", function() rn.add_pin_type("image") end)
fails("unknown color",      function() rn.add_pin_type("m2", "x") end)

-- the example graph
rn.add_type {
   name = "N",
   { output = "O", type = "number" }, { input = "I", type = "number" }, { input = "M", type = "mask" },
   { number = "V" }, { select = "S", items = {"a", "b"} }, { bool = "B" }, { text = "T" },
}
rn.add_type { name = "Both", { input = "X" }, { output = "X" } } -- an input and an output can have the same name

fails("unknown field 'node'",  open { node = {} })
fails("'title' has to be",     open { title = 1 })
fails("node 1 has to be",      open { nodes = { 1 } })
fails("node 1 has to be",      open { nodes = { { "a", "N" } } })
fails("unknown type 'Q'",      open { nodes = { { "a", "Q", 0, 0 } } })
fails("exists twice",          open { nodes = { { "a", "N", 0, 0 }, { "a", "N", 0, 0 } } })

for _, values in ipairs { {Q = 1}, {V = "1"}, {S = "c"}, {S = 1}, {B = 1}, {T = 1}, {1} } do
   fails("the value doesn't fit", open { nodes = { { "a", "N", 0, 0, values } } })
end

local two = { { "a", "N", 0, 0, { V = 2.5, S = "b", B = true, T = "x" } }, { "b", "N", 0, 0 } }
local links = {
   { { "a", "O", "c", "I" }, "no node 'c'" },
   { { "a", "Q", "b", "I" }, "has no output 'Q'" },
   { { "a", "O", "b", "Q" }, "has no input 'Q'" },
   { { "a", "O", "b", "M" }, "can't be linked" },
   { { "a", "O", "a", "I" }, "can't be linked" },
   { { "a", "O" },           "link 1 has to be" },
}
for _, link in ipairs(links) do
   fails(link[2], open { nodes = two, links = { link[1] } })
end

-- a table that contains itself can't be copied
local loop = {}
loop[1] = loop
fails("too many tables", function() rn.add_type(loop) end)

-- names of kept values must survive the garbage collector
for i = 1, 200 do
   rn.add_type { name = "gc" .. i, { select = "S", items = {"a" .. i, "b"} } }
   collectgarbage()
end

-- version
count = count + 1
if not (type(rn.version) == "string" and rn.version:match("^%d+%.%d+%.%d+$")) then
   failed_count = failed_count + 1
   print("FAIL", "version", rn.version)
end

-- command text
for _, case in ipairs { { {"ls", "-l"}, "ls -l" }, { {"a b", "it's", ""}, "a b 'it'\\''s' ''" }, { {"x", 1, 2.5}, "x 1 2.5" } } do
   local text = rn.get_command_text(case[1])
   count = count + 1
   if text ~= case[2] then
      failed_count = failed_count + 1
      print("FAIL", "get_command_text", text)
   end
end
fails("the first text has to be the program", function() rn.get_command_text {} end)
fails("table expected",                       function() rn.get_command_text() end)
fails("only be used in an action",            function() rn.execute { "ls" } end)

print(string.format("%-16s %4d checks, %d failed", "lua mistakes", count, failed_count))
os.exit(failed_count == 0)
