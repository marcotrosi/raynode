#include "raylib.h"
#include "raynode.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <spawn.h>
#include <sys/wait.h>

extern char **environ;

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

// reads a temporary file, always ends with a 0 so that it can be used as text
static unsigned char * read_all(FILE *file, int *size)
{
   fseek(file, 0, SEEK_END);
   *size = (int)ftell(file);
   rewind(file);

   unsigned char *content = malloc(*size + 1);
   *size = (int)fread(content, 1, *size, file);
   content[*size] = 0;
   return content;
}

// executes the command and returns what it has written to stdout, NULL if it failed
static unsigned char * command_execute(RN_Run *run, const Command *command, int *size)
{
   FILE *out = tmpfile(); // both are deleted automatically
   FILE *err = tmpfile();
   if (!out || !err)
   {
      if (out) fclose(out);
      if (err) fclose(err);
      rn_run_error(run, "Can't create a temporary file");
      return NULL;
   }

   char **argv = calloc(command->count + 2, sizeof(char *));
   argv[0] = "magick";
   memcpy(argv + 1, command->args, sizeof(char *) * command->count);

   // no shell is involved, so file names can't be misunderstood as commands
   posix_spawn_file_actions_t actions;
   posix_spawn_file_actions_init(&actions);
   posix_spawn_file_actions_adddup2(&actions, fileno(out), 1);
   posix_spawn_file_actions_adddup2(&actions, fileno(err), 2);

   pid_t pid     = 0;
   int   status  = 0;
   bool  started = (posix_spawnp(&pid, "magick", &actions, NULL, argv, environ) == 0) && (waitpid(pid, &status, 0) == pid);
   posix_spawn_file_actions_destroy(&actions);
   free(argv);

   unsigned char *result = NULL;
   if (!started)
   {
      rn_run_error(run, "Can't start magick, is ImageMagick installed?");
   }
   else if (!WIFEXITED(status) || (WEXITSTATUS(status) != 0))
   {
      // first line without the position in the source code of ImageMagick
      int   length = 0;
      char *text   = (char *)read_all(err, &length);
      char *end    = strstr(text, " @ ");
      if (end) *end = 0;
      text[strcspn(text, "\n")] = 0;
      rn_run_error(run, text[0] ? text : "ImageMagick failed");
      free(text);
   }
   else
   {
      result = read_all(out, size);
   }

   fclose(out);
   fclose(err);
   return result;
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

static bool view_action(RN_Run *run)
{
   Command *image = rn_run_get_input(run, "Image");
   if (!image) return rn_run_error(run, "Image is not connected");

   // only the first frame, not bigger than needed and written to stdout instead of a file
   Command *command = command_copy(image);
   command_add(command, "-delete");
   command_add(command, "1--1");
   command_add(command, "-resize");
   command_add(command, "800x800>");
   command_add(command, "-depth");
   command_add(command, "8");
   command_add(command, "PNG:-");

   int            size   = 0;
   unsigned char *result = command_execute(run, command, &size);
   command_free(command);
   if (!result) return false;

   Image preview = LoadImageFromMemory(".png", result, size);
   free(result);
   if (!preview.data) return rn_run_error(run, "Can't read the result of ImageMagick");
   return rn_run_set_image(run, "Preview", preview);
}

static bool info_action(RN_Run *run)
{
   Command *image = rn_run_get_input(run, "Image");
   if (!image) return rn_run_error(run, "Image is not connected");

   Command *command = command_copy(image);
   command_add(command, "-format");
   command_add(command, "Size: %w x %h\\nFormat: %m\\nColors: %[colorspace], %z bit\\nUnique colors: %k\\n");
   command_add(command, "info:-");

   int            size   = 0;
   unsigned char *result = command_execute(run, command, &size);
   command_free(command);
   if (!result) return false;

   bool ok = rn_run_set_text(run, "Info", (const char *)result);
   free(result);
   return ok;
}
// >>>

static void add_types(RN_Pool *pool)
{
   static const char *blends[]  = {"Normal", "Multiply", "Screen", "Overlay", "Difference"};

   rn_pool_set_free_value(pool, command_free);

   RN_PinType mask = rn_pool_add_pin_type(pool, "mask", RN_PINK);

   RN_Id load = rn_pool_add_type(pool, "Load", "Load Image", "Input/Output");
   rn_type_add_pin         (pool, load, "Image", RN_PIN_OUTPUT, RN_PIN_IMAGE);
   rn_type_add_param_text  (pool, load, "File", "logo:"); // test image that is part of ImageMagick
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

   RN_Id view = rn_pool_add_type(pool, "View", "View Image", "Input/Output");
   rn_type_add_pin          (pool, view, "Image", RN_PIN_INPUT, RN_PIN_IMAGE);
   rn_type_add_display_image(pool, view, "Preview", 240.0f, 8);
   rn_type_set_action       (pool, view, view_action, NULL);

   RN_Id info = rn_pool_add_type(pool, "Info", "Image Info", "Input/Output");
   rn_type_add_pin          (pool, info, "Image", RN_PIN_INPUT, RN_PIN_IMAGE);
   rn_type_add_display_text (pool, info, "Info", 200.0f, 4);
   rn_type_set_action       (pool, info, info_action, NULL);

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
   const int screenWidth  = 1200;
   const int screenHeight = 800;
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

   RN_Id load  = add_node(gd, pool, "Load", 60, 80);
   RN_Id blur1 = add_node(gd, pool, "Blur", 340, 80);
   RN_Id blur2 = add_node(gd, pool, "Blur", 340, 260);
   RN_Id save  = add_node(gd, pool, "Save", 620, 80);
   RN_Id view  = add_node(gd, pool, "View", 620, 220);
   RN_Id info  = add_node(gd, pool, "Info", 900, 80);
   (void)add_node(gd, pool, "Text",  720, 560);
   (void)add_node(gd, pool, "Types", 60, 560);
   (void)add_node(gd, pool, "Mix",   340, 560);

   rn_param_set_number(gd, rn_node_get_param_id(gd, blur2, "Radius"), 20.0f); // the other one keeps its default

   link_nodes(gd, load,  "Image", blur1, "Image");
   link_nodes(gd, load,  "Image", blur2, "Image");
   link_nodes(gd, blur1, "Image", save,  "Image");
   link_nodes(gd, blur2, "Image", view,  "Image");
   link_nodes(gd, blur1, "Image", info,  "Image");
   //--------------------------------------------------------------------------------------

   while(!WindowShouldClose())
   {
      rn_view_update(&dc, gd);

      bool menu_open = (ui->state == RN_UI_MENU); // Enter adds a node there
      rn_ui_update(&dc, gd);

      // Shift+Enter runs the selected end nodes or all of them, after the update so that a text field is confirmed first
      bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
      bool enter = IsKeyPressed(KEY_ENTER)   || IsKeyPressed(KEY_KP_ENTER);
      if (shift && enter && !menu_open && !rn_graph_run(gd, pool, gv))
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
