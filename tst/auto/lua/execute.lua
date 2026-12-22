-- one case per call: lua execute.lua <case>, the window is opened and the graph run, see run.lua
-- tests rn.execute, image displays and previews

local rn   = require "raynode"
local case = arg[1]
local png  = "\137PNG\r\n\26\n"

local function log(...)
   print("LOG", ...)
end

-- a variable that tells when it is closed, also if the action is cancelled
local function closing(text)
   return setmetatable({}, { __close = function() log(text) end })
end

local actions = {
   output = function()
      local result = rn.execute { "printf", "a\\000b %s", "x y" }
      assert(result.output == "a\0b x y", #result.output) -- binary safe
      return { T = "ok" }
   end,
   stderr = function()
      local result = rn.execute { "sh", "-c", "echo warn >&2; echo fine" }
      assert(result.error == "warn\n" and result.output == "fine\n")
      return { T = "ok" }
   end,
   big = function()
      local result = rn.execute { "head", "-c", 5000000, "/dev/zero" }
      collectgarbage()
      assert(#result.output == 5000000)
      return { T = "ok" }
   end,
   args = function()
      local result = rn.execute { "echo", 1, 2.5, "ä" }
      assert(result.output == "1 2.5 ä\n", result.output)
      return { T = "ok" }
   end,
   fail    = function() rn.execute { "sh", "-c", "echo 'went wrong' >&2; exit 3" }; log "not here" end,
   silent  = function() rn.execute { "false" } end,
   missing = function() rn.execute { "no-such-program" } end,
   catch   = function()
      local is_ok, message = pcall(rn.execute, { "sh", "-c", "echo oops >&2; exit 1" })
      assert(not is_ok and message == "oops", message)
      return { T = "caught" }
   end,
   after   = function() rn.execute { "true" }; local x; return x.y end,
   after2  = function() rn.execute { "true" }; return nil, "own message after" end,
   twice   = function() rn.execute { "true" }; rn.execute { "true" } end,
   coro    = function()
      local _, message = coroutine.resume(coroutine.create(function() rn.execute { "true" } end))
      error(message, 0)
   end,
   yield   = function() coroutine.yield(1) end,
   empty   = function() rn.execute {} end,
   badarg  = function() rn.execute { "ls", true } end,
   zero    = function() rn.execute { "ls", "a\0b" } end,
   string  = function() rn.execute "ls" end,
   cancel  = function() local c <close> = closing("closed"); rn.execute { "sleep", 30 }; log "not here" end,
   window  = function() local c <close> = closing("closed"); rn.execute { "sleep", 31 }; log "not here" end,
   image   = function() return { I = rn.execute({ "magick", "logo:", "png:-" }).output, T = "png" } end,
   bmp     = function() return { I = rn.execute({ "magick", "rose:", "bmp:-" }).output } end,
   jpgtext = function() return { I = "hello" } end,
   broken  = function() return { I = png .. "garbage" } end,
   number  = function() return { I = 5 } end,
}

rn.add_type {
   name = "Out",
   { output = "O" },
   action = function()
      if case == "outputs" then rn.execute { "true" } end
      return { O = 1 }
   end,
}
rn.add_type { name = "Pre", { display = "P", preview = function() rn.execute { "true" } end } }
rn.add_type {
   name = "PreImage",
   { number = "N", default = 0 },
   { display = "P", type = "image", preview = function(node) if node.N == 1 then return nil end return png end },
}
rn.add_type {
   name = "End",
   { input = "X" }, { display = "T" }, { display = "I", type = "image", width = 200, rows = 6 },
   action = actions[case] or function() return { T = "x" } end,
}

local nodes = {
   { "o", "Out", 20, 20 }, { "e", "End", 300, 20 }, { "p", "Pre", 20, 200 },
   { "q", "PreImage", 20, 300 }, { "r", "PreImage", 20, 400, { N = 1 } },
}
local links = nil
if case == "outputs" then links = { { "o", "O", "e", "X" } } end

-- three programs one after the other
if case == "queue" then
   rn.add_type {
      name = "Q", { number = "N" }, { display = "T" },
      action = function(node)
         local result = rn.execute { "sh", "-c", "sleep 0.2; echo " .. node.N }
         log("queue", result.output)
         return { T = result.output }
      end,
   }
   nodes = { { "a", "Q", 20, 20, { N = 1 } }, { "b", "Q", 20, 120, { N = 2 } }, { "c", "Q", 20, 220, { N = 3 } } }
end

-- the second one fails, the third one is cancelled
if case == "queuefail" then
   rn.add_type {
      name = "Q", { number = "N" }, { display = "T" },
      action = function(node)
         local c <close> = closing("closed " .. node.N)
         rn.execute { "sh", "-c", (node.N == 2) and "exit 1" or "true" }
         log("done " .. node.N)
      end,
   }
   nodes = { { "a", "Q", 20, 20, { N = 1 } }, { "b", "Q", 20, 120, { N = 2 } }, { "c", "Q", 20, 220, { N = 3 } } }
end

rn.run { title = case, nodes = nodes, links = links }
collectgarbage()
print("finished " .. case)
