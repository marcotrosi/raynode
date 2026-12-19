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

// as it is typed in a shell, with quotes where they are needed, has to be freed
static char * command_to_text(const Command *command)
{
   static const char *safe = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./:,+%@";

   int size = 1;
   for (int i = 0; i < command->count; i++)
   {
      size += (strlen(command->args[i]) * 4) + 3; // worst case: only quotes
   }

   char *text = malloc(size);
   char *end  = text;
   for (int i = 0; i < command->count; i++)
   {
      const char *arg       = command->args[i];
      bool        is_quoted = (arg[0] == 0) || (arg[strspn(arg, safe)] != 0);

      if (i > 0) *end++ = ' ';
      if (is_quoted) *end++ = '\'';
      for (const char *c = arg; *c != 0; c++)
      {
         if (*c == '\'')
         {
            memcpy(end, "'\\''", 4);
            end += 4;
         }
         else *end++ = *c;
      }
      if (is_quoted) *end++ = '\'';
   }
   *end = 0;
   return text;
}

// starts the command in the background, done gets the result
static bool command_start(RN_Run *run, Command *command, RN_CommandDone done, void *userdata)
{
   bool ok = rn_run_start_command(run, (const char **)command->args, command->count, done, userdata);
   command_free(command);
   return ok;
}

static bool command_error(RN_Run *run, const RN_CommandResult *result)
{
   // first line without the position in the source code of ImageMagick
   char text[256];
   snprintf(text, sizeof(text), "%s", result->error);
   char *end = strstr(text, " @ ");
   if (end) *end = 0;
   text[strcspn(text, "\n")] = 0;
   return rn_run_error(run, text[0] ? text : "ImageMagick failed");
}
// >>>

// Actions <<<
static const char *formats[] = {"PNG", "JPEG", "WebP", "TIFF"};

