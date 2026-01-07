#include "raylib.h"
#include "raynode.h"

int main(void)
{
   const int screenWidth  = 800;
   const int screenHeight = 600;
   InitWindow(screenWidth, screenHeight, "RAYNODE DEMO");
   SetTargetFPS(30);

   // RayNode Setup
   //--------------------------------------------------------------------------------------
   RN_GraphData *gd = rn_graph_new();
   RN_GraphView *gv = rn_view_new();
   RN_UIContext *ui = rn_ui_new();

   RN_Id blur  = rn_graph_add_node(gd, "Blur", "Blur"); rn_node_set_pos(gd, blur, (Vector2){100, 100});
   RN_Id in    = rn_node_add_pin(gd, blur, "image", RN_PIN_INPUT, RN_PIN_IMAGE);
   RN_Id out   = rn_node_add_pin(gd, blur, "image", RN_PIN_OUTPUT, RN_PIN_IMAGE);
   RN_Id save  = rn_graph_add_node(gd, "Save", "Save PNG"); rn_node_set_pos(gd, save, (Vector2){400, 200});
   RN_Id sin   = rn_node_add_pin(gd, save, "image", RN_PIN_INPUT, RN_PIN_IMAGE);
   /* RN_Id link  = rn_graph_add_link(gd, out, sin); */
   //--------------------------------------------------------------------------------------

   while(!WindowShouldClose())
   {
      rn_ui_update(ui, gv, gd);

      BeginDrawing();
         ClearBackground(DARKGRAY);
         BeginMode2D((Camera2D){.offset=gv->pan, .zoom=gv->zoom});
            rn_graph_draw(gd);
            rn_ui_draw(ui, gv, gd);
         EndMode2D();
      EndDrawing();
   }

   rn_graph_free(gd);
   rn_view_free(gv);
   rn_ui_free(ui);

   CloseWindow();

   return 0;
}
