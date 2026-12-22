-- runs the Lua tests, called by "make test_lua"
-- needs the test build of the module (out/tests/raynode.so), which presses Cmd+R and closes the window by itself

local folder = arg[0]:match("(.*/)") or "./"
local lua    = arg[-1] or "lua" -- the same Lua that runs this

-- error = the error of the run after the window was closed, "" for none
-- logs  = lines that have to be printed in this order
-- escape = Escape is pressed after 1 s
local cases = {
   { "actions.lua", "position", error = "attempt to index a nil value (local 'x')" },
   { "actions.lua", "wrong",    error = "the node has no input or parameter 'Wrong'" },
   { "actions.lua", "text",     error = "End: my own message" },
   { "actions.lua", "table",    error = "Error without a message" },
   { "actions.lua", "returns",  error = "The action has to return a table, not number" },
   { "actions.lua", "unknown",  error = "The action returns \"Foo\", but there is no output or display with this name" },
   { "actions.lua", "array",    error = "The action returns \"?\"" },
   { "actions.lua", "display",  error = "Result has to be a text, not table" },
   { "actions.lua", "nested",   error = "the window is already open" },
   { "actions.lua", "addtype",  error = "types can't be added while the window is open" },
   { "actions.lua", "unlinked", error = "" },
   { "actions.lua", "values",   error = "" },
   { "actions.lua", "twice",    error = "" },
   { "actions.lua", "out_nil",  error = "Out: The action returns nothing, but the node has an output" },
   { "actions.lua", "out_type", error = "Out: O has to be a number, not string" },

   { "execute.lua", "output",    error = "" },
   { "execute.lua", "stderr",    error = "" },
   { "execute.lua", "big",       error = "" },
   { "execute.lua", "args",      error = "" },
   { "execute.lua", "fail",      error = "End: went wrong" },
   { "execute.lua", "silent",    error = "The program failed without a message" },
   { "execute.lua", "missing",   error = "Can't start \"no-such-program\", is it installed?" },
   { "execute.lua", "catch",     error = "" },
   { "execute.lua", "after",     error = "attempt to index a nil value" },
   { "execute.lua", "after2",    error = "own message after" },
   { "execute.lua", "twice",     error = "execute can be used only once in an action" },
   { "execute.lua", "coro",      error = "execute can't be used in a coroutine of the action" },
   { "execute.lua", "yield",     error = "The action can't use coroutine.yield" },
   { "execute.lua", "empty",     error = "the list is empty, the first text has to be the program" },
   { "execute.lua", "badarg",    error = "argument 2 of the program has to be a string or a number, not boolean" },
   { "execute.lua", "zero",      error = "argument 2 of the program contains a 0 byte" },
   { "execute.lua", "string",    error = "table expected, got string" },
   { "execute.lua", "cancel",    error = "", logs = { "closed" }, escape = true },
   { "execute.lua", "window",    error = "", logs = { "closed" } },
   { "execute.lua", "image",     error = "", needs = "magick" },
   { "execute.lua", "bmp",       error = "", needs = "magick" },
   { "execute.lua", "jpgtext",   error = "I can't be shown, it has to be the content of an image file" },
   { "execute.lua", "broken",    error = "I can't be shown, it has to be the content of an image file" },
   { "execute.lua", "number",    error = "I has to be the content of an image file, not number" },
   { "execute.lua", "outputs",   error = "execute can be used only once in an action, and only if the node has no outputs" },
   { "execute.lua", "queue",     error = "", logs = { "queue\t1", "queue\t2", "queue\t3" } },
   { "execute.lua", "queuefail", error = "The program failed without a message", logs = { "done 1", "closed 1", "closed 2", "closed 3" } },
}

local function has_program(name)
   return os.execute(name .. " -version > /dev/null 2>&1") == true
end

local function check(case, output)
   local problems = {}
   if not output:find("finished " .. case[2], 1, true) then problems[#problems + 1] = "not finished" end

   local error = output:match("TEST error: ([^\n]*)") or "?"
   if case.error == "" and error ~= "" then problems[#problems + 1] = "error: " .. error end
   if case.error ~= "" and not error:find(case.error, 1, true) then problems[#problems + 1] = "error: " .. error end

   local pos = 1
   for _, line in ipairs(case.logs or {}) do
      local found = output:find("LOG\t" .. line .. "\n", pos, true)
      if not found then problems[#problems + 1] = "missing log: " .. line; break end
      pos = found + 1
   end
   if output:find("not here", 1, true) then problems[#problems + 1] = "the action continued" end
   return problems
end

-- a few windows at the same time
local count, failed_count = 0, 0
local batch = 6
for first = 1, #cases, batch do
   local pipes = {}
   for i = first, math.min(first + batch - 1, #cases) do
      local case = cases[i]
      if not case.needs or has_program(case.needs) then
         local command = string.format("%s%s %s%s %s 2>&1", case.escape and "RAYNODE_TEST_ESCAPE=1 " or "", lua, folder, case[1], case[2])
         pipes[#pipes + 1] = { case = case, pipe = io.popen(command) }
      end
   end
   for _, p in ipairs(pipes) do
      local output   = p.pipe:read("a")
      p.pipe:close()
      local problems = check(p.case, output)
      count = count + 1
      if #problems > 0 then
         failed_count = failed_count + 1
         print("FAIL " .. p.case[1] .. " " .. p.case[2] .. ": " .. table.concat(problems, ", "))
      end
   end
end

print(string.format("%-16s %4d checks, %d failed", "lua runs", count, failed_count))
os.exit(failed_count == 0)
