# raynode for developers

This document is for people who work on raynode itself. To use raynode in a program, see [Using raynode in C](c_lib_user.md) and [Using raynode in Lua](lua_lib_user.md).

- [Files](#files)
- [Naming](#naming)
- [Code style](#code-style)
- [Data structures](#data-structures)
- [Ids, memory and ownership](#ids-memory-and-ownership)
- [One frame](#one-frame)
- [A run](#a-run)
- [Previews](#previews)
- [Saving and loading](#saving-and-loading)
- [The Lua module](#the-lua-module)
- [Errors](#errors)
- [Functions](#functions)
- [Design decisions](#design-decisions)
- [Adding something](#adding-something)
- [Building and testing](#building-and-testing)
- [Known limits](#known-limits)

## Files

| File | Content | May use |
|---|---|---|
| `src/raynode.h`, `src/raynode.c` | the library: graph, types, GUI, runs, files | raylib |
| `src/raynode_font.h` | the embedded font (reduced DejaVu Sans) as data | nothing |
| `src/raynode_app.h`, `.c` | optional helper: window, main loop, Cmd+S, Cmd+R, dropping files | raynode |
| `src/raynode_command.h`, `.c` | optional helper: argument lists for programs, quoting them as text | raynode |
| `src/raynode_lua.c` | the Lua module `raynode.so` | raynode, the two helpers, Lua |
| `examples/imagemagick`, `examples/ffmpeg` | example programs in C | only the public headers |
| `examples/imagemagick_lua` | example program in Lua | only the module |
| `tst/main.c`, `tst/main.lua` | small programs with generic nodes, to try things by hand | public headers, the module |

The direction of the "May use" column is a rule: `raynode.c` knows nothing about the helpers, Lua, ImageMagick or FFmpeg. The examples may later move to their own repositories, so they only use what is installed.

`make lib` puts `raynode.c`, `raynode_app.c` and `raynode_command.c` into `out/libraynode.a`.

## Naming

**Functions:** `<prefix>_<scope>_<verb>_<thing>`

| Part | Meaning | Examples |
|---|---|---|
| prefix | the module | `rn_` (raynode.c), `rn_lua_`, `cmd_`, `app_`, `ff_`, `im_` |
| scope | the struct or area it belongs to | `graph`, `pool`, `type`, `node`, `pin`, `param`, `link`, `run`, `job`, `view`, `ui`, `style`, `text`, `file`, `color` |
| verb | what it does | `add`, `remove`, `get`, `set`, `new`, `free`, `draw`, `calc`, `update`, `is`, `has`, `can` |
| thing | what it does it with | `node`, `at_pos`, `next_char` |

- The thing is left out when it would repeat the scope: `rn_graph_draw`, not `rn_graph_draw_graph`.
- In modules with their own prefix, the prefix is the scope if there is no other: `rn_lua_add_type`, `app_run`.
- `new` allocates and returns, `free` frees it, `init` fills a struct that already exists.
- `calc` computes something without changing the graph, `update` is called every frame and may change state.
- Functions in programs (`main.c` in `tst` and the examples) don't need a prefix.
- Lua functions have no scope: `rn.add_type`, `rn.get_command_text`.

**Callbacks** that raynode calls are named after the node and their role: `im_blur_action`, `im_view_done`, `ff_save_preview`, `rn_lua_action`.

**Types and macros**

| Kind | Style | Examples |
|---|---|---|
| types | `PREFIX_Name` | `RN_Pool`, `RN_NodeType`, `CMD_Args`, `FF_Video` |
| enum values | `PREFIX_TYPE_VALUE` | `RN_COLOR_RED` in `RN_Color`, `RN_PIN_DIR_INPUT` in `RN_PinDirection` |
| macros | `PREFIX_NAME` | `RN_NO_ID`, `RN_ERROR_MAX` |
| include guards | file name | `RAYNODE_APP_H` |

The exception is `App` in `raynode_app.h`, which stays short on purpose.

Type names may be more explicit than their function scope: `RN_GraphData` has `rn_graph_`, `RN_GraphView` has `rn_view_`, `RN_UIContext` has `rn_ui_`, `RN_NodeType` has `rn_type_`.

**Variables and fields:** `snake_case`.

- Booleans start with `is_`, `has_`, `can_` or `was_` if they are fields or parameters: `is_closed`, `has_output`, `was_node_selected`. Short-lived locals for keys and mouse buttons may stay short: `shift`, `alt`, `pressed`. `value_bool` is a value, not a state, so it has no such start.
- `*_count` for the number of elements, `*_capacity` for the allocated number, `*_id` for ids, `*_idx` for positions in an array.
- In `raynode_lua.c`, `index` is a position on the Lua stack, the word Lua itself uses.

## Code style

- 3 spaces, no tabs. Braces on their own line (Allman).
- Each function is wrapped in fold markers for vim: `{ // <<<` after the signature line and `} // >>>` at the end. Groups of functions and long functions have their own markers. Every file ends with `// vim: fdm=marker fmr=<<<,>>>`.
- Declarations, assignments and comments in a block are aligned in columns:

  ```c
  RN_Id  *order     = calloc(data->node_count + 1, sizeof(RN_Id));
  bool   *is_needed = calloc(data->node_count + 1, sizeof(bool));
  int     count     = rn_graph_get_run_order(data, order);
  ```

- All static functions have a prototype at the top of the file. A file has the sections defines, private structs, private prototypes, private functions and public functions.
- Comments are short, in plain English, and explain why, not what. Public functions are explained by a comment in the header, there is no Doxygen.
- No warnings with `-Wall -Wextra`. The build must not depend on anything but raylib (and Lua for the module).

## Data structures

```
RN_Pool        node types and pin types, can be used for many graphs
 └ RN_NodeType   name, label, category, color, items, action, preview
    └ RN_TypeItem  one pin or param, the template for the nodes

RN_GraphData   one graph: what is saved
 ├ RN_Node       position, size, type name, label
 ├ RN_Pin        name, direction, type, node_id
 ├ RN_Param      value, default, limits, displayed text or image, node_id
 ├ RN_Link       from_pin, to_pin
 └ RN_Job        programs of the current run

RN_GraphView   how the graph is looked at: pan, zoom, selection, layouts
RN_UIContext   what the mouse and keyboard are doing: state, hovered and clicked things, menu, text field
RN_Style       sizes, colors and the font
RN_DrawContext style + view + ui + pool, passed to all GUI functions
RN_Run         one run or preview pass, passed to actions (private, in raynode.c)
```

What each one may hold:

| Struct | Holds | Never holds |
|---|---|---|
| `RN_Pool` | everything a type describes, copies of all names | anything about a graph |
| `RN_GraphData` | the state of the graph, everything that is saved, results in displays, the error of the last run, running programs | pixel positions on the screen, selection, hover |
| `RN_GraphView` | pan, zoom, selection, positions and rectangles calculated every frame | values of the graph |
| `RN_UIContext` | the state of the interaction, which can be thrown away at any time (`rn_ui_reset`) | values of the graph |
| `RN_Style` | how it looks, never changed by raynode after `rn_style_new` | state |
| `RN_Run` | outputs of the nodes during one run, which node is called | anything after the run |

The graph can be used without a window: everything in `RN_GraphData` works without view, ui and style, apart from drawing.

Nodes, pins, params and links are four flat arrays in `RN_GraphData`. A pin or param knows its node by `node_id`. The order of the nodes array is the drawing order, `rn_graph_raise_node` moves a node to the end. Pins and params of a node are found by walking the arrays; `rn_node_get_next_item` gives them in the order they were added, because pins and params share the id counter.

`RN_UIContext` is a state machine with the states of `RN_UIState`. `rn_ui_update` calls one `rn_ui_update_<state>` function per frame, and that function decides the next state. `RN_UI_IDLE` looks at what is under the mouse and starts the others.

## Ids, memory and ownership

**Ids.** Everything in a graph has an `RN_Id` from one counter (`rn_graph_get_new_id`), so an id is unique across nodes, pins, params and links. `RN_NO_ID` is 0. Ids are never reused within a graph, but after loading a file they are new.

**Never keep a pointer into the graph.** The arrays are reallocated when something is added and compacted when something is removed, so a pointer from `rn_graph_get_node` and similar functions is only valid until the next change. Keep ids, and get the pointer again. The same is true for the layout arrays in the view, which are rebuilt every frame.

**Who owns what**

| Thing | Owner |
|---|---|
| names, labels and categories of types | the pool, it copies them |
| names of nodes, pins and params made from a type | point into the pool, so the pool must live longer than the graph |
| items of a select param | the caller, not copied |
| text of text params and text displays | the param, it copies them |
| images given to `rn_run_set_image` or `rn_param_set_image` | raynode, which turns them into a texture and frees them |
| outputs of actions | raynode after the run; it frees every value once with the `free_value` of its pin type (`RN_RunValue` prevents freeing a value twice when a node passes on its input) |
| `userdata` of nodes | the caller, never freed by raynode |
| `userdata` of commands | the `done` function, which is always called exactly once |
| `CMD_Args` given to `cmd_args_start` | `cmd_args_start`, it frees them |

`TextFormat` from raylib returns one of a few static buffers. A text from it has to be copied before the next few calls, for example in error messages.

## One frame

The loop in `app_run`, which is also how other programs use raynode:

1. `rn_view_update`: calculates the layout of every node, pin and param in world coordinates.
2. `rn_ui_update`: reads mouse and keyboard, runs the state machine, changes the graph, then checks running programs (`rn_graph_update_run`) and updates the previews (`rn_graph_update_previews`).
3. The program handles its own keys: Cmd+S, Cmd+R and Shift+Enter in `raynode_app.c`.
4. Drawing inside `BeginMode2D`, with pan and zoom of the view: `rn_graph_draw` (links, nodes, pins, params, messages), then `rn_ui_draw` (box selection, a link being dragged, dropdowns, the menu, the text field).

Positions in the graph are world coordinates. `rn_view_get_world_pos` converts from the screen. The menu is drawn in screen coordinates, so that its size doesn't depend on the zoom.

## A run

`rn_graph_run`, after Cmd+R:

1. `rn_graph_get_run_order` sorts the nodes so that every node comes after the nodes it depends on. Loops can't happen, because `rn_graph_add_link` refuses them (`rn_graph_has_path`).
2. The end nodes are marked: nodes with an action and without outputs. If end nodes are selected, only those. `rn_run_mark_sources` then marks everything they depend on.
3. `rn_run_call_action` calls the action of each marked node in order. The outputs are stored in the `RN_Run`, by pin index, and inputs are read from there through the links. After the action it checks that every linked output got a value.
4. The first error stops the run and cancels everything started so far.
5. The `RN_Run` is freed, and with it all outputs. Only displays and programs remain.

**Programs.** Only an end node can start one, with `rn_run_start_command`. It becomes an `RN_Job` in `data->jobs`. The jobs run one after the other: `rn_graph_update_run` is called every frame, starts the first job with `posix_spawnp` (no shell, output to temporary files) and polls it without waiting. When it is finished, `done` is called with a new `RN_Run` that has no inputs and outputs, only the node, so it can set displays and errors. If `done` returns false, all other jobs are cancelled. Esc or removing the node cancels jobs, and `done` is called with `is_cancelled`.

A node is shown as running while it has a job, so the window stays usable.

## Previews

`rn_graph_update_previews` runs after every change of the graph (it compares `change_count`), not every frame. It works like a run with `is_preview` set:

- It marks the nodes with a preview and everything they depend on.
- It calls the actions of the nodes with outputs, but never the actions of end nodes, because they do the real work.
- It then calls the preview function, which sets one display.
- Errors don't stop anything and are not errors of the graph; they are passed on to the nodes that depend on the one that failed and shown in gray in the display, with the name of the node if it is another one.
- `rn_run_start_command` refuses to start programs here.

Because previews call actions on every change, actions of nodes with outputs have to be fast. That is why the examples pass argument lists between nodes instead of results.

## Saving and loading

`rn_graph_save` writes a text file, one line per node, param value and link, plus pan and zoom. The format is described in [Graph file format](c_lib_user.md#graph-file-format). It starts with a version (`RN_FILE_VERSION`, now 1).

`rn_graph_load` reads it with the help of a pool: nodes are created from their types with `rn_graph_add_node_from_type`, then the saved values are set. Things that don't fit anymore (an unknown parameter, a link to a pin that no longer exists) are skipped and reported in the message, an unknown type or a broken line makes it fail. It returns a new graph, so the old one is unchanged if loading fails. Ids in the file are only used to find the links, the loaded graph gets new ones.

Nodes made without a type (`rn_graph_add_node`) are saved, but can't be loaded again.

## The Lua module

`raynode_lua.c` builds `raynode.so`. Lua programs describe types as tables, and the module turns them into normal raynode types. Nothing in `raynode.c` knows about Lua.

- **Two pools.** `rn.add_type` copies the description, creates the type immediately in a pool that is only there for checking (`rn_lua.check_pool`), and so reports mistakes with the line in the script. The descriptions are kept in the Lua registry. `rn.run` creates them again in the pool of the window through `app_run`.
- **Protected calls.** An error in Lua jumps with `longjmp`. It must never jump out of raylib or `app_run`, so the functions called from there (`rn_lua_add_types`, `rn_lua_add_example`) do their work in `rn_lua_do_add_types` and `rn_lua_do_add_example` under `lua_pcall`.
- **Types.** Each type gets an `RN_LuaType` as userdata, with the references to its Lua functions and the kind of every row. `rn_lua_action` and `rn_lua_preview` are the C action and preview of every Lua type; they build the node table (`rn_lua_push_node`) and call the Lua function.
- **Values in links** are Lua values, kept in the registry (`rn_lua_keep`) and passed as a small `RN_LuaValue` box. Its `free_value` drops the reference after the run.
- **rn.execute.** Each action runs in its own coroutine. `rn.execute` yields, `rn_lua_start_program` starts the program as a job, and `rn_lua_execute_done` resumes the coroutine with the result. On cancel the coroutine is closed, so `<close>` variables run. The coroutine is kept in the registry while it waits and freed exactly once.

## Errors

| Pattern | Meaning |
|---|---|
| `bool` return | `false` means it failed |
| pointer return | `NULL` means it failed or doesn't exist |
| `RN_Id` return | `RN_NO_ID` means it failed or doesn't exist |
| `rn_run_set_error` | stores the error of the run and always returns `false`, so that `return rn_run_set_error(run, "...")` works in actions |
| `message` parameter | a buffer of `RN_ERROR_MAX` bytes for a text that explains the result, can be `NULL` |

The first error of a run is kept, because it is usually the reason for the others. Errors are shown at the node; `rn_graph_get_error` returns it for programs without a window. raynode never prints and never exits, except for raylib's own log, which uses `TraceLog`.

## Functions

Most functions follow a few patterns, so they are not described one by one. The header explains every public function in a comment.

| Group | Pattern |
|---|---|
| `rn_<scope>_new` / `_free` | allocate and free; most `free` functions accept `NULL`, `rn_graph_free` doesn't |
| `rn_graph_get_<thing>` | find by id, returns a pointer that is valid until the next change |
| `rn_<scope>_get_at_pos` | what is under a position in world coordinates |
| `rn_<scope>_calc_<thing>` | layout and geometry, no change of the graph |
| `rn_<scope>_draw` | drawing only, nothing changes |
| `rn_ui_update_<state>` | one state of the state machine |
| `rn_type_add_<item>` / `rn_node_add_<item>` | the same items, once in the template and once in a node |
| `rn_run_get_<x>` / `rn_run_set_<x>` | for actions, by name |
| `rn_file_<verb>_<thing>` | saving and loading |
| `rn_text_<verb>` | UTF-8 text, positions in bytes |

Every change of something that is saved increases `data->change_count`, which starts the previews. Moving nodes doesn't.

## Design decisions

These are on purpose. Please talk about them before changing one.

- **raynode is a library.** It doesn't know which programs it starts or which language the nodes are written in. The helpers and the examples are optional.
- **The graph only runs when asked**, with Cmd+R or Shift+Enter. Previews are the only exception, and they never start programs.
- **One run at a time**, Esc cancels it.
- **Only end nodes start programs**, one after the other. Nodes in between pass descriptions (like argument lists), so one program does all the work and the result is the same as typing the command.
- **No shell.** Arguments are passed as a list, so file names don't need quotes and can't run anything.
- **No loops in the graph.** Links that would make one are refused.
- **Inputs are never changed.** An output can go to many inputs, so a node that wants to change a value makes a copy.
- **The graph file is plain text without comments**, line based, easy to read and to change by hand.
- **Lua and C nodes are not mixed** in one program: a program is either written in C or in Lua.
- **Colors are names** (`RN_COLOR_RED`), the theme decides how they look.
- **No F keys** for commands.

## Adding something

**A public function**
1. Prototype with a short comment in `raynode.h`.
2. If Lua users need it: a binding in `raynode_lua.c`.
3. The guides: `c_lib_user.md`, and `lua_lib_user.md` if it has a binding.

**A param type**
1. A value in `RN_ParamType` and fields in `RN_Param` if needed.
2. `rn_type_add_param_<x>`, `rn_node_add_param_<x>`, `rn_param_get_<x>` and `rn_param_set_<x>`, `rn_run_get_<x>`.
3. The `switch` in `rn_graph_add_node_from_type`.
4. Layout, drawing and interaction: `rn_param_calc_layout`, `rn_param_draw`, and the click handling in `rn_ui_update_idle` and `rn_ui_update_param`.
5. Reset to default in `rn_param_reset`.
6. Saving and loading: `rn_graph_save` and `rn_file_load_param`, and the format description in `c_lib_user.md`.
7. Lua: the row kind in `RN_LuaKind`, its keys, and the value in `rn_lua_push_node`.

**A key or mouse action**
1. The state machine in `rn_ui_update_idle` or a new state in `RN_UIState`.
2. The list of controls in `c_lib_user.md`.

**A color or style value**
1. A field in `RN_Style`, set for every theme in `rn_style_new`.

## Building and testing

```sh
make            # library, Lua module, test programs and examples, all in out/
make lib        # out/libraynode.a
make lua        # out/raynode.so
make tst        # out/test
make examples   # out/imagemagick, out/ffmpeg
make test       # the automated C tests, see below
make test_lua   # the automated Lua tests, opens windows
make cln        # removes out/
```

The paths of raylib and Lua are at the top of the makefile. `PREFIX` decides where `make install` and `make install_lua` copy the files.

Before a change is finished:

- `make test` and `make test_lua` pass.
- No new warnings with `-Wall -Wextra`.
- Build with `-fsanitize=address,undefined` and use the programs: open, edit, run, cancel with Esc, save and load a graph.
- Try `out/test`, both examples and `tst/main.lua`, and compare the result with the commands they show.

### Automated tests

They are in `tst/auto/`, next to the demos `tst/main.c` and `tst/main.lua`, which are tried by hand.

Each C test is a program that includes the `.c` files it tests, so it can use their static functions too. `test.h` has `CHECK(x)`, which prints only failed checks, and `test_finish`, which prints a summary and returns the number of failures as exit code. `make test` builds every test with `-fsanitize=address,undefined` into `out/tests/` and runs them one after the other.

| File | What it tests |
|------|---------------|
| `test_links.c` | moving links to another pin, loops, the order of a run |
| `test_types.c` | pools, types, nodes from types |
| `test_run.c` | runs: order, inputs and outputs, parameters, errors of actions, selected end nodes |
| `test_commands.c` | programs started by end nodes: order, results, errors, cancelling |
| `test_previews.c` | previews: when they are updated, what they get, errors |
| `test_files.c` | saving, loading, mistakes in files, 20000 damaged files |
| `test_input.c` | mouse and keyboard, with `input_mock.h` instead of raylib's input functions |
| `test_imagemagick.c` | every node of the ImageMagick example, by the pixels of the result |
| `test_ffmpeg.c` | every node of the FFmpeg example, with `ffprobe` and frames of the result |

The two example tests make files in a new folder under `$TMPDIR` and are skipped if `magick` or `ffmpeg` is not installed. The FFmpeg test also uses the ImageMagick example.

The Lua tests are in `tst/auto/lua/`. `make test_lua` builds an own `out/tests/raynode.so` with two hooks:

- `app_hook.h` goes into `raynode_app.c`: Cmd+R in frame 4, the window closes after frame 60 and the error of the last run is printed.
- `escape_hook.h` goes into `raynode.c`: Escape after 1 s if `RAYNODE_TEST_ESCAPE` is set.

`mistakes.lua` checks the messages for mistakes in types and example graphs, without a window. `run.lua` calls `actions.lua` and `execute.lua` once for each case, a few windows at the same time, and compares the printed error and log lines with what it expects. A new case is a line in its list.

Not automated: how things look. Pictures of the window differ between machines, so the drawing is checked by hand.

## Known limits

- Programs are started with `posix_spawnp`, which is tested on macOS and should also work on Linux. Windows needs `CreateProcess` in its own file, because `windows.h` and `raylib.h` don't work together.
- No undo, and no warning about unsaved changes.
- `~` is not understood in file names.
- Dropdowns with many items don't scroll.
- raynode is developed on macOS with a Retina display; other systems may need changes in the makefile.
