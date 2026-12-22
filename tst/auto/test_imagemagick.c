// the ImageMagick example: every node, checked by the pixels of the result, needs the program "magick"

#include "raynode.c"
#include "raynode_command.c"
#include "imagemagick.c"
#include "test.h"

static RN_Pool      *pool;
static RN_GraphData *graph;
static RN_Id         save;
static Image         result;
static char         *folder;
static char          out_file[1100];

// prototypes <<<
static const char * get_command(void);
static RN_Id        add_node(const char *type);
static RN_Id        get_param(RN_Id node_id, const char *name);
static void         set_number(RN_Id node_id, const char *name, float value);
static void         set_text(RN_Id node_id, const char *name, const char *value);
static void         set_select(RN_Id node_id, const char *name, const char *item);
static void         link_image(RN_Id from, RN_Id to, const char *input);
static void         wait_for_run(void);
static bool         run(void);
static Color        get_pixel(int x, int y);
static bool         is_color(int x, int y, int r, int g, int b);
static bool         is_size(int width, int height);
static bool         has_ink(int x0, int y0, int x1, int y1);
static RN_Id        add_filter(RN_Id load, const char *type);
static void         test_filters(RN_Id load);
static void         test_composite(RN_Id load, const char *gray_file);
static void         test_text(void);
static void         test_load_view_info(const char *image_file);
// >>>

// helpers <<<
static const char * get_command(void) // <<<
{
   // the command that Save shows, or why there is none
   rn_graph_update_previews(graph, pool);
   RN_Param *param = rn_graph_get_param(graph, rn_node_get_param_id(graph, save, "Command"));
   return param->value_text[0] ? param->value_text : param->display_message;
} // >>>

static RN_Id add_node(const char *type) // <<<
{
   return rn_graph_add_node_from_type(graph, pool, rn_pool_get_type_id(pool, type));
} // >>>

static RN_Id get_param(RN_Id node_id, const char *name) // <<<
{
   RN_Id param_id = rn_node_get_param_id(graph, node_id, name);
   CHECK(param_id != RN_NO_ID);
   return param_id;
} // >>>

static void set_number(RN_Id node_id, const char *name, float value) // <<<
{
   rn_param_set_number(graph, get_param(node_id, name), value);
} // >>>

static void set_text(RN_Id node_id, const char *name, const char *value) // <<<
{
   rn_param_set_text(graph, get_param(node_id, name), value);
} // >>>

static void set_select(RN_Id node_id, const char *name, const char *item) // <<<
{
   RN_Param *param = rn_graph_get_param(graph, get_param(node_id, name));
   for (int i = 0; i < param->item_count; i++)
   {
      if (strcmp(param->items[i], item) == 0)
      {
         rn_param_set_select(graph, param->id, i);
         return;
      }
   }
   CHECK(!"item exists");
} // >>>

static void link_image(RN_Id from, RN_Id to, const char *input) // <<<
{
   // replaces the link that is there
   RN_Id in   = rn_node_get_pin_id(graph, to, input, RN_PIN_DIR_INPUT);
   RN_Id link = rn_pin_get_link(graph, in);
   if (link) rn_graph_remove_link(graph, link);
   CHECK(rn_graph_add_link(graph, rn_node_get_pin_id(graph, from, "Image", RN_PIN_DIR_OUTPUT), in) != RN_NO_ID);
} // >>>

static void wait_for_run(void) // <<<
{
   while (rn_graph_is_running(graph))
   {
      rn_graph_update_run(graph);
      usleep(1000);
   }
} // >>>

static bool run(void) // <<<
{
   // runs the graph and loads what Save wrote
   if (result.data) UnloadImage(result);
   result = (Image){0};
   remove(out_file);

   if (!rn_graph_run(graph, pool, NULL)) return false;
   wait_for_run();
   if (rn_graph_get_error(graph, NULL)[0]) return false;

   result = LoadImage(out_file);
   return result.data != NULL;
} // >>>

static Color get_pixel(int x, int y) // <<<
{
   return GetImageColor(result, x, y);
} // >>>

static bool is_color(int x, int y, int r, int g, int b) // <<<
{
   Color color = get_pixel(x, y);
   return (abs(color.r - r) < 4) && (abs(color.g - g) < 4) && (abs(color.b - b) < 4);
} // >>>