static bool load_action(RN_Run *run)
{
   const char *file = rn_run_get_text(run, "File");
   if (file[0] == 0) return rn_run_error(run, "File is empty");

   Command *result = command_copy(NULL);
   command_add(result, "magick");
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

static bool save_done(RN_Run *run, const RN_CommandResult *result, void *userdata)
{
   char       *file = userdata;
   const char *part = TextFormat("%s.part", file);
   bool        ok   = result->is_ok;

   if (!ok)
   {
      remove(part);
      command_error(run, result);
   }
   else if (rename(part, file) != 0)
   {
      ok = rn_run_error(run, "Can't write the file");
   }
   free(file);
   return ok;
}

static Command * save_command(RN_Run *run, const char *suffix)
{
   Command    *image = rn_run_get_input(run, "Image");
   const char *file  = rn_run_get_text(run, "File");
   if (!image || (file[0] == 0))
   {
      rn_run_error(run, image ? "File is empty" : "Image is not connected");
      return NULL;
   }

   Command *command = command_copy(image);
   command_add(command, TextFormat("%s:%s%s", formats[rn_run_get_select(run, "Format")], file, suffix));
   return command;
}

static bool save_action(RN_Run *run)
{
   // the file gets its real name when it is complete, so a cancelled run doesn't leave a broken file
   Command *command = save_command(run, ".part");
   return command && command_start(run, command, save_done, strdup(rn_run_get_text(run, "File")));
}

// shows the command while the graph is edited
static bool save_preview(RN_Run *run)
{
   Command *command = save_command(run, "");
   if (!command) return false;

   char *text = command_to_text(command);
   bool  ok   = rn_run_set_text(run, "Command", text);
   free(text);
   command_free(command);
   return ok;
}

static bool view_done(RN_Run *run, const RN_CommandResult *result, void *userdata)
{
   (void)userdata;
   if (!result->is_ok) return command_error(run, result);

   Image preview = LoadImageFromMemory(".png", result->output, result->size);
   if (!preview.data) return rn_run_error(run, "Can't read the result of ImageMagick");
   return rn_run_set_image(run, "Preview", preview);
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
   return command_start(run, command, view_done, NULL);
}

static bool info_done(RN_Run *run, const RN_CommandResult *result, void *userdata)
{
   (void)userdata;
   if (!result->is_ok) return command_error(run, result);
   return rn_run_set_text(run, "Info", (const char *)result->output);
}

static bool info_action(RN_Run *run)
{
   Command *image = rn_run_get_input(run, "Image");
   if (!image) return rn_run_error(run, "Image is not connected");

   Command *command = command_copy(image);
   command_add(command, "-format");
   command_add(command, "Size: %w x %h\\nFormat: %m\\nColors: %[colorspace], %z bit\\nUnique colors: %k\\n");
   command_add(command, "info:-");
   return command_start(run, command, info_done, NULL);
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
   rn_type_add_param_text  (pool, save, "File", "out/output.png");
   rn_type_add_param_select(pool, save, "Format", formats, 4, 0);
   rn_type_add_display_text(pool, save, "Command", 240.0f, 3);
   rn_type_set_action      (pool, save, save_action, NULL);
   rn_type_set_preview     (pool, save, "Command", save_preview);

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

static void add_example(RN_GraphData *gd, RN_Pool *pool)
{
   RN_Id load  = add_node(gd, pool, "Load", 60, 80);
   RN_Id blur1 = add_node(gd, pool, "Blur", 340, 80);
   RN_Id blur2 = add_node(gd, pool, "Blur", 340, 260);
   RN_Id save  = add_node(gd, pool, "Save", 620, 80);
   RN_Id view  = add_node(gd, pool, "View", 620, 290);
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
}

static void set_file(char *file, const char *name)
{
   snprintf(file, 1024, "%s", name);
   SetWindowTitle(TextFormat("RAYNODE DEMO - %s", GetFileName(file)));
}

// replaces the graph, it stays as it is if the file can't be loaded
static bool open_graph(RN_GraphData **gd, RN_DrawContext *dc, const char *name, char *file, char *message)
{
   char          text[RN_ERROR_MAX];
   RN_GraphData *loaded = rn_graph_load(dc->pool, dc->view, name, text);
   if (!loaded)
   {
      snprintf(message, RN_ERROR_MAX, "%.60s: %.180s", GetFileName(name), text);
      return false;
   }

   rn_ui_reset(dc->ui);
   rn_graph_free(*gd);
   *gd = loaded;

   set_file(file, name);
   snprintf(message, RN_ERROR_MAX, "%.180s", text[0] ? text : TextFormat("Opened %s", GetFileName(name)));
   return true;
}

int main(int argc, char **argv)
{
   const int screenWidth  = 1200;
   const int screenHeight = 800;
   /* SetConfigFlags(FLAG_MSAA_4X_HINT); */
   SetConfigFlags(FLAG_WINDOW_HIGHDPI);
   InitWindow(screenWidth, screenHeight, "RAYNODE DEMO");
   SetTargetFPS(30);
   SetExitKey(KEY_NULL); // Escape closes dropdowns and text fields or cancels a run, not the window

   // RayNode Setup
   //--------------------------------------------------------------------------------------
   RN_Pool        *pool = rn_pool_new();
   RN_GraphData   *gd   = rn_graph_new();
   RN_GraphView   *gv   = rn_view_new();
   RN_UIContext   *ui   = rn_ui_new();
   RN_Style       *st   = rn_style_new(RN_THEME_DARK_DARK);
   RN_DrawContext  dc   = {st, gv, ui, pool};

   add_types(pool);

   char file[1024]            = "";  // where Cmd+S saves
   char message[RN_ERROR_MAX] = "";  // shown at the bottom for a few seconds
   double message_time        = 0.0;

   if ((argc > 1) && FileExists(argv[1]))
   {
      (void)open_graph(&gd, &dc, argv[1], file, message);
   }
   else
   {
      add_example(gd, pool);
      if (argc > 1) set_file(file, argv[1]); // is created by the first Cmd+S
   }
   //--------------------------------------------------------------------------------------

   while(!WindowShouldClose())
   {
      // a graph can be opened by dropping its file on the window
      if (IsFileDropped())
      {
         FilePathList dropped = LoadDroppedFiles();
         if (rn_graph_is_running(gd))
         {
            snprintf(message, sizeof(message), "Still running, press Esc to cancel first");
         }
         else if (dropped.count > 0)
         {
            (void)open_graph(&gd, &dc, dropped.paths[0], file, message);
         }
         UnloadDroppedFiles(dropped);
         message_time = 0.0;
      }

      rn_view_update(&dc, gd);

      bool menu_open = (ui->state == RN_UI_MENU); // Enter adds a node there
      rn_ui_update(&dc, gd);

      bool command = IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER) || IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
      bool shift   = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
      bool enter   = IsKeyPressed(KEY_ENTER)   || IsKeyPressed(KEY_KP_ENTER);

      // Cmd+S saves
      if (command && IsKeyPressed(KEY_S))
      {
         rn_ui_confirm_edit(&dc, gd);

         // never replace a file that the user didn't choose
         for (int i = 1; file[0] == 0; i++)
         {
            const char *name = TextFormat("untitled-%d.graph", i);
            if (!FileExists(name)) set_file(file, name);
         }
         bool ok = rn_graph_save(gd, gv, file);
         snprintf(message, sizeof(message), ok ? "Saved %.200s" : "Can't save %.200s", file);
         message_time = 0.0;
      }

      // Cmd+R or Shift+Enter runs the selected end nodes or all of them, after the update so that a text field is confirmed first
      if (((command && IsKeyPressed(KEY_R)) || (shift && enter && !menu_open)) && !rn_graph_is_running(gd))
      {
         rn_ui_confirm_edit(&dc, gd);
         if (!rn_graph_run(gd, pool, gv))
         {
            printf("Error in %s\n", rn_graph_get_error(gd, NULL));
            fflush(stdout);
         }
      }

      if ((message[0] != 0) && (message_time == 0.0))
      {
         message_time = GetTime();
         printf("%s\n", message);
         fflush(stdout);
      }
      if ((message[0] != 0) && (GetTime() - message_time > 5.0))
      {
         message[0] = 0;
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
         DrawTextEx(st->font, message, (Vector2){10.0f, screenHeight - 24.0f}, st->font_size, st->font_spacing, st->pin_label);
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
