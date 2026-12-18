#include "raylib.h"
#include "raynode.h"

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
   RN_GraphData   *gd = rn_graph_new();
   RN_GraphView   *gv = rn_view_new();
   RN_UIContext   *ui = rn_ui_new();
   RN_Style       *st = rn_style_new(RN_THEME_DARK_DARK);
   RN_DrawContext  dc = {st, gv, ui};

   RN_Id load  = rn_graph_add_node(gd, "Load", "Load Image"); rn_node_set_pos(gd, load, (Vector2){100, 100});
   RN_Id lout  = rn_node_add_pin(gd, load, "Image", RN_PIN_OUTPUT, RN_PIN_IMAGE);

   (void)rn_node_add_param_text(gd, load, "File", "input.png");

   RN_Id blur  = rn_graph_add_node(gd, "Blur", "Blur"); rn_node_set_pos(gd, blur, (Vector2){400, 150});
   RN_Id bin   = rn_node_add_pin(gd, blur, "Image", RN_PIN_INPUT, RN_PIN_IMAGE);
   RN_Id p2    = rn_node_add_pin(gd, blur, "Image", RN_PIN_INPUT, RN_PIN_IMAGE);
   RN_Id p3    = rn_node_add_pin(gd, blur, "Image", RN_PIN_INPUT, RN_PIN_IMAGE);
   RN_Id p4    = rn_node_add_pin(gd, blur, "Image", RN_PIN_INPUT, RN_PIN_IMAGE);
   RN_Id bout  = rn_node_add_pin(gd, blur, "Image", RN_PIN_OUTPUT, RN_PIN_IMAGE);

   (void)rn_node_add_param_number(gd, blur, "Radius", 5.0f, 0.0f, 100.0f, 1.0f);
   (void)rn_node_add_param_bool(gd, blur, "Invert", false);
   (void)rn_node_add_pin(gd, blur, "Mask", RN_PIN_INPUT, RN_PIN_IMAGE);

   static const char *formats[] = {"PNG", "JPEG", "WebP", "TIFF"};
   static const char *blends[]  = {"Normal", "Multiply", "Screen", "Overlay", "Difference"};

   RN_Id save  = rn_graph_add_node(gd, "Save", "Save Image"); rn_node_set_pos(gd, save, (Vector2){600, 200});
   RN_Id sin   = rn_node_add_pin(gd, save, "image", RN_PIN_INPUT, RN_PIN_IMAGE);
   (void)rn_node_add_param_text(gd, save, "File", "output.png");
   (void)rn_node_add_param_select(gd, save, "Format", formats, 4, 0);

   RN_Id text  = rn_graph_add_node(gd, "Text", "Draw Text"); rn_node_set_pos(gd, text, (Vector2){600, 330});
   (void)rn_node_add_pin(gd, text, "Text", RN_PIN_INPUT, RN_PIN_TEXT);
   (void)rn_node_add_pin(gd, text, "Any", RN_PIN_INPUT, RN_PIN_ANY);

   RN_Id types = rn_graph_add_node(gd, "Types", "Pin Types"); rn_node_set_pos(gd, types, (Vector2){100, 300});
   (void)rn_node_add_pin(gd, types, "Any",    RN_PIN_INPUT, RN_PIN_ANY);
   (void)rn_node_add_pin(gd, types, "Image",  RN_PIN_INPUT, RN_PIN_IMAGE);
   (void)rn_node_add_pin(gd, types, "Audio",  RN_PIN_INPUT, RN_PIN_AUDIO);
   (void)rn_node_add_pin(gd, types, "Video",  RN_PIN_INPUT, RN_PIN_VIDEO);
   (void)rn_node_add_pin(gd, types, "Text",   RN_PIN_INPUT, RN_PIN_TEXT);
   (void)rn_node_add_pin(gd, types, "Number", RN_PIN_INPUT, RN_PIN_NUMBER);

   RN_Id mix   = rn_graph_add_node(gd, "Mix", "Mix"); rn_node_set_pos(gd, mix, (Vector2){400, 440});
   (void)rn_node_add_pin(gd, mix, "Background Video", RN_PIN_INPUT,  RN_PIN_VIDEO);
   (void)rn_node_add_pin(gd, mix, "Combined Result",  RN_PIN_OUTPUT, RN_PIN_VIDEO);
   (void)rn_node_add_param_number(gd, mix, "Opacity", 0.5f, 0.0f, 1.0f, 0.01f);
   (void)rn_node_add_param_number(gd, mix, "Pan", -30.0f, -100.0f, 100.0f, 1.0f);
   (void)rn_node_add_param_bool(gd, mix, "Mute", true);
   (void)rn_node_add_param_select(gd, mix, "Blend", blends, 5, 1);

   (void)rn_graph_add_link(gd, lout, bin);
   (void)rn_graph_add_link(gd, bout, sin);
   //--------------------------------------------------------------------------------------

   while(!WindowShouldClose())
   {
      rn_view_update(&dc, gd);
      rn_ui_update(&dc, gd);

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
   rn_view_free(gv);
   rn_ui_free(ui);
   rn_style_free(st);

   CloseWindow();

   return 0;
}