static bool is_size(int width, int height) // <<<
{
   return (result.width == width) && (result.height == height);
} // >>>

static bool has_ink(int x0, int y0, int x1, int y1) // <<<
{
   // a dark pixel in the rectangle
   for (int y = y0; y < y1; y++)
   {
      for (int x = x0; x < x1; x++)
      {
         if (get_pixel(x, y).r < 100) return true;
      }
   }
   return false;
} // >>>

static RN_Id add_filter(RN_Id load, const char *type) // <<<
{
   // Load -> filter -> Save
   RN_Id node_id = add_node(type);
   link_image(load, node_id, "Image");
   link_image(node_id, save, "Image");
   return node_id;
} // >>>
// >>>

static void test_filters(RN_Id load) // <<<
{
   // the test image is 40x20, left red, right blue, a green square at the top left
   RN_Id node_id = add_filter(load, "Resize");
   CHECK(run() && is_size(20, 10));
   set_number(node_id, "Width", 100);
   set_number(node_id, "Height", 100);
   set_select(node_id, "Mode", "Fit");
   CHECK(run() && is_size(100, 50));
   set_select(node_id, "Mode", "Fill");
   CHECK(run() && is_size(100, 100) && is_color(5, 90, 255, 0, 0) && is_color(95, 50, 0, 0, 255));
   set_select(node_id, "Mode", "Stretch");
   CHECK(run() && is_size(100, 100) && is_color(2, 5, 0, 255, 0));

   node_id = add_filter(load, "Crop");
   set_number(node_id, "Width", 10);
   set_number(node_id, "Height", 6);
   CHECK(run() && is_size(10, 6) && is_color(1, 1, 255, 0, 0) && is_color(8, 1, 0, 0, 255));
   set_select(node_id, "Position", "Top Left");
   CHECK(run() && is_color(0, 0, 0, 255, 0));
   set_number(node_id, "X", 4);
   CHECK(run() && is_color(0, 0, 255, 0, 0));
   set_select(node_id, "Position", "Right");
   CHECK(run() && is_color(0, 0, 0, 0, 255));
   set_number(node_id, "X", -5);
   CHECK(run() && is_size(5, 6));

   node_id = add_filter(load, "Rotate");
   CHECK(run() && is_size(20, 40) && is_color(18, 1, 0, 255, 0));
   set_number(node_id, "Angle", 0);
   CHECK(run() && is_size(40, 20) && !strstr(get_command(), "rotate"));
   set_number(node_id, "Angle", 45);
   CHECK(run() && (result.width > 40) && (get_pixel(0, 0).a == 0) && (get_pixel(result.width / 2 - 4, result.height / 2 - 4).a == 255));

   // JPEG has no transparency, the corners become white
   set_select(save, "Format", "JPEG");
   snprintf(out_file, sizeof(out_file), "%s/o.jpg", folder);
   set_text(save, "File", out_file);
   run();
   CHECK(!rn_graph_get_error(graph, NULL)[0] && FileExists(out_file));
   char command[2400];
   snprintf(command, sizeof(command), "test \"$(magick '%s' -format '%%m %%[pixel:p{0,0}]' info:)\" = 'JPEG srgb(255,255,255)'", out_file);
   CHECK(system(command) == 0);
   snprintf(out_file, sizeof(out_file), "%s/o 'x.png", folder);
   set_text(save, "File", out_file);
   set_select(save, "Format", "PNG");

   node_id = add_filter(load, "Flip");
   CHECK(run() && is_color(39, 0, 0, 255, 0) && is_color(1, 10, 0, 0, 255));
   set_select(node_id, "Direction", "Vertical");
   CHECK(run() && is_color(0, 19, 0, 255, 0));
   set_select(node_id, "Direction", "Both");
   CHECK(run() && is_color(39, 19, 0, 255, 0));

   node_id = add_filter(load, "Brightness");
   CHECK(run() && is_color(10, 10, 255, 0, 0));
   set_number(node_id, "Brightness", 50);
   CHECK(run() && (get_pixel(10, 10).g > 60));
   set_number(node_id, "Brightness", -100);
   set_number(node_id, "Contrast", -20);
   CHECK(run());

   node_id = add_filter(load, "Modulate");
   CHECK(run() && is_color(10, 10, 255, 0, 0));
   set_number(node_id, "Hue", 120);
   CHECK(run() && is_color(10, 10, 0, 255, 0));
   set_number(node_id, "Hue", -120);
   CHECK(run() && is_color(10, 10, 0, 0, 255));
   set_number(node_id, "Hue", 0);
   set_number(node_id, "Saturation", 0);
   CHECK(run() && (get_pixel(10, 10).r == get_pixel(10, 10).g));

   node_id = add_filter(load, "Grayscale");
   CHECK(run() && (get_pixel(10, 10).r == get_pixel(10, 10).b) && (get_pixel(10, 10).r > get_pixel(30, 10).r));

   // Invert keeps transparency, also after Brightness, and works on gray images
   RN_Id invert = add_filter(load, "Invert");
   CHECK(run() && is_color(10, 10, 0, 255, 255) && (get_pixel(10, 10).a == 255));
   RN_Id half = add_node("Load");
   set_text(half, "File", "xc:rgba(200,100,50,0.5)[8x8!]");
   link_image(half, invert, "Image");
   CHECK(run() && is_color(3, 3, 55, 155, 205) && (abs(get_pixel(3, 3).a - 128) < 3));
   RN_Id brightness = add_node("Brightness");
   RN_Id grayscale  = add_node("Grayscale");
   link_image(half, brightness, "Image");
   link_image(brightness, save, "Image");
   set_number(brightness, "Brightness", 30);
   set_number(brightness, "Contrast", 20);
   CHECK(run() && (abs(get_pixel(3, 3).a - 128) < 3) && (get_pixel(3, 3).r > 210));
   link_image(load, grayscale, "Image");
   link_image(grayscale, invert, "Image");
   link_image(invert, save, "Image");
   CHECK(run() && (get_pixel(10, 10).r == get_pixel(10, 10).b) && (get_pixel(10, 10).r < get_pixel(30, 10).r) && (get_pixel(10, 10).a == 255));

   node_id = add_filter(load, "Blur");
   CHECK(run() && (get_pixel(20, 10).r > 50) && (get_pixel(20, 10).b > 50));
   set_number(node_id, "Radius", 0);
   CHECK(run() && is_color(21, 10, 0, 0, 255));

   node_id = add_filter(load, "Sharpen");
   CHECK(run() && is_color(10, 10, 255, 0, 0));
   set_number(node_id, "Radius", 0);
   CHECK(run());
   set_number(node_id, "Radius", 1.5f);
   set_number(node_id, "Amount", 2.5f);
   CHECK(run() && strstr(get_command(), "0x1.5+2.5+0"));
} // >>>

