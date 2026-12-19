// Test program for the ImageMagick nodes, needs the program "magick"

#include "app.h"
#include "raynode.h"
#include "imagemagick.h"

static void add_example(RN_GraphData *gd, RN_Pool *pool)
{
   RN_Id logo      = app_add_node(gd, pool, "Load",       20,  60);
   RN_Id rose      = app_add_node(gd, pool, "Load",       20, 260);
   RN_Id blur      = app_add_node(gd, pool, "Blur",      230,  60);
   RN_Id resize    = app_add_node(gd, pool, "Resize",    230, 260);
   RN_Id composite = app_add_node(gd, pool, "Composite", 440,  60);
   RN_Id text      = app_add_node(gd, pool, "Text",      670,  60);
   RN_Id save      = app_add_node(gd, pool, "Save",      920,  60);
   RN_Id view      = app_add_node(gd, pool, "View",      920, 310);
   RN_Id info      = app_add_node(gd, pool, "Info",      920, 580);

   rn_param_set_text  (gd, rn_node_get_param_id(gd, rose,   "File"),     "rose:"); // another test image
   rn_param_set_number(gd, rn_node_get_param_id(gd, resize, "Percent"),  300.0f);
   rn_param_set_text  (gd, rn_node_get_param_id(gd, text,   "Text"),     "Hello raynode");
   rn_param_set_select(gd, rn_node_get_param_id(gd, text,   "Position"), 7);       // bottom

   app_link_nodes(gd, logo,      "Image", blur,      "Image");
   app_link_nodes(gd, rose,      "Image", resize,    "Image");
   app_link_nodes(gd, blur,      "Image", composite, "Background");
   app_link_nodes(gd, resize,    "Image", composite, "Foreground");
   app_link_nodes(gd, composite, "Image", text,      "Image");
   app_link_nodes(gd, text,      "Image", save,      "Image");
   app_link_nodes(gd, text,      "Image", view,      "Image");
   app_link_nodes(gd, text,      "Image", info,      "Image");
}

int main(int argc, char **argv)
{
   App app = { "RAYNODE IMAGEMAGICK", im_pool_add_types, add_example };
   return app_run(&app, argc, argv);
}
