#include "raylib.h"
#include "raynode.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// An ImageMagick command is passed from node to node <<<
// a list of arguments and not one string, so file names can contain spaces
typedef struct
{
   char **args;
   int    count;
} Command;

static void command_add(Command *command, const char *arg)
{
   command->args = realloc(command->args, sizeof(char *) * (command->count + 1));
   command->args[command->count++] = strdup(arg);
}

static Command * command_copy(const Command *command)
{
   Command *copy = calloc(1, sizeof(Command));
   for (int i = 0; command && (i < command->count); i++)
   {
      command_add(copy, command->args[i]);
   }
   return copy;
}

static void command_free(void *value)
{
   Command *command = value;
   for (int i = 0; i < command->count; i++)
   {
      free(command->args[i]);
   }
   free(command->args);
   free(command);
}

static void command_print(const Command *command)
{
   printf("magick");
   for (int i = 0; i < command->count; i++)
   {
      // quotes, so that it can be copied into a shell
      printf(" '");
      for (const char *c = command->args[i]; *c != 0; c++)
      {
         if (*c == '\'') printf("'\\''");
         else            putchar(*c);
      }
      printf("'");
   }
   printf("\n");
   fflush(stdout);
}
// >>>

// Actions <<<
static const char *formats[] = {"PNG", "JPEG", "WebP", "TIFF"};

static bool load_action(RN_Run *run)
{
   const char *file = rn_run_get_text(run, "File");
   if (file[0] == 0) return rn_run_error(run, "File is empty");

   Command *result = command_copy(NULL);
   command_add(result, file);
   return rn_run_set_output(run, "Image", result);
}

static bool blur_action(RN_Run *run)
{
   Command *image = rn_run_get_input(run, "Image");
   if (!image) return rn_run_error(run, "Image is not connected");

   Command *result = command_copy(image);
   command_add(result, "-blur");
   command_add(result, TextFormat("0x%g", rn_run_get_number(run, "Radius")));
   if (rn_run_get_bool(run, "Invert"))
   {
      command_add(result, "-negate");
   }
   return rn_run_set_output(run, "Image", result);
}

static bool save_action(RN_Run *run)
{
   Command    *image = rn_run_get_input(run, "Image");
   const char *file  = rn_run_get_text(run, "File");
   if (!image)       return rn_run_error(run, "Image is not connected");
   if (file[0] == 0) return rn_run_error(run, "File is empty");

   // end of the line, print the command but don't execute it
   Command *result = command_copy(image);
   command_add(result, TextFormat("%s:%s", formats[rn_run_get_select(run, "Format")], file));
   command_print(result);
   command_free(result);
   return true;
}
// >>>

static void add_types(RN_Pool *pool)
{
   static const char *blends[]  = {"Normal", "Multiply", "Screen", "Overlay", "Difference"};

   rn_pool_set_free_value(pool, command_free);

   RN_PinType mask = rn_pool_add_pin_type(pool, "mask", RN_PINK);

   RN_Id load = rn_pool_add_type(pool, "Load", "Load Image", "Input/Output");
   rn_type_add_pin         (pool, load, "Image", RN_PIN_OUTPUT, RN_PIN_IMAGE);
   rn_type_add_param_text  (pool, load, "File", "input.png");
   rn_type_set_action      (pool, load, load_action, NULL);

   RN_Id blur = rn_pool_add_type(pool, "Blur", NULL, "Filter");
   rn_type_add_pin         (pool, blur, "Image", RN_PIN_INPUT,  RN_PIN_IMAGE);
   rn_type_add_pin         (pool, blur, "Image", RN_PIN_OUTPUT, RN_PIN_IMAGE);
   rn_type_add_param_number(pool, blur, "Radius", 5.0f, 0.0f, 100.0f, 1.0f);
   rn_type_add_param_bool  (pool, blur, "Invert", false);
   rn_type_add_pin         (pool, blur, "Mask",  RN_PIN_INPUT,  mask);
   rn_type_set_action      (pool, blur, blur_action, NULL);

   RN_Id save = rn_pool_add_type(pool, "Save", "Save Image", "Input/Output");
   rn_type_add_pin         (pool, save, "Image", RN_PIN_INPUT,  RN_PIN_IMAGE);
   rn_type_add_param_text  (pool, save, "File", "output.png");
   rn_type_add_param_select(pool, save, "Format", formats, 4, 0);
   rn_type_set_action      (pool, save, save_action, NULL);

   RN_Id text = rn_pool_add_type(pool, "Text", "Draw Text", "Draw");
   rn_type_add_pin         (pool, text, "Text",  RN_PIN_INPUT,  RN_PIN_TEXT);
   rn_type_add_pin         (pool, text, "Any",   RN_PIN_INPUT,  RN_PIN_ANY);

   RN_Id types = rn_pool_add_type(pool, "Types", "Pin Types", "Test");
   rn_type_add_pin         (pool, types, "Any",    RN_PIN_INPUT, RN_PIN_ANY);
   rn_type_add_pin         (pool, types, "Image",  RN_PIN_INPUT, RN_PIN_IMAGE);
   rn_type_add_pin         (pool, types, "Audio",  RN_PIN_INPUT, RN_PIN_AUDIO);
   rn_type_add_pin         (pool, types, "Video",  RN_PIN_INPUT, RN_PIN_VIDEO);
   rn_type_add_pin         (pool, types, "Text",   RN_PIN_INPUT, RN_PIN_TEXT);
   rn_type_add_pin         (pool, types, "Number", RN_PIN_INPUT, RN_PIN_NUMBER);
   rn_type_add_pin         (pool, types, "Mask",   RN_PIN_INPUT, mask);

   RN_Id mix = rn_pool_add_type(pool, "Mix", NULL, "Combine");
   rn_type_add_pin         (pool, mix, "Background Video", RN_PIN_INPUT,  RN_PIN_VIDEO);
   rn_type_add_pin         (pool, mix, "Combined Result",  RN_PIN_OUTPUT, RN_PIN_VIDEO);
   rn_type_add_param_number(pool, mix, "Opacity", 0.5f, 0.0f, 1.0f, 0.01f);
   rn_type_add_param_number(pool, mix, "Pan", -30.0f, -100.0f, 100.0f, 1.0f);
   rn_type_add_param_bool  (pool, mix, "Mute", true);
   rn_type_add_param_select(pool, mix, "Blend", blends, 5, 1);
}