static void test_composite(RN_Id load, const char *gray_file) // <<<
{
   RN_Id composite  = add_node("Composite");
   RN_Id background = add_node("Load");
   RN_Id foreground = add_node("Crop");
   set_text(background, "File", gray_file);
   CHECK(strstr(get_command(), "magick"));

   link_image(composite, save, "Image");
   CHECK(strstr(get_command(), "Composite: Background is not connected"));
   link_image(background, composite, "Background");
   CHECK(strstr(get_command(), "Foreground is not connected") && !rn_graph_run(graph, pool, NULL));

   // an 8x8 blue square on gray
   link_image(load, foreground, "Image");
   set_number(foreground, "Width", 8);
   set_number(foreground, "Height", 8);
   set_select(foreground, "Position", "Right");
   link_image(foreground, composite, "Foreground");
   CHECK(run() && is_size(40, 20) && is_color(20, 10, 0, 0, 255) && is_color(1, 1, 128, 128, 128) && is_color(30, 10, 128, 128, 128));

   set_select(composite, "Position", "Bottom Right");
   set_number(composite, "X", 2);
   set_number(composite, "Y", 1);
   CHECK(run() && is_color(37, 18, 0, 0, 255) && is_color(38, 18, 128, 128, 128) && is_color(37, 19, 128, 128, 128));
   CHECK(is_color(30, 11, 0, 0, 255) && is_color(29, 11, 128, 128, 128));
   set_number(composite, "Opacity", 50);
   CHECK(run() && is_color(33, 15, 64, 64, 192));
   set_number(composite, "Opacity", 0);
   CHECK(run() && is_color(33, 15, 128, 128, 128));
   set_number(composite, "Opacity", 100);

   // blue on gray with every blend mode, -1 means any color
   static const struct { const char *name; int r, g, b; } blends[] =
   {
      {"Normal",     0,   0,   255},
      {"Multiply",   0,   0,   128},
      {"Screen",     128, 128, 255},
      {"Overlay",    1,   1,   255},
      {"Soft Light", -1,  -1,  -1 },
      {"Hard Light", 0,   0,   255},
      {"Darken",     0,   0,   128},
      {"Lighten",    128, 128, 255},
      {"Difference", 128, 128, 127},
      {"Add",        128, 128, 255},
   };
   for (int i = 0; i < (int)(sizeof(blends) / sizeof(blends[0])); i++)
   {
      set_select(composite, "Blend", blends[i].name);
      bool is_ok = run() && ((blends[i].r < 0) || is_color(33, 15, blends[i].r, blends[i].g, blends[i].b));
      if (!CHECK(is_ok))
      {
         Color color = get_pixel(33, 15);
         printf("     %s: %d %d %d\n", blends[i].name, color.r, color.g, color.b);
      }
   }

   // nested, both inputs from the same node, settings of one must not change the other
   set_select(composite, "Blend", "Multiply");
   RN_Id composite2 = add_node("Composite");
   RN_Id resize     = add_node("Resize");
   set_select(composite2, "Position", "Top Left");
   set_number(composite2, "X", 0);
   set_number(composite2, "Y", 0);
   link_image(composite, composite2, "Background");
   link_image(composite, resize, "Image");
   link_image(resize, composite2, "Foreground");
   link_image(composite2, save, "Image");
   CHECK(run() && is_size(40, 20) && is_color(1, 1, 128, 128, 128) && is_color(35, 15, 0, 0, 128) && is_color(17, 7, 0, 0, 128) && is_color(12, 7, 128, 128, 128));

   RN_Id resize2 = add_node("Resize");
   set_select(resize2, "Mode", "Fill");
   set_number(resize2, "Width", 20);
   set_number(resize2, "Height", 20);
   link_image(composite2, resize2, "Image");
   link_image(resize2, save, "Image");
   CHECK(run() && is_size(20, 20));

   RN_Id rotate = add_node("Rotate");
   set_number(rotate, "Angle", 30);
   link_image(load, rotate, "Image");
   link_image(rotate, composite2, "Foreground");
   link_image(composite2, save, "Image");
   CHECK(run() && is_size(40, 20) && is_color(0, 0, 128, 128, 128));
} // >>>

