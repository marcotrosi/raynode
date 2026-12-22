-- Test program for the Lua module, similar to tst/main.c
--
-- make lua
-- lua tst/main.lua [my.graph]

package.cpath = "./out/?.so;" .. package.cpath

local rn = require "raynode"

-- Value <<<
rn.add_type {
   name = "Number", category = "Value", color = "blue",

   { output = "Number", type = "number" },
   { number = "Value", default = 3, min = -1000, max = 1000, step = 0.5 },

   action = function(node)
      return { Number = node.Value }
   end
}

rn.add_type {
   name = "Math", category = "Value", color = "blue",

   { input  = "A",      type = "number" },
   { output = "Number", type = "number" },
   { input  = "B",      type = "number" },
   { select = "Operation", items = {"Add", "Subtract", "Multiply", "Divide"} },

   action = function(node)
      local a, b = node.A, node.B
      if not a then return nil, "A is not connected" end
      if not b then return nil, "B is not connected" end

      if node.Operation == "Add"      then return { Number = a + b } end
      if node.Operation == "Subtract" then return { Number = a - b } end
      if node.Operation == "Multiply" then return { Number = a * b } end
      if b == 0 then return nil, "Division by zero" end
      return { Number = a / b }
   end
}

rn.add_type {
   name = "Text", category = "Value", color = "blue",

   { output = "Text", type = "text" },
   { text   = "Value", default = "the quick brown fox" },

   action = function(node)
      return { Text = node.Value }
   end
}
-- >>>

-- List, a link can also contain a Lua table <<<
rn.add_pin_type("list", "pink")

rn.add_type {
   name = "Split", label = "Split Text", category = "List", color = "purple",

   { input  = "Text", type = "text" },
   { output = "List", type = "list" },

   action = function(node)
      if not node.Text then return nil, "Text is not connected" end
      local words = {}
      for word in node.Text:gmatch("%S+") do
         words[#words + 1] = word
      end
      return { List = words }
   end
}

rn.add_type {
   name = "Sort", label = "Sort List", category = "List", color = "purple",

   { input  = "List", type = "list" },
   { output = "List", type = "list" },
   { bool   = "Reverse" },

   action = function(node)
      if not node.List then return nil, "List is not connected" end
      local sorted = table.move(node.List, 1, #node.List, 1, {}) -- other nodes can use the same list, so never change it
      table.sort(sorted, function(a, b)
         if node.Reverse then return a > b end
         return a < b
      end)
      return { List = sorted }
   end
}

rn.add_type {
   name = "Join", label = "Join List", category = "List", color = "purple",

   { input  = "List",  type = "list" },
   { output = "Text",  type = "text" },
   { output = "Count", type = "number" },
   { text   = "Separator", default = ", " },

   action = function(node)
      if not node.List then return nil, "List is not connected" end
      return { Text = table.concat(node.List, node.Separator), Count = #node.List }
   end
}
-- >>>

-- Show <<<
rn.add_type {
   name = "ShowNumber", label = "Show Number", category = "Show", color = "green",

   { input   = "Number", type = "number" },
   { display = "Result", preview = function(node) -- is called after every change of the graph
      if not node.Number then return nil, "Number is not connected" end
      return string.format("%g", node.Number)
   end },
}

rn.add_type {
   name = "ShowText", label = "Show Text", category = "Show", color = "green",

   { input   = "Text", type = "text" },
   { display = "Result", width = 200, rows = 4 },

   action = function(node) -- is called by Cmd+R
      if not node.Text then return nil, "Text is not connected" end
      return { Result = node.Text }
   end
}

rn.add_type {
   name = "Picture", category = "Show", color = "green",

   { number  = "Cells", default = 8, min = 1, max = 40 },
   { display = "Picture", type = "image", width = 160, rows = 6 },

   action = function(node)
      -- an image is the content of an image file, BMP is easy to write: header, then 3 bytes (blue, green, red) for each pixel
      local size, cells = 160, node.Cells
      local data = {}
      for y = 0, size - 1 do
         for x = 0, size - 1 do
            local is_even = (x * cells // size + y * cells // size) % 2 == 0
            data[#data + 1] = is_even and "\72\214\248" or "\185\63\24"
         end
      end
      data = table.concat(data) -- a line has to be a multiple of 4 bytes, with 160 pixels it is
      return { Picture = string.pack("<c2I4I4I4 I4i4i4I2I2I4I4i4i4I4I4", "BM", 54 + #data, 0, 54, 40, size, size, 1, 24, 0, #data, 0, 0, 0, 0) .. data }
   end
}

rn.add_type {
   name = "Wait", category = "Show", color = "orange",

   { number  = "Seconds", default = 3, min = 0, max = 60, step = 0.5 },
   { bool    = "Fail" },
   { display = "Result", width = 160 },

   action = function(node)
      -- the action waits here, but the window stays usable and Esc cancels it
      local script = node.Fail and "sleep $0; echo 'This error is on purpose' >&2; exit 1" or "sleep $0; echo Waited $0 s"
      local result = rn.execute { "sh", "-c", script, node.Seconds }
      return { Result = result.output }
   end
}

rn.add_type {
   name = "Error", category = "Show", color = "orange",

   { display = "Result" },

   action = function(node)
      return { Result = node.Wrong } -- this name doesn't exist
   end
}
-- >>>

rn.run {
   title = "RAYNODE LUA",
   file  = arg[1],

   -- is shown if there is no file
   nodes = {
      { "three",       "Number",      40,  60 },
      { "two",         "Number",      40, 180, { Value = 2 } },
      { "math",        "Math",       300,  60, { Operation = "Multiply" } },
      { "show_number", "ShowNumber", 600,  60 },
      { "text",        "Text",        40, 320 },
      { "split",       "Split",      300, 320 },
      { "sort",        "Sort",       480, 320 },
      { "join",        "Join",       660, 320 },
      { "show_text",   "ShowText",   920, 320 },
      { "wait",        "Wait",       840,  60 },
      { "picture",     "Picture",     40, 500 },
   },
   links = {
      { "three", "Number", "math",        "A" },
      { "two",   "Number", "math",        "B" },
      { "math",  "Number", "show_number", "Number" },
      { "text",  "Text",   "split",       "Text" },
      { "split", "List",   "sort",        "List" },
      { "sort",  "List",   "join",        "List" },
      { "join",  "Text",   "show_text",   "Text" },
   },
}

-- vim: fdm=marker fmr=<<<,>>>
