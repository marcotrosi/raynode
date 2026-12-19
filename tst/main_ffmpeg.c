// Test program for the FFmpeg nodes, needs the program "ffmpeg"
// examples/ffmpeg-order.graph shows how the order of the filters changes the result

#include "app.h"
#include "raynode.h"
#include "ffmpeg.h"

static void add_example(RN_GraphData *gd, RN_Pool *pool)
{
   // a small and faster copy of the video in the corner
   RN_Id load       = app_add_node(gd, pool, "LoadVideo",  20,  60);
   RN_Id small_load = app_add_node(gd, pool, "LoadVideo",  20, 260);
   RN_Id trim       = app_add_node(gd, pool, "Trim",      220,  60);
   RN_Id speed      = app_add_node(gd, pool, "Speed",     220, 260);
   RN_Id scale      = app_add_node(gd, pool, "Scale",     380, 260);
   RN_Id overlay    = app_add_node(gd, pool, "Overlay",   550,  60);
   RN_Id view       = app_add_node(gd, pool, "ViewFrame", 850,  60);
   RN_Id save       = app_add_node(gd, pool, "SaveVideo", 795, 330);

   rn_param_set_number(gd, rn_node_get_param_id(gd, trim,    "Start"),    2.0f);
   rn_param_set_number(gd, rn_node_get_param_id(gd, trim,    "Duration"), 5.0f);
   rn_param_set_number(gd, rn_node_get_param_id(gd, scale,   "Width"),    400.0f);
   rn_param_set_number(gd, rn_node_get_param_id(gd, scale,   "Height"),   400.0f);
   rn_param_set_number(gd, rn_node_get_param_id(gd, overlay, "X"),        20.0f);
   rn_param_set_number(gd, rn_node_get_param_id(gd, overlay, "Y"),        20.0f);
   rn_param_set_number(gd, rn_node_get_param_id(gd, view,    "Time"),     1.0f);

   app_link_nodes(gd, load,       "Video", trim,    "Video");
   app_link_nodes(gd, trim,       "Video", overlay, "Background");
   app_link_nodes(gd, small_load, "Video", speed,   "Video");
   app_link_nodes(gd, speed,      "Video", scale,   "Video");
   app_link_nodes(gd, scale,      "Video", overlay, "Foreground");
   app_link_nodes(gd, overlay,    "Video", view,    "Video");
   app_link_nodes(gd, overlay,    "Video", save,    "Video");
}

int main(int argc, char **argv)
{
   App app = { "RAYNODE FFMPEG", ff_pool_add_types, add_example };
   return app_run(&app, argc, argv);
}