static void test_text(void) // <<<
{
   RN_Id white = add_node("Load");
   RN_Id text  = add_node("Text");
   set_text(white, "File", "xc:white[300x100!]");
   link_image(white, text, "Image");
   link_image(text, save, "Image");

   // a file that ImageMagick would read with @file
   char secret[1100];
   snprintf(secret, sizeof(secret), "%s/secret.txt", folder);
   SaveFileText(secret, "SECRET");

   CHECK(run() && is_size(300, 100) && has_ink(100, 20, 200, 80) && !has_ink(0, 0, 60, 100));
   set_select(text, "Position", "Top Left");
   CHECK(run() && has_ink(0, 0, 60, 60) && !has_ink(200, 0, 300, 100));
   set_select(text, "Position", "Center");
   set_number(text, "Size", 20);

   // texts with characters that ImageMagick would replace, %s is the secret file
   static const char *texts[] =
   {
      "@%s", "50%% off %%w", "a\\nb", "c:\\dir\\x", "-x", "&lt;b&gt; &amp; & 'q' \"z\"", "\xc3\xa4\xc3\xb6\xc3\xbc", "%%[fx:1+1] \\", "a  b"
   };
   for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++)
   {
      char value[1300];
      snprintf(value, sizeof(value), texts[i], secret);
      set_number(text, "Size", (i == 0) ? 6 : 20);
      set_text(text, "Text", value);
      if (!CHECK(run() && has_ink(0, 0, 300, 100)))
      {
         printf("     text %s: %s\n", value, get_command());
      }
   }

   set_text(text, "Text", "");
   CHECK(run() && !has_ink(0, 0, 300, 100));
   set_text(text, "Text", "x");
   set_text(text, "Color", "nocolor");
   CHECK(!run() && rn_graph_get_error(graph, NULL)[0]);
   set_text(text, "Color", "#ff0000");
   CHECK(run());
   set_text(text, "Font", "/no/font");
   CHECK(!run() && rn_graph_get_error(graph, NULL)[0]);
} // >>>

