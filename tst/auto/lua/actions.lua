-- one case per call: lua actions.lua <case>, the window is opened and the graph run, see run.lua

local rn   = require "raynode"
local case = arg[1]

local actions = {
   position = function(node) local x = nil; return x.y end,
   wrong    = function(node) return { Result = node.Wrong } end,
   text     = function(node) return nil, "my own message" end,
   table    = function(node) error({}) end,
   returns  = function(node) return 5 end,
   unknown  = function(node) return { Foo = 1 } end,
   array    = function(node) return { 1 } end,
   display  = function(node) return { Result = {} } end,
   nested   = function(node) rn.run {} end,
   addtype  = function(node) rn.add_type { name = "later" } end,
   unlinked = function(node) assert(node.I == nil); return { Result = "unlinked ok" } end,
   values   = function(node)
      assert(math.type(node.W) == "integer" and node.W == 3)
      assert(node.F == 0.1 and node.B == true and node.S == "b" and node.T == "ü\"x")
      collectgarbage()
      return { Result = 12.5 }
   end,
}

local out_actions = {
   out_nil  = function() end,
   out_type = function() return { O = "x" } end,
}

rn.add_type {
   name = "End",
   { input = "I" },
   { number = "W", default = 3 },
   { number = "F", default = 0.1, min = 0, max = 1, step = 0.1 },
   { bool = "B", default = true },
   { select = "S", items = {"a", "b"}, default = "b" },
   { text = "T", default = "ü\"x" },
   { display = "Result" },
   action = actions[case] or function(node) return { Result = "x" } end,
}

rn.add_type { name = "Out", { output = "O", type = "number" }, action = out_actions[case] }

local links = out_actions[case] and { { "o", "O", "e", "I" } } or nil

-- the window can be opened again after it was closed
for _ = 1, (case == "twice") and 2 or 1 do
   rn.run { title = case, nodes = { { "o", "Out", 20, 20 }, { "e", "End", 300, 20 } }, links = links }
end

print("finished " .. case)
