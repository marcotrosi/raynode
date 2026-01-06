#include "raylib.h"
#include "raynode.h"

int main(void)
{
   const int screenWidth  = 800;
   const int screenHeight = 600;
   InitWindow(screenWidth, screenHeight, "raynode demo");
   SetTargetFPS(30);

   // RayNode Setup
   //--------------------------------------------------------------------------------------
   RN_Graph *g = rn_graph_new();
   RN_Id blur  = rn_graph_add_node(g, "Blur", "Blur"); rn_node_set_pos(g, blur, 100, 100);
   RN_Id in    = rn_node_add_pin(g, blur, "image", RN_PIN_INPUT, RN_PIN_IMAGE);
   RN_Id out   = rn_node_add_pin(g, blur, "image", RN_PIN_OUTPUT, RN_PIN_IMAGE);
   RN_Id save  = rn_graph_add_node(g, "Save", "Save PNG"); rn_node_set_pos(g, save, 400, 200);
   RN_Id sin   = rn_node_add_pin(g, save, "image", RN_PIN_INPUT, RN_PIN_IMAGE);
   RN_Id link  = rn_graph_add_link(g, out, sin);
   //--------------------------------------------------------------------------------------

   while(!WindowShouldClose())
   {
      rn_graph_handle_mouse(g);
      rn_graph_handle_keyboard(g);

      BeginDrawing();
      ClearBackground(DARKGRAY);
      rn_graph_draw(g);
      EndDrawing();
   }

   rn_graph_free(g);
   CloseWindow();

   return 0;
}
