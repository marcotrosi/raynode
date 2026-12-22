-- GUI for ImageMagick in Lua, needs the program "magick"
-- A small version of examples/imagemagick, to compare Lua and C
--
-- with an installed module:         lua main.lua
-- in the folder of raynode itself:  LUA_CPATH="./out/?.so;;" lua examples/imagemagick_lua/main.lua

local rn = require "raynode"

-- An image in a link is a list of arguments for magick. Every node adds its part, and only Save and View run the command.

-- Other nodes can use the same list, so it is never changed, only copied
local function add(list, ...)
   local copy = table.move(list, 1, #list, 1, {})
   for _, arg in ipairs {...} do
      copy[#copy + 1] = arg
   end
   return copy
end

-- type with an image as input and output, get_args returns the arguments that are added
local function add_filter(filter, get_args)
   table.insert(filter, 1, { input  = "Image", type = "image" })
   table.insert(filter, 2, { output = "Image", type = "image" })
   filter.action = function(node)
      if not node.Image then return nil, "Image is not connected" end
      return { Image = add(node.Image, get_args(node)) }
   end
   rn.add_type(filter)
end

rn.add_type {
   name = "Load", label = "Load Image", category = "Input/Output", color = "blue",

   { output = "Image", type = "image" },
   { text   = "File", default = "logo:" }, -- test image that is part of ImageMagick

   action = function(node)
      if node.File == "" then return nil, "File is empty" end
      return { Image = { "magick", node.File } }
   end
}

add_filter(
   { name = "Blur", category = "Filter", color = "purple",
     { number = "Radius", default = 5 } },
   function(node) return "-blur", "0x" .. node.Radius end)

add_filter(
   { name = "Resize", category = "Size", color = "teal",
     { number = "Percent", default = 50, min = 1, max = 1000 } },
   function(node) return "-resize", node.Percent .. "%" end)

add_filter(
   { name = "Rotate", category = "Size", color = "teal",
     { number = "Angle", default = 90, min = -180, max = 180 } },
   function(node) return "-rotate", node.Angle end)

add_filter(
   { name = "Flip", category = "Size", color = "teal",
     { select = "Direction", items = {"Horizontal", "Vertical"} } },
   function(node) return node.Direction == "Horizontal" and "-flop" or "-flip" end)

add_filter({ name = "Grayscale", category = "Color", color = "purple" }, function() return "-colorspace", "Gray" end)

rn.add_type {
   name = "View", label = "View Image", category = "Input/Output", color = "green",

   { input   = "Image", type = "image" },
   { display = "Preview", type = "image", width = 240, rows = 8 },

   action = function(node)
      if not node.Image then return nil, "Image is not connected" end
      local result = rn.execute(add(node.Image, "png:-")) -- writes the image to the output instead of a file
      return { Preview = result.output }
   end
}

local function get_save_command(node)
   if not node.Image then return nil, "Image is not connected" end
   if node.File == "" then return nil, "File is empty" end
   return add(node.Image, node.File)
end

rn.add_type {
   name = "Save", label = "Save Image", category = "Input/Output", color = "green",

   { input   = "Image", type = "image" },
   { text    = "File", default = "output.png" },
   { display = "Command", width = 240, rows = 4, preview = function(node)
      local command, message = get_save_command(node)
      if not command then return nil, message end
      return rn.get_command_text(command)
   end },

   action = function(node)
      local command, message = get_save_command(node)
      if not command then return nil, message end
      rn.execute(command) -- an error is shown at the node
   end
}

rn.run {
   title = "RAYNODE IMAGEMAGICK LUA",
   file  = arg[1],

   nodes = {
      { "load",   "Load",       40,  60 },
      { "blur",   "Blur",      290,  60 },
      { "rotate", "Rotate",    490,  60, { Angle = 15 } },
      { "view",   "View",      720,  60 },
      { "save",   "Save",      720, 330 },
   },
   links = {
      { "load",   "Image", "blur",   "Image" },
      { "blur",   "Image", "rotate", "Image" },
      { "rotate", "Image", "view",   "Image" },
      { "rotate", "Image", "save",   "Image" },
   },
}
