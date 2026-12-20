# Using raynode in your program

This guide is for programmers who want to build a node editor with raynode.

- [Install](#install)
- [Your first nodes](#your-first-nodes)
- [Node types](#node-types)
- [Rules for actions](#rules-for-actions)
- [Running](#running)
- [Start another program](#start-another-program)
- [Show something without a run](#show-something-without-a-run)
- [Save and load](#save-and-load)
- [Your own window](#your-own-window)
- [Controls](#controls)

All functions are described in [raynode.h](../src/raynode.h).

## Install

raynode needs [raylib](https://www.raylib.com). The paths to raylib are at the top of the makefile, change them there or on the command line:

```sh
make install PREFIX=/path/to/folder RAYLIB_INC=/path/to/include RAYLIB_LIB=/path/to/libraylib.a
```

This copies `libraynode.a` to `lib` and the headers to `include`. Without `PREFIX` it uses `/usr/local`. `make uninstall` with the same `PREFIX` removes them again.

You can also copy the files from `src` into your project instead:

| Files | Content | Needed |
|---|---|---|
| `raynode.c`, `raynode.h`, `raynode_font.h` | the library, including its font | always |
| `raynode_app.c`, `raynode_app.h` | helper with the window, main loop, shortcuts, and opening and saving graphs | optional |
| `raynode_command.c`, `raynode_command.h` | helper for nodes that start other programs | optional |

raynode is developed on macOS. Linux should work, but it is not tested and the makefiles have to be adapted. On Windows, nodes can't start other programs yet.

## Your first nodes

A node has two parts:

- The **type** describes how it looks: its name, pins and parameters. All types together are in a pool, which is also the content of the menu.
- The **action** is a C function that is called when the graph runs. It reads the inputs and parameters and sets the outputs.

This is a complete program with three nodes. It calculates 3 * 2 when you press Cmd+R.

```c
// my_nodes.c
#include "raylib.h"
#include "raynode.h"
#include "raynode_app.h"

#include <stdlib.h>

// the value that goes through a link is a pointer, here to a number
static bool set_number(RN_Run *run, const char *name, float number)
{
   float *value = malloc(sizeof(float));
   *value = number;
   return rn_run_set_output(run, name, value);
}

static bool number_action(RN_Run *run)
{
   return set_number(run, "Number", rn_run_get_number(run, "Value"));
}

static bool math_action(RN_Run *run)
{
   float *a = rn_run_get_input(run, "A");
   float *b = rn_run_get_input(run, "B");
   if (!a) return rn_run_error(run, "A is not connected");
   if (!b) return rn_run_error(run, "B is not connected");

   // index of the selected item
   switch (rn_run_get_select(run, "Operation"))
   {
      case 0:  return set_number(run, "Number", *a + *b);
      default: return set_number(run, "Number", *a * *b);
   }
}

static bool show_action(RN_Run *run)
{
   float *number = rn_run_get_input(run, "Number");
   if (!number) return rn_run_error(run, "Number is not connected");
   return rn_run_set_text(run, "Result", TextFormat("%g", *number));
}

static void add_types(RN_Pool *pool)
{
   static const char *operations[] = {"Add", "Multiply"};

   // raynode frees all values of this pin type with this function
   rn_pool_set_free_value(pool, RN_PIN_NUMBER, free);

   // name, label (NULL is the same as the name), category in the menu
   RN_Id number = rn_pool_add_type(pool, "Number", NULL, "Value");
   rn_type_add_pin         (pool, number, "Number", RN_PIN_OUTPUT, RN_PIN_NUMBER);
   rn_type_add_param_number(pool, number, "Value", 3.0f, -1000.0f, 1000.0f, 0.5f); // default, min, max, step
   rn_type_set_action      (pool, number, number_action, NULL);

   RN_Id math = rn_pool_add_type(pool, "Math", NULL, "Value");
   rn_type_add_pin         (pool, math, "A",      RN_PIN_INPUT,  RN_PIN_NUMBER);
   rn_type_add_pin         (pool, math, "B",      RN_PIN_INPUT,  RN_PIN_NUMBER);
   rn_type_add_pin         (pool, math, "Number", RN_PIN_OUTPUT, RN_PIN_NUMBER);
   rn_type_add_param_select(pool, math, "Operation", operations, 2, 1); // number of items, default
   rn_type_set_action      (pool, math, math_action, NULL);

   // no output, so this is an end node: a run starts here and calls everything it depends on
   RN_Id show = rn_pool_add_type(pool, "Show", "Show Number", "Show");
   rn_type_add_pin         (pool, show, "Number", RN_PIN_INPUT, RN_PIN_NUMBER);
   rn_type_add_display_text(pool, show, "Result", 140.0f, 1); // width, rows
   rn_type_set_action      (pool, show, show_action, NULL);
}

// the graph that is shown at the start
static void add_example(RN_GraphData *gd, RN_Pool *pool)
{
   RN_Id three = app_add_node(gd, pool, "Number",  40,  60);
   RN_Id two   = app_add_node(gd, pool, "Number",  40, 180);
   RN_Id math  = app_add_node(gd, pool, "Math",   290,  60);
   RN_Id show  = app_add_node(gd, pool, "Show",   560,  60);

   rn_param_set_number(gd, rn_node_get_param_id(gd, two, "Value"), 2.0f);

   app_link_nodes(gd, three, "Number", math, "A");
   app_link_nodes(gd, two,   "Number", math, "B");
   app_link_nodes(gd, math,  "Number", show, "Number");
}

int main(int argc, char **argv)
{
   App app = { "My nodes", add_types, add_example };
   return app_run(&app, argc, argv);
}
```

Build it on a Mac:

```sh
RAYNODE=/path/to/folder   # the PREFIX from above
RAYLIB=/path/to/raylib

clang my_nodes.c -o my_nodes \
   -I$RAYNODE/include -I$RAYLIB/include \
   $RAYNODE/lib/libraynode.a $RAYLIB/lib/libraylib.a \
   -framework CoreVideo -framework IOKit -framework Cocoa -framework OpenGL -framework QuartzCore
```

Larger examples with their own makefiles are in [examples/imagemagick](../examples/imagemagick) and [examples/ffmpeg](../examples/ffmpeg).

## Node types

`rn_pool_add_type` creates a type. Then you add its content, which is shown in the same order:

| Function | Adds | Read it in the action with |
|---|---|---|
| `rn_type_add_pin` | an input or an output | `rn_run_get_input`, `rn_run_set_output` |
| `rn_type_add_param_number` | a number with minimum, maximum and step | `rn_run_get_number` |
| `rn_type_add_param_bool` | a switch | `rn_run_get_bool` |
| `rn_type_add_param_select` | a dropdown | `rn_run_get_select`, the index of the item |
| `rn_type_add_param_text` | a text field | `rn_run_get_text` |
| `rn_type_add_display_text` | a box that shows a text | filled with `rn_run_set_text` |
| `rn_type_add_display_image` | a box that shows an image | filled with `rn_run_set_image` |

Pins, parameters and displays are found by their name, so a name can be used only once in a type. Only an input and an output can have the same name.

Only pins that fit together can be linked. There are pin types for images, audio, video, texts and numbers, and `RN_PIN_ANY`. More can be added with `rn_pool_add_pin_type`.

## Rules for actions

- Return `false` with `rn_run_error` if something is wrong. The run stops and the node shows the message.
- Never change the value of an input, because other nodes can use the same one. Create a new value for the output.
- Don't free inputs or outputs, raynode does it after the run.
- All outputs with the same pin type need the same kind of value. In the example every `RN_PIN_NUMBER` is a `float` from `malloc`.
- raynode doesn't know what the values look like, also not for images or audio. That is up to you.

## Running

A node with an action but without outputs is an **end node**, like "Show Number". `rn_graph_run` starts at the end nodes and calls the actions of all nodes they depend on, every node once. If end nodes are selected, only those are run.

Nothing runs by itself while the graph is edited. The helper `raynode_app.c` starts a run with Cmd+R or Shift+Enter.

## Start another program

An end node can start a program in the background. The window stays usable, and a second function is called when the program is finished. This node counts the words of a file with `wc`. The arguments are a list, so a file name can contain spaces.

```c
#include "raynode_command.h"

static bool count_done(RN_Run *run, const RN_CommandResult *result, void *userdata)
{
   (void)userdata;
   if (!result->is_ok) return rn_run_error(run, (result->error[0] != 0) ? result->error : "wc failed");
   return rn_run_set_text(run, "Result", (const char *)result->output);
}

static bool count_action(RN_Run *run)
{
   CMD_Args *args = cmd_args_new();
   cmd_args_add(args, "-w");
   cmd_args_add(args, rn_run_get_text(run, "File"));
   return cmd_args_start(run, "wc", args, count_done, NULL); // also frees the args
}
```

In `add_types`:

```c
   RN_Id count = rn_pool_add_type(pool, "Count", "Count Words", "Show");
   rn_type_add_param_text  (pool, count, "File", "README.md");
   rn_type_add_display_text(pool, count, "Result", 200.0f, 1);
   rn_type_set_action      (pool, count, count_action, NULL);
```

`cmd_args_to_text` returns the same command as text with the needed quotes, for example to show it in a node.

If several nodes should become one command, let the links carry the command instead of a result. Each node adds its part, and only the end node starts it. [imagemagick.c](../examples/imagemagick/imagemagick.c) works like this and is a good example.

## Show something without a run

`rn_type_set_preview` sets a function that fills a display again after every change of the graph. "Save Image" in the ImageMagick example uses it to show its command. To get the inputs, raynode also calls the actions of the nodes before it, so nodes with outputs have to be fast.

## Save and load

`raynode_app.c` does this for you. In your own window, use `rn_graph_save` and `rn_graph_load`, see [raynode_app.c](../src/raynode_app.c).

A graph file is a text file that can also be written by hand. Parameters that are missing keep their default value:

```
raynode 1
view 0 0 1

node 1 "Number" 40 60
   param "Value" 5

node 2 "Math" 290 60
   param "Operation" "Add"

node 3 "Show" 560 60

link 1 "Number" 2 "A"
link 1 "Number" 2 "B"
link 2 "Number" 3 "Number"
```

- `view` is the position and the zoom of the view.
- `node` has a number, the name of the type and the position. `closed` at the end collapses the node.
- `link` goes from the output of a node to the input of another one.

A file needs a program that knows its node types. It contains the names of the types, pins and parameters, so if you rename them later, old files don't fit anymore. The label of a type can be changed, it is not saved.

## Your own window

Without `raynode_app.c` you write the main loop on your own, for example to use raynode inside of a larger program. This replaces `main` from the first example:

```c
int main(void)
{
   SetConfigFlags(FLAG_WINDOW_HIGHDPI);
   InitWindow(800, 400, "My nodes");
   SetTargetFPS(30);
   SetExitKey(KEY_NULL); // raynode uses Esc

   RN_Pool        *pool = rn_pool_new();
   RN_GraphData   *gd   = rn_graph_new();
   RN_GraphView   *gv   = rn_view_new();
   RN_UIContext   *ui   = rn_ui_new();
   RN_Style       *st   = rn_style_new(RN_THEME_DARK_DARK);
   RN_DrawContext  dc   = {st, gv, ui, pool};

   add_types(pool);
   add_example(gd, pool);

   while (!WindowShouldClose())
   {
      rn_view_update(&dc, gd);
      rn_ui_update(&dc, gd);

      if ((IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_LEFT_CONTROL)) && IsKeyPressed(KEY_R))
      {
         rn_ui_confirm_edit(&dc, gd); // in case a value is being typed
         rn_graph_run(gd, pool, gv);  // errors are shown at the node
      }

      float dpi = GetWindowScaleDPI().x;

      BeginDrawing();
         ClearBackground(st->world_bg);
         BeginMode2D((Camera2D){.offset = {gv->pan.x * dpi, gv->pan.y * dpi}, .zoom = gv->zoom * dpi});
            rn_graph_draw(&dc, gd);
            rn_ui_draw   (&dc, gd);
         EndMode2D();
      EndDrawing();
   }

   rn_graph_free(gd); // before the pool
   rn_pool_free(pool);
   rn_view_free(gv);
   rn_ui_free(ui);
   rn_style_free(st);
   CloseWindow();
   return 0;
}
```

## Controls

These come with the library, so they are the same in every program.

### Nodes and links

| Action | Control |
|---|---|
| Add a node | right click on the background, type to search, Enter |
| Select a node | click |
| Select several nodes | Ctrl+click, or drag a box on the background |
| Move | drag a node, all selected nodes move together |
| Collapse or open | double click on a node |
| Delete the selected nodes | Delete or Backspace |
| Link | drag from an output (right side) to an input (left side) |
| Move a link | drag it away from the input to another one |
| Remove a link | drag it away from the input and drop it on the background |

### View

| Action | Control |
|---|---|
| Zoom | mouse wheel or scrolling |
| Move the view | drag with the middle button, or Shift+drag with the left button |

### Parameters and running

| Action | Control |
|---|---|
| Change a number | drag left or right, with Shift in fine steps |
| Type a number or a text | click |
| Confirm, cancel | Enter, Esc |
| Next or previous field | Tab, Shift+Tab |
| Back to the default value | Alt+click, not for switches |
| Copy the text of a display | click on it |
| Cancel a run | Esc |

### Shortcuts of `raynode_app.c`

Ctrl works instead of Cmd, too.

| Action | Control |
|---|---|
| Run | Cmd+R or Shift+Enter |
| Save | Cmd+S |
| Open a graph | drop the file on the window, or give it as argument |
