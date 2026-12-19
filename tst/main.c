#include "raylib.h"
#include "raynode.h"
#include "imagemagick.h"

#include <stdio.h>

// types that only show what is possible, they can't be run
static void add_test_types(RN_Pool *pool)
{
   static const char *blends[] = {"Normal", "Multiply", "Screen", "Overlay", "Difference"};

   RN_PinType mask = rn_pool_add_pin_type(pool, "mask", RN_PINK);

   RN_Id types = rn_pool_add_type(pool, "Types", "Pin Types", "Test");
   rn_type_add_pin         (pool, types, "Any",    RN_PIN_INPUT, RN_PIN_ANY);
   rn_type_add_pin         (pool, types, "Image",  RN_PIN_INPUT, RN_PIN_IMAGE);
   rn_type_add_pin         (pool, types, "Audio",  RN_PIN_INPUT, RN_PIN_AUDIO);
   rn_type_add_pin         (pool, types, "Video",  RN_PIN_INPUT, RN_PIN_VIDEO);
   rn_type_add_pin         (pool, types, "Text",   RN_PIN_INPUT, RN_PIN_TEXT);
   rn_type_add_pin         (pool, types, "Number", RN_PIN_INPUT, RN_PIN_NUMBER);
   rn_type_add_pin         (pool, types, "Mask",   RN_PIN_INPUT, mask);

   RN_Id mix = rn_pool_add_type(pool, "Mix", NULL, "Test");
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
   RN_Id logo      = add_node(gd, pool, "Load",       20,  60);
   RN_Id rose      = add_node(gd, pool, "Load",       20, 260);
   RN_Id blur      = add_node(gd, pool, "Blur",      230,  60);
   RN_Id resize    = add_node(gd, pool, "Resize",    230, 260);
   RN_Id composite = add_node(gd, pool, "Composite", 440,  60);
   RN_Id text      = add_node(gd, pool, "Text",      670,  60);
   RN_Id save      = add_node(gd, pool, "Save",      920,  60);
   RN_Id view      = add_node(gd, pool, "View",      920, 310);
   RN_Id info      = add_node(gd, pool, "Info",      920, 580);

   rn_param_set_text  (gd, rn_node_get_param_id(gd, rose,   "File"),     "rose:"); // another test image
   rn_param_set_number(gd, rn_node_get_param_id(gd, resize, "Percent"),  300.0f);
   rn_param_set_text  (gd, rn_node_get_param_id(gd, text,   "Text"),     "Hello raynode");
   rn_param_set_select(gd, rn_node_get_param_id(gd, text,   "Position"), 7);       // bottom

   link_nodes(gd, logo,      "Image", blur,      "Image");
   link_nodes(gd, rose,      "Image", resize,    "Image");
   link_nodes(gd, blur,      "Image", composite, "Background");
   link_nodes(gd, resize,    "Image", composite, "Foreground");
   link_nodes(gd, composite, "Image", text,      "Image");
   link_nodes(gd, text,      "Image", save,      "Image");
   link_nodes(gd, text,      "Image", view,      "Image");
   link_nodes(gd, text,      "Image", info,      "Image");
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

   im_pool_add_types(pool);
   add_test_types(pool);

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
