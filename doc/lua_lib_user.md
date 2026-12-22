# Using raynode in Lua

This guide is for programmers who want to build a node editor with raynode in Lua, without any C. For C, see [Using raynode in C](c_lib_user.md).

- [Install](#install)
- [Your first nodes](#your-first-nodes)
- [Node types](#node-types)
- [Actions](#actions)
- [Values in links](#values-in-links)
- [Start another program](#start-another-program)
- [Show something without a run](#show-something-without-a-run)
- [Open the window](#open-the-window)
- [Mistakes](#mistakes)

## Install

raynode is a Lua module, a file called `raynode.so`. It needs [raylib](https://www.raylib.com) and the headers of Lua. The paths are at the top of the makefile, change them there or on the command line:

```sh
make lua
make install_lua PREFIX=/path/to/folder
```

`make lua` creates `out/raynode.so`, and `make install_lua` copies it to `lib` in `PREFIX`. Without `PREFIX` it uses `/usr/local`, and with `LUA_DIR` you can choose the folder directly. The folder has to be in the `package.cpath` of Lua, for example with the environment variable `LUA_CPATH`.

raylib is inside of `raynode.so`, so only Lua has to be installed to use it. The module is built for one version of Lua, the one whose headers were used.

`rn.version` is the version of raynode, a text like `"0.1.0"`. Before 1.0.0 every new minor version can break your script, see [CHANGELOG.md](../CHANGELOG.md).

raynode is developed on macOS. On other systems the makefile has to be adapted.

## Your first nodes

A node type is a table. The rows of the node are in a list, in the order they are shown, and the action is a function that is called when the graph runs. This program calculates 3 * 2 when you press Cmd+R:

```lua
-- my_nodes.lua
local rn = require "raynode"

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
   { input  = "B",      type = "number" },
   { output = "Number", type = "number" },
   { select = "Operation", items = {"Add", "Multiply"}, default = "Multiply" },

   action = function(node)
      if not node.A then return nil, "A is not connected" end
      if not node.B then return nil, "B is not connected" end

      if node.Operation == "Add" then
         return { Number = node.A + node.B }
      end
      return { Number = node.A * node.B }
   end
}

-- no output, so this is an end node: a run starts here and calls everything it depends on
rn.add_type {
   name = "Show", label = "Show Number", category = "Show", color = "green",

   { input   = "Number", type = "number" },
   { display = "Result" },

   action = function(node)
      if not node.Number then return nil, "Number is not connected" end
      return { Result = string.format("%g", node.Number) }
   end
}

rn.run {
   title = "My nodes",
   file  = arg[1], -- a graph file, Cmd+S saves to it

   -- the graph that is shown if there is no file
   nodes = {
      { "three", "Number",  40,  60 },
      { "two",   "Number",  40, 180, { Value = 2 } },
      { "math",  "Math",   290,  60 },
      { "show",  "Show",   560,  60 },
   },
   links = {
      { "three", "Number", "math", "A" },
      { "two",   "Number", "math", "B" },
      { "math",  "Number", "show", "Number" },
   },
}
```

```sh
lua my_nodes.lua
```

Larger examples are [tst/main.lua](../tst/main.lua) and [examples/imagemagick_lua](../examples/imagemagick_lua/main.lua).

## Node types

`rn.add_type` adds a node type. These are the fields of the table:

| Field | Meaning | Default |
|---|---|---|
| `name` | name of the type, used in graph files, has to be unique | required |
| `label` | title of the node | the name |
| `category` | group in the menu | `"Other"` |
| `color` | of the header: `"default"`, `"gray"`, `"red"`, `"orange"`, `"yellow"`, `"green"`, `"teal"`, `"blue"`, `"purple"` or `"pink"`. The theme decides how it looks, and the text color is chosen automatically. | `"default"` |
| `action` | function that is called when the graph runs | no action |
| `[1]`, `[2]`, ... | the rows of the node, see below | no rows |

Each row is a table. The first field tells what it is, and its value is the name:

| Row | Other fields and their defaults | In the action |
|---|---|---|
| `{ input = "A" }` | `type = "any"` | the value of the linked output, `nil` if there is no link |
| `{ output = "A" }` | `type = "any"` | returned by the action |
| `{ number = "A" }` | `default = 0`, `min = 0`, `max = 100`, `step = 1` | a number, an integer if `step` and `default` are whole numbers |
| `{ bool = "A" }` | `default = false` | `true` or `false` |
| `{ select = "A", items = {"x", "y"} }` | `default` is the first item | the text of the item |
| `{ text = "A" }` | `default = ""` | a string |
| `{ display = "A" }` | `type = "text"` or `"image"`, `width = 140`, `rows = 1`, `preview` | returned by the action |

Inputs and parameters are in the same table for the action, so they need different names. Outputs and displays are returned in the same table, so they need different names, too. An input and an output can have the same name.

Pin types decide which pins can be linked: `"any"`, `"image"`, `"audio"`, `"video"`, `"text"`, `"number"`, and your own ones:

```lua
rn.add_pin_type("list", "pink") -- the color is optional, like the color of a node
```

## Actions

The action gets one table, here called `node`, with the values of the inputs and the parameters. A name that the node doesn't have is an error, so typing mistakes are found.

It returns a table with the values of the outputs and the displays:

```lua
action = function(node)
   return { Number = node.A + node.B, Result = "it worked" }
end
```

- Every output needs a value, otherwise the nodes after it would think they are not linked. If the node has no output, the action can also return nothing.
- An output of the pin type `"number"` has to get a number, one of the type `"text"` a string. All other types can get any Lua value.
- A text display gets a string or a number.
- An image display gets the content of an image file as a string, for example what a program wrote. PNG always works, BMP, GIF and QOI work too.

If something is wrong, return `nil` and a message. It is shown at the node, and the run stops:

```lua
if not node.A then return nil, "A is not connected" end
```

`error("...")` works too, Lua then adds the file and the line, which is good for real mistakes in the code.

Nothing runs by itself while the graph is edited. Cmd+R or Shift+Enter starts a run: raynode calls the actions of the end nodes and of all nodes they depend on, every node once. An end node is a node with an action but without outputs. If end nodes are selected, only those are run.

## Values in links

The value in a link is a normal Lua value, also a table. The same value can go to many nodes, so **never change a table that you got as input**, create a new one:

```lua
action = function(node)
   local sorted = table.move(node.List, 1, #node.List, 1, {}) -- a copy
   table.sort(sorted)
   return { List = sorted }
end
```

## Start another program

`rn.execute` starts a program and waits for it. The window stays usable in the meantime, and Esc cancels it:

```lua
action = function(node)
   local result = rn.execute { "magick", node.File, "-resize", "50%", "png:-" }
   return { Preview = result.output }
end
```

- The list contains the program and its arguments, as strings or numbers. A shell is not used, so file names with spaces don't need quotes.
- The result has the fields `output` and `error` with what the program wrote.
- If the program fails, its message is shown at the node. To handle that yourself, use `pcall(rn.execute, ...)`, the error is then the message of the program.
- Only nodes without outputs can start a program, and only once per run. Several nodes start their programs one after the other.
- If the run is cancelled, the action doesn't continue, but variables with `<close>` are closed.

`rn.get_command_text` turns the same list into a text with the needed quotes, for example to show the command in a display:

```lua
rn.get_command_text { "magick", "my photo.png", "-blur", "0x5", "out.png" }
-- magick 'my photo.png' -blur 0x5 out.png
```

If several nodes should become one command, let the links carry the list instead of a result. Each node adds its part, and only the end node starts it. [examples/imagemagick_lua](../examples/imagemagick_lua/main.lua) works like this.

## Show something without a run

A display can have a `preview` function. It is called after every change of the graph and gets the same table as an action. It returns the value of this display, or `nil` and a message, which is shown in gray:

```lua
{ display = "Result", preview = function(node)
   if not node.Number then return nil, "Number is not connected" end
   return string.format("%g", node.Number)
end },
```

To get the inputs, raynode also calls the actions of the nodes before it, so nodes with outputs have to be fast. A preview can't start programs, and only one display of a type can have one.

## Open the window

`rn.run` opens the window and returns when it is closed. All types have to be added before.

| Field | Meaning | Default |
|---|---|---|
| `title` | title of the window | `"raynode"` |
| `file` | graph file that is opened, Cmd+S saves to it. If it doesn't exist yet, the example is shown and the first Cmd+S creates the file. | none, Cmd+S then creates `untitled-1.graph` |
| `nodes` | example graph: `{ "id", "Type", x, y }` or `{ "id", "Type", x, y, { Param = value } }` | empty |
| `links` | links of the example: `{ "id", "Output", "id", "Input" }` | none |

The ids are only used by the links. The format of the graph files is described in [Graph file format](c_lib_user.md#graph-file-format), and the mouse and keyboard in [Controls](c_lib_user.md#controls).

## Mistakes

Mistakes in a type or in the example stop the script with the line where they are, before the window opens: an unknown field, a wrong color, a name that is used twice, a default that is not between `min` and `max` and so on.

Mistakes in an action are shown at the node when it runs.
