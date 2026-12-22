#include "raynode_app.h"
#include "raylib.h"
#include "raynode.h"

#include <stdio.h>

RN_Id app_add_node(RN_GraphData *gd, RN_Pool *pool, const char *type, float x, float y)
{
   RN_Id node = rn_graph_add_node_from_type(gd, pool, rn_pool_get_type_id(pool, type));
   rn_node_set_pos(gd, node, (Vector2){x, y});
   return node;
}

void app_link_nodes(RN_GraphData *gd, RN_Id from, const char *output, RN_Id to, const char *input)
{
   (void)rn_graph_add_link(gd, rn_node_get_pin_id(gd, from, output, RN_PIN_DIR_OUTPUT), rn_node_get_pin_id(gd, to, input, RN_PIN_DIR_INPUT));
}

static void app_set_graph_file(const App *app, char *file, const char *name)
{
   snprintf(file, 1024, "%s", name);
   SetWindowTitle(TextFormat("%s - %s", app->title, GetFileName(file)));
}

// replaces the graph, it stays as it is if the file can't be loaded
static bool app_open_graph(const App *app, RN_GraphData **gd, RN_DrawContext *dc, const char *name, char *file, char *message)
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

   app_set_graph_file(app, file, name);
   snprintf(message, RN_ERROR_MAX, "%.180s", text[0] ? text : TextFormat("Opened %s", GetFileName(name)));
   return true;
}

int app_run(const App *app, int argc, char **argv)
{
   const int screen_width  = 1200;
   const int screen_height = 800;
   /* SetConfigFlags(FLAG_MSAA_4X_HINT); */
   SetConfigFlags(FLAG_WINDOW_HIGHDPI);
   InitWindow(screen_width, screen_height, app->title);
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

   app->add_types(pool);

   char file[1024]            = "";  // where Cmd+S saves
   char message[RN_ERROR_MAX] = "";  // shown at the bottom for a few seconds
   double message_time        = 0.0;

   if ((argc > 1) && FileExists(argv[1]))
   {
      (void)app_open_graph(app, &gd, &dc, argv[1], file, message);
   }
   else
   {
      app->add_example(gd, pool);
      if (argc > 1) app_set_graph_file(app, file, argv[1]); // is created by the first Cmd+S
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
            (void)app_open_graph(app, &gd, &dc, dropped.paths[0], file, message);
         }
         UnloadDroppedFiles(dropped);
         message_time = 0.0;
      }

      rn_view_update(&dc, gd);

      bool is_menu_open = (ui->state == RN_UI_MENU); // Enter adds a node there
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
            if (!FileExists(name)) app_set_graph_file(app, file, name);
         }
         bool ok = rn_graph_save(gd, gv, file);
         snprintf(message, sizeof(message), ok ? "Saved %.200s" : "Can't save %.200s", file);
         message_time = 0.0;
      }

      // Cmd+R or Shift+Enter runs the selected end nodes or all of them, after the update so that a text field is confirmed first
      if (((command && IsKeyPressed(KEY_R)) || (shift && enter && !is_menu_open)) && !rn_graph_is_running(gd))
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
         DrawTextEx(st->font, message, (Vector2){10.0f, screen_height - 24.0f}, st->font_size, st->font_spacing, st->pin_label);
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