static RN_Id add_node(RN_GraphData *gd, RN_Pool *pool, const char *type, float x, float y)
{
   RN_Id node = rn_graph_add_node_from_type(gd, pool, rn_pool_get_type_id(pool, type));
   rn_node_set_pos(gd, node, (Vector2){x, y});
   return node;
}

static void link_nodes(RN_GraphData *gd, RN_Id from, const char *output, RN_Id to, const char *input)
{
   (void)rn_graph_add_link(gd, rn_node_get_pin_id(gd, from, output, RN_PIN_OUTPUT), rn_node_get_pin_id(gd, to, input, RN_PIN_INPUT));
}

int main(void)
{
   const int screenWidth  = 800;
   const int screenHeight = 600;
   /* SetConfigFlags(FLAG_MSAA_4X_HINT); */
   SetConfigFlags(FLAG_WINDOW_HIGHDPI);
   InitWindow(screenWidth, screenHeight, "RAYNODE DEMO");
   SetTargetFPS(30);
   SetExitKey(KEY_NULL); // Escape closes dropdowns and text fields, not the window

   // RayNode Setup
   //--------------------------------------------------------------------------------------
   RN_Pool        *pool = rn_pool_new();
   RN_GraphData   *gd   = rn_graph_new();
   RN_GraphView   *gv   = rn_view_new();
   RN_UIContext   *ui   = rn_ui_new();
   RN_Style       *st   = rn_style_new(RN_THEME_DARK_DARK);
   RN_DrawContext  dc   = {st, gv, ui, pool};

   add_types(pool);

   RN_Id load  = add_node(gd, pool, "Load", 100, 100);
   RN_Id blur1 = add_node(gd, pool, "Blur", 400, 150);
   RN_Id blur2 = add_node(gd, pool, "Blur", 400, 295);
   RN_Id save  = add_node(gd, pool, "Save", 600, 200);
   (void)add_node(gd, pool, "Text",  600, 330);
   (void)add_node(gd, pool, "Types", 100, 300);
   (void)add_node(gd, pool, "Mix",   400, 440);

   rn_param_set_number(gd, rn_node_get_param_id(gd, blur2, "Radius"), 20.0f); // the other one keeps its default

   link_nodes(gd, load,  "Image", blur1, "Image");
   link_nodes(gd, load,  "Image", blur2, "Image");
   link_nodes(gd, blur1, "Image", save,  "Image");
   //--------------------------------------------------------------------------------------

   while(!WindowShouldClose())
   {
      rn_view_update(&dc, gd);

      bool menu_open = (ui->state == RN_UI_MENU); // Enter adds a node there
      rn_ui_update(&dc, gd);

      // Shift+Enter runs the graph, after the update so that a text field is confirmed first
      bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
      bool enter = IsKeyPressed(KEY_ENTER)   || IsKeyPressed(KEY_KP_ENTER);
      if (shift && enter && !menu_open && !rn_graph_run(gd, pool))
      {
         printf("Error in %s\n", rn_graph_get_error(gd, NULL));
         fflush(stdout);
      }

      // BeginMode2D works in real pixels, pan and zoom are in logical screen units
      float dpi = GetWindowScaleDPI().x;

      BeginDrawing();
         ClearBackground(dc.style->world_bg);
         BeginMode2D((Camera2D){.offset={gv->pan.x * dpi, gv->pan.y * dpi}, .zoom=gv->zoom * dpi});
            rn_graph_draw(&dc, gd);
            /* rn_view_draw (&dc, gd); */
            rn_ui_draw   (&dc, gd);
         EndMode2D();
      EndDrawing();
   }

   rn_graph_free(gd);
   rn_pool_free(pool);
   rn_view_free(gv);
   rn_ui_free(ui);
   rn_style_free(st);

   CloseWindow();

   return 0;
}