static void test_load_view_info(const char *image_file) // <<<
{
   // files with more images: the first one, or the one in brackets
   char gif[1100];
   char command[2400];
   snprintf(gif, sizeof(gif), "%s/two.GIF", folder);
   snprintf(command, sizeof(command), "magick -size 30x30 xc:red xc:blue 'GIF:%s'", gif);
   CHECK(system(command) == 0);

   RN_Id load = add_node("Load");
   link_image(load, save, "Image");
   set_text(load, "File", gif);
   CHECK(run() && is_size(30, 30) && is_color(3, 3, 255, 0, 0));
   char second[1200];
   snprintf(second, sizeof(second), "%s[1]", gif);
   set_text(load, "File", second);
   CHECK(run() && is_color(3, 3, 0, 0, 255));

   // a name that starts with - is no option
   set_text(load, "File", "-x.png");
   CHECK(strstr(get_command(), "magick ./-x.png "));
   set_text(load, "File", "");
   CHECK(strstr(get_command(), "Load Image: File is empty"));

   // no part file is left after an error
   char part_file[1200];
   snprintf(part_file, sizeof(part_file), "%s.part", out_file);
   set_text(load, "File", "/no/file.png");
   CHECK(!run() && !FileExists(part_file));

   // View and Info
   set_text(load, "File", image_file);
   RN_Id view = add_node("View");
   RN_Id info = add_node("Info");
   link_image(load, view, "Image");
   link_image(load, info, "Image");
   CHECK(run());
   CHECK(rn_graph_get_param(graph, get_param(view, "Preview"))->image.width == 40);
   CHECK(strstr(rn_param_get_text(graph, get_param(info, "Info")), "Size: 40 x 20"));
   set_text(save, "File", "");
   CHECK(strcmp(get_command(), "File is empty") == 0);
} // >>>

int main(void) // <<<
{
   if (system("magick -version > /dev/null 2>&1") != 0)
   {
      printf("imagemagick      skipped, \"magick\" is not installed\n");
      return 0;
   }

   SetTraceLogLevel(LOG_NONE);
   folder = test_new_folder();
   pool   = rn_pool_new();
   graph  = rn_graph_new();
   im_pool_add_types(pool);
   snprintf(out_file, sizeof(out_file), "%s/o 'x.png", folder); // a quote and a space in the name

   // test images: 40x20, left red, right blue, a green square at the top left; and a gray one
   char image_file[1100];
   char gray_file[1100];
   snprintf(image_file, sizeof(image_file), "%s/in.png", folder);
   snprintf(gray_file,  sizeof(gray_file),  "%s/gray.png", folder);
   Image image = GenImageColor(40, 20, (Color){255, 0, 0, 255});
   ImageDrawRectangle(&image, 20, 0, 20, 20, (Color){0, 0, 255, 255});
   ImageDrawRectangle(&image, 0, 0, 4, 4, (Color){0, 255, 0, 255});
   ExportImage(image, image_file);
   UnloadImage(image);
   image = GenImageColor(40, 20, (Color){128, 128, 128, 255});
   ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
   ExportImage(image, gray_file);
   UnloadImage(image);

   // Load -> Save, the file is written as .part first
   save = add_node("Save");
   set_text(save, "File", out_file);
   RN_Id load = add_node("Load");
   CHECK(strstr(get_command(), "Image is not connected"));
   set_text(load, "File", image_file);
   link_image(load, save, "Image");
   CHECK(run() && is_size(40, 20) && is_color(1, 1, 0, 255, 0) && is_color(30, 10, 0, 0, 255));
   char part_file[1200];
   snprintf(part_file, sizeof(part_file), "%s.part", out_file);
   CHECK(!FileExists(part_file));

   test_filters(load);
   test_composite(load, gray_file);
   test_text();
   test_load_view_info(image_file);

   if (result.data) UnloadImage(result);
   rn_graph_free(graph);
   rn_pool_free(pool);
   free(folder);
   return test_finish("imagemagick");
} // >>>

// vim: fdm=marker fmr=<<<,>>>
