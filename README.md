# raynode

A node editor for C programs, similar to the nodes in Blender, based on [raylib](https://www.raylib.com).

- Nodes with pins, number boxes, switches, dropdowns, text fields, and displays for texts and images
- You describe your own nodes in C, raynode takes care of the window content, the links and the running
- Graphs run on request, other programs run in the background and can be cancelled
- Graphs are saved as readable text files
- Two examples: node editors for ImageMagick and FFmpeg

## Quick start

On a Mac with [Homebrew](https://brew.sh):

```sh
brew install raylib              # needed
brew install imagemagick ffmpeg  # only for the ImageMagick and FFmpeg nodes
make
```

This creates a test program and two examples:

| Program | Nodes | Build only this one |
|---|---|---|
| `./out/test` | simple nodes to try raynode, needs no other program | `make tst` |
| `./out/imagemagick` | ImageMagick | `make imagemagick` |
| `./out/ffmpeg` | FFmpeg | `make ffmpeg` |

Each one starts with an example graph. Press Cmd+R to run it.

A graph file can be opened as argument or by dropping it on the window. It needs the program that knows its nodes:

```sh
./out/imagemagick examples/imagemagick/imagemagick.graph
./out/ffmpeg      examples/ffmpeg/ffmpeg.graph
```

Both graphs show how the order of the nodes changes the result.

raynode is developed on macOS. Linux should work, but it is not tested and the makefile has to be adapted. On Windows, nodes can't start other programs yet.

## Controls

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

### Parameters

| Action | Control |
|---|---|
| Change a number | drag left or right, with Shift in fine steps |
| Type a number or a text | click |
| Confirm, cancel | Enter, Esc |
| Next or previous field | Tab, Shift+Tab |
| Back to the default value | Alt+click, not for switches |
| Copy the text of a display | click on it |

### Program

These shortcuts are part of the helper `src/raynode_app.c`, not of the library itself. Ctrl works instead of Cmd, too.

| Action | Control |
|---|---|
| Run | Cmd+R or Shift+Enter |
| Cancel a run | Esc (part of the library) |
| Save | Cmd+S |

If end nodes are selected, only those are run. An end node is a node that does something but has no output, like "Save Image".

## Use it in your program

There are two ways, the code is the same for both.

**Install it as a library.** This copies `libraynode.a` to `lib` and the headers to `include`. Without `PREFIX` it uses `/usr/local`. `make uninstall` with the same `PREFIX` removes them again.

```sh
make install PREFIX=/path/to/folder
```

The makefiles in `examples/imagemagick` and `examples/ffmpeg` show how to build a program with an installed raynode. raylib always has to be linked, too.

**Or copy the files** you need from `src` into your project:

| Files | Content | Needed |
|---|---|---|
| `raynode.c`, `raynode.h`, `raynode_font.h` | the library, including its font | always |
| `raynode_app.c`, `raynode_app.h` | helper with the window, main loop, shortcuts, and opening and saving graphs | optional |
| `raynode_command.c`, `raynode_command.h` | helper for nodes that start other programs | optional |

`examples/imagemagick` and `examples/ffmpeg` show complete programs that use all of them.

## Write your own nodes

A node has two parts:

- The **type** describes how it looks: its name, pins and parameters. All types together are in a pool, which is also the content of the menu.
- The **action** is a C function that is called when the graph runs. It reads the inputs and parameters and sets the outputs.

This is a complete program with three nodes. It calculates 3 * 2 when you press Cmd+R.

```c
// my_nodes.c
#include "raylib.h"
#include "raynode.h"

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

static RN_Id add_node(RN_GraphData *gd, RN_Pool *pool, const char *type, float x, float y)
{
   RN_Id node = rn_graph_add_node_from_type(gd, pool, rn_pool_get_type_id(pool, type));
   rn_node_set_pos(gd, node, (Vector2){x, y});
   return node;
}

static void link_nodes(RN_GraphData *gd, RN_Id from, const char *output, RN_Id to, const char *input)
{
   rn_graph_add_link(gd, rn_node_get_pin_id(gd, from, output, RN_PIN_OUTPUT), rn_node_get_pin_id(gd, to, input, RN_PIN_INPUT));
}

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

   RN_Id three = add_node(gd, pool, "Number",  40,  60);
   RN_Id two   = add_node(gd, pool, "Number",  40, 180);
   RN_Id math  = add_node(gd, pool, "Math",   290,  60);
   RN_Id show  = add_node(gd, pool, "Show",   560,  60);
   rn_param_set_number(gd, rn_node_get_param_id(gd, two, "Value"), 2.0f);
   link_nodes(gd, three, "Number", math, "A");
   link_nodes(gd, two,   "Number", math, "B");
   link_nodes(gd, math,  "Number", show, "Number");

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

Build it on a Mac, in the folder of this README:

```sh
clang my_nodes.c src/raynode.c -o my_nodes \
   -Isrc -I/opt/homebrew/include /opt/homebrew/lib/libraylib.a \
   -framework CoreVideo -framework IOKit -framework Cocoa -framework OpenGL -framework QuartzCore
```

### Rules for actions

- Return `false` with `rn_run_error` if something is wrong. The run stops and the node shows the message.
- Never change the value of an input, because other nodes can use the same one. Create a new value for the output.
- Don't free inputs or outputs, raynode does it after the run.
- All outputs with the same pin type need the same kind of value. In the example every `RN_PIN_NUMBER` is a `float` from `malloc`.
- Raynode has pin types for images, audio, video, texts and numbers. It doesn't know what their values look like, that is up to you. More types can be added with `rn_pool_add_pin_type`.

### Start another program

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

Add `src/raynode_command.c` to the build command. `cmd_args_to_text` returns the same command as text with the needed quotes, for example to show it in a node.

If several nodes should become one command, let the links carry the command instead of a result. Each node adds its part, and only the end node starts it. `examples/imagemagick/imagemagick.c` works like this and is a good example.

### Show something without a run

`rn_type_set_preview` sets a function that fills a display again after every change of the graph. "Save Image" uses it to show its command. To get the inputs, raynode also calls the actions of the nodes before it, so nodes with outputs have to be fast.

### Save and load

`rn_graph_save` and `rn_graph_load` write and read graph files, `src/raynode_app.c` shows how to use them. The file contains the names of the types, pins and parameters, so old files can't find them anymore if you rename them. Change the label instead, which is not saved.

All functions are described in `src/raynode.h`.

## License

raynode has the MIT license, see `LICENSE`. The built-in font is DejaVu Sans, its license is in `src/raynode_font.h`.
