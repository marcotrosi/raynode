// the FFmpeg example: every node, checked with ffprobe and the frames of the result, needs "ffmpeg" and "ffprobe"

#include "raynode.c"
#include "raynode_command.c"
#include "imagemagick.c"
#include "ffmpeg.c"
#include "test.h"
#include <stdarg.h>

static RN_Pool      *pool;
static RN_GraphData *graph;
static RN_Id         save;
static RN_Id         view;
static Image         frame;
static char         *folder;
static char          out_file[1100];
static char          probe[4096];     // what ffprobe said about out_file

#define RGB_RED    255,   0,   0
#define RGB_GREEN    0, 128,   0
#define RGB_BLUE     0,   0, 255
#define RGB_WHITE  255, 255, 255
#define RGB_YELLOW 255, 255,   0
#define RGB_BLACK    0,   0,   0

// prototypes <<<
static const char * get_command(void);
static const char * get_error(void);
static RN_Id        add_node(const char *type);
static RN_Id        get_param(RN_Id node_id, const char *name);
static void         set_number(RN_Id node_id, const char *name, float value);
static void         set_text(RN_Id node_id, const char *name, const char *value);
static void         set_bool(RN_Id node_id, const char *name, bool value);
static void         set_select(RN_Id node_id, const char *name, const char *item);
static void         link_video(RN_Id from, RN_Id to, const char *input);
static void         link_to_end(RN_Id node_id);
static bool         run_only(RN_Id node_id);
static void         read_probe(const char *file);
static float        get_duration(bool is_audio);
static bool         save_video(void);
static bool         is_near(float a, float b);
static bool         see(float time);
static bool         is_color(float x, float y, int r, int g, int b);
static int          shell(const char *format, ...);
// >>>

// helpers <<<
static const char * get_command(void) // <<<
{
   rn_graph_update_previews(graph, pool);
   RN_Param *param = rn_graph_get_param(graph, rn_node_get_param_id(graph, save, "Command"));
   return param->value_text[0] ? param->value_text : param->display_message;
} // >>>

static const char * get_error(void) // <<<
{
   return rn_graph_get_error(graph, NULL);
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

static void set_bool(RN_Id node_id, const char *name, bool value) // <<<
{
   rn_param_set_bool(graph, get_param(node_id, name), value);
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

static void link_video(RN_Id from, RN_Id to, const char *input) // <<<
{
   RN_Id in   = rn_node_get_pin_id(graph, to, input, RN_PIN_DIR_INPUT);
   RN_Id link = rn_pin_get_link(graph, in);
   if (link) rn_graph_remove_link(graph, link);
   CHECK(rn_graph_add_link(graph, rn_node_get_pin_id(graph, from, "Video", RN_PIN_DIR_OUTPUT), in) != RN_NO_ID);
} // >>>

static void link_to_end(RN_Id node_id) // <<<
{
   // Save and View get the video of this node
   link_video(node_id, save, "Video");
   link_video(node_id, view, "Video");
} // >>>

static bool run_only(RN_Id node_id) // <<<
{
   RN_GraphView *selection = rn_view_new();
   rn_view_select_node(selection, node_id, false);
   bool is_ok = rn_graph_run(graph, pool, selection);
   rn_view_free(selection);
   while (rn_graph_is_running(graph))
   {
      rn_graph_update_run(graph);
      usleep(1000);
   }
   return is_ok && !get_error()[0];
} // >>>

static void read_probe(const char *file) // <<<
{
   // one line per stream: codec,width,height,aspect,duration
   char command[1500];
   snprintf(command, sizeof(command), "ffprobe -v error -show_entries stream=codec_name,width,height,sample_aspect_ratio,duration -of csv=p=0 \"%s\"", file);
   FILE *f    = popen(command, "r");
   int   size = fread(probe, 1, sizeof(probe) - 1, f);
   probe[size] = 0;
   pclose(f);
} // >>>

static float get_duration(bool is_audio) // <<<
{
   // the last value of the first line (video) or the second line (audio)
   const char *line = probe;
   if (is_audio)
   {
      line = strchr(probe, '\n');
      if (!line) return -1;
      line++;
   }
   int end = strcspn(line, "\n");
   while ((end > 0) && (line[end - 1] != ',')) end--;
   return end ? atof(line + end) : -1;
} // >>>

static bool save_video(void) // <<<
{
   remove(out_file);
   probe[0] = 0;
   if (!run_only(save)) return false;
   read_probe(out_file);
   return FileExists(out_file);
} // >>>

static bool is_near(float a, float b) // <<<
{
   return fabsf(a - b) < 0.15f;
} // >>>

static bool see(float time) // <<<
{
   // the frame that View shows at this time
   set_number(view, "Time", time);
   if (!run_only(view)) return false;
   if (frame.data) UnloadImage(frame);
   frame = ImageCopy(rn_graph_get_param(graph, get_param(view, "Preview"))->image);
   return frame.data != NULL;
} // >>>

static bool is_color(float x, float y, int r, int g, int b) // <<<
{
   // x and y from 0 to 1, colors of videos are not exact
   Color color = GetImageColor(frame, x * (frame.width - 1), y * (frame.height - 1));
   bool  is_ok = (abs(color.r - r) < 45) && (abs(color.g - g) < 45) && (abs(color.b - b) < 45);
   if (!is_ok) printf("     pixel %g %g = %d %d %d\n", x, y, color.r, color.g, color.b);
   return is_ok;
} // >>>

static int shell(const char *format, ...) // <<<
{
   char    command[3000];
   va_list args;
   va_start(args, format);
   vsnprintf(command, sizeof(command), format, args);
   va_end(args);
   return system(command);
} // >>>
// >>>

int main(void) // <<<
{
   if ((system("ffmpeg -version > /dev/null 2>&1") != 0) || (system("ffprobe -version > /dev/null 2>&1") != 0))
   {
      printf("ffmpeg           skipped, \"ffmpeg\" or \"ffprobe\" is not installed\n");
      return 0;
   }

   SetTraceLogLevel(LOG_NONE);
   folder = test_new_folder();
   pool   = rn_pool_new();
   graph  = rn_graph_new();
   im_pool_add_types(pool);
   ff_pool_add_types(pool);

   char in_file[1100];
   char quiet_file[1100];
   char picture_file[1100];
   char part_file[1200];
   snprintf(out_file,     sizeof(out_file),     "%s/o 'x.mp4",   folder);
   snprintf(in_file,      sizeof(in_file),      "%s/in put.mp4", folder);
   snprintf(quiet_file,   sizeof(quiet_file),   "%s/quiet.mp4",  folder);
   snprintf(picture_file, sizeof(picture_file), "%s/pic.png",    folder);
   snprintf(part_file,    sizeof(part_file),    "%s/o 'x.part.mp4", folder);

   // test videos <<<
   // 4 s with sound, 0-2 s: red, green, blue, white quarters, 2-4 s: yellow
   CHECK(shell("ffmpeg -loglevel error -y -f lavfi -i 'color=red:s=320x180:d=4:r=25,drawbox=160:0:160:90:green:fill,drawbox=0:90:160:90:blue:fill,"
               "drawbox=160:90:160:90:white:fill,drawbox=0:0:320:180:yellow:fill:enable=gte(t\\,2)' -f lavfi -i sine=d=4 -pix_fmt yuv420p -g 10 \"%s\"", in_file) == 0);
   // 1 s without sound, and a black picture
   CHECK(shell("ffmpeg -loglevel error -y -i \"%s\" -t 1 -an \"%s\" && ffmpeg -loglevel error -y -f lavfi -i color=black:s=40x20 -frames:v 1 \"%s\"", in_file, quiet_file, picture_file) == 0);
   // >>>

   // Load, Save, View <<<
   save = add_node("SaveVideo");
   view = add_node("ViewFrame");
   RN_Id load = add_node("LoadVideo");
   CHECK(strcmp(get_command(), "Video is not connected") == 0);
   link_to_end(load);
   set_text(save, "File", out_file);

   // without a file Load makes a test video of 10 s
   CHECK(strstr(get_command(), "lavfi") && save_video() && is_near(get_duration(false), 10) && is_near(get_duration(true), 10));

   set_text(load, "File", in_file);
   CHECK(save_video() && strstr(probe, "h264,320,180,1:1") && strstr(probe, "aac") && is_near(get_duration(false), 4));
   CHECK(see(0) && is_color(0.2, 0.2, RGB_RED) && is_color(0.8, 0.2, RGB_GREEN) && is_color(0.2, 0.8, RGB_BLUE) && is_color(0.8, 0.8, RGB_WHITE));
   CHECK(see(3) && is_color(0.2, 0.2, RGB_YELLOW));
   CHECK(!FileExists(part_file));
   CHECK(!see(50) && strstr(get_error(), "no frame"));

   set_bool(load, "Audio", false);
   CHECK(strstr(get_command(), "-an") && save_video() && !strstr(probe, "aac"));
   set_bool(load, "Audio", true);
   // >>>

   // the first Trim is an input option, a later one a filter <<<
   RN_Id trim = add_node("Trim");
   link_video(load, trim, "Video");
   link_to_end(trim);
   CHECK(!strstr(get_command(), "-ss") && !strstr(get_command(), "-t "));
   set_number(trim, "Start", 1);
   set_number(trim, "Duration", 2);
   CHECK(strstr(get_command(), "-ss 1 -t 2 -i") && !strstr(get_command(), "trim"));
   CHECK(save_video() && is_near(get_duration(false), 2) && is_near(get_duration(true), 2));
   CHECK(see(0) && is_color(0.2, 0.2, RGB_RED) && see(1.5) && is_color(0.2, 0.2, RGB_YELLOW) && !see(2.5));

   set_select(save, "Codec", "Copy");
   CHECK(strstr(get_command(), "-c copy") && save_video() && (get_duration(false) > 1.9f));
   set_select(save, "Codec", "H.264");

   RN_Id trim2 = add_node("Trim");
   link_video(trim, trim2, "Video");
   link_to_end(trim2);
   set_number(trim2, "Start", 0.5f);
   set_number(trim2, "Duration", 1);
   CHECK(strstr(get_command(), "trim=start=0.5:duration=1") && save_video() && is_near(get_duration(false), 1) && is_near(get_duration(true), 1));
   CHECK(see(0.2) && is_color(0.2, 0.2, RGB_RED) && see(0.8) && is_color(0.2, 0.2, RGB_YELLOW));
   set_select(save, "Codec", "Copy");
   CHECK(strstr(get_command(), "Copy doesn't"));
   set_select(save, "Codec", "H.265");
   CHECK(save_video() && strstr(probe, "hevc"));
   set_select(save, "Codec", "H.264");
   // >>>

   // the order matters: Trim then Speed, Speed then Trim <<<
   RN_Id speed = add_node("Speed");
   set_number(trim, "Start", 1);
   set_number(trim, "Duration", 2);
   link_video(trim, speed, "Video");
   link_to_end(speed);
   CHECK(save_video() && is_near(get_duration(false), 1) && is_near(get_duration(true), 1));
   CHECK(see(0.2) && is_color(0.2, 0.2, RGB_RED) && see(0.7) && is_color(0.2, 0.2, RGB_YELLOW));

   link_video(load, speed, "Video");
   set_number(trim, "Duration", 0);
   link_video(speed, trim, "Video");
   link_to_end(trim);
   CHECK(save_video() && is_near(get_duration(false), 1) && is_near(get_duration(true), 1) && see(0) && is_color(0.2, 0.2, RGB_YELLOW));

   // atempo only goes from 0.5 to 2, so it is chained
   link_to_end(speed);
   set_number(speed, "Speed", 5);
   CHECK(strstr(get_command(), "atempo=2,atempo=2,atempo=1.25") && save_video() && is_near(get_duration(false), 0.8f) && is_near(get_duration(true), 0.8f));
   set_number(speed, "Speed", 0.2f);
   CHECK(strstr(get_command(), "atempo=0.5,atempo=0.5,atempo=0.8") && save_video());
   CHECK((fabsf(get_duration(false) - 20) < 0.5f) && (fabsf(get_duration(true) - 20) < 0.5f));
   set_number(speed, "Speed", 1);
   CHECK(!strstr(get_command(), "PTS"));
   set_number(speed, "Speed", 2);
   // >>>

   // Crop and Scale in both orders <<<
   RN_Id crop  = add_node("CropVideo");
   RN_Id scale = add_node("Scale");
   set_number(crop, "Width", 160);
   set_number(crop, "Height", 90);
   set_select(crop, "Position", "Top Left");
   set_number(scale, "Width", 160);
   set_number(scale, "Height", 90);
   link_video(load, crop, "Video");
   link_video(crop, scale, "Video");
   link_to_end(scale);
   CHECK(save_video() && strstr(probe, "160,90,1:1") && see(0) && is_color(0.2, 0.2, RGB_RED) && is_color(0.8, 0.8, RGB_RED));
   link_video(load, scale, "Video");
   link_video(scale, crop, "Video");
   link_to_end(crop);
   CHECK(save_video() && strstr(probe, "160,90,1:1") && see(0) && is_color(0.2, 0.2, RGB_RED) && is_color(0.8, 0.8, RGB_WHITE));
   link_video(load, crop, "Video");
   link_video(load, scale, "Video");

   // all positions, X and Y move away from the side
   static const char *positions[] = {"Top Left", "Top", "Top Right", "Left", "Center", "Right", "Bottom Left", "Bottom", "Bottom Right"};
   set_number(crop, "Width", 80);
   set_number(crop, "Height", 40);
   for (int i = 0; i < 9; i++)
   {
      int column = i % 3;
      int row    = i / 3;
      set_select(crop, "Position", positions[i]);
      set_number(crop, "X", (column == 1) ? 60 : 10);
      set_number(crop, "Y", (row == 1) ? -30 : 10);

      bool  is_right = (column > 0);
      bool  is_low   = (row == 2);
      Color expected = is_right ? (is_low ? (Color){RGB_WHITE} : (Color){RGB_GREEN}) : (is_low ? (Color){RGB_BLUE} : (Color){RGB_RED});
      if (!CHECK(see(0) && is_color(0.5, 0.5, expected.r, expected.g, expected.b)))
      {
         printf("     %s\n", positions[i]);
      }
   }
   set_number(crop, "X", 0);
   set_number(crop, "Y", 0);

   set_number(crop, "Width", 4000);
   CHECK(!save_video() && strstr(get_error(), "Save Video: Invalid too big"));
   set_number(crop, "Width", 80);

   link_to_end(scale);
   set_number(scale, "Width", 100);
   set_number(scale, "Height", 100);
   CHECK(save_video() && strstr(probe, "100,56,"));
   set_select(scale, "Mode", "Fill");
   CHECK(save_video() && strstr(probe, "100,100,") && see(0) && is_color(0.1, 0.1, RGB_RED) && is_color(0.9, 0.9, RGB_WHITE));
   set_select(scale, "Mode", "Stretch");
   CHECK(save_video() && strstr(probe, "100,100,1:1"));
   // >>>

   // Volume <<<
   RN_Id volume = add_node("Volume");
   set_number(volume, "Percent", 50);
   link_video(load, volume, "Video");
   link_to_end(volume);
   CHECK(strstr(get_command(), "-af volume=0.5") && !strstr(get_command(), "-vf") && save_video());
   set_number(volume, "Percent", 0);
   CHECK(save_video());
   CHECK(shell("ffmpeg -hide_banner -i \"%s\" -af volumedetect -f null - 2>&1 | grep -q 'max_volume: -91'", out_file) == 0);
   set_number(volume, "Percent", 50);
   set_text(load, "File", quiet_file);
   CHECK(save_video());
   set_text(load, "File", in_file);
   // >>>

   // Overlay <<<
   RN_Id overlay = add_node("Overlay");
   RN_Id load2   = add_node("LoadVideo");
   RN_Id scale2  = add_node("Scale");
   link_to_end(overlay);
   CHECK(strstr(get_command(), "Background is not connected"));
   link_video(load, overlay, "Background");
   CHECK(strstr(get_command(), "Foreground is not connected"));
   set_text(load2, "File", picture_file);
   link_video(load2, overlay, "Foreground");
   CHECK(save_video() && strstr(probe, "320,180") && is_near(get_duration(false), 4) && is_near(get_duration(true), 4));
   CHECK(see(3) && is_color(0.97, 0.97, RGB_BLACK) && is_color(0.8, 0.8, RGB_YELLOW));

   // length: the picture lasts as long as the background
   static const char *lengths[] = {"Longest", "Shortest", "Background"};
   set_select(overlay, "Length", "Background");
   CHECK(save_video() && is_near(get_duration(false), 4) && see(3) && is_color(0.97, 0.97, RGB_BLACK));
   set_text(load2, "File", quiet_file);
   float expected[] = {4, 1, 4};
   for (int i = 0; i < 3; i++)
   {
      set_select(overlay, "Length", lengths[i]);
      CHECK(save_video() && is_near(get_duration(false), expected[i]));
   }
   link_video(load2, overlay, "Background");
   link_video(load, overlay, "Foreground");
   float expected2[] = {4, 1, 1};
   set_bool(load2, "Audio", false);
   for (int i = 0; i < 3; i++)
   {
      set_select(overlay, "Length", lengths[i]);
      CHECK(save_video() && is_near(get_duration(false), expected2[i]));
   }

   // sound of the background, the foreground, both or none
   set_select(overlay, "Length", "Longest");
   CHECK(!strstr(probe, "aac"));
   set_select(overlay, "Audio", "Foreground");
   CHECK(save_video() && strstr(probe, "aac"));
   set_select(overlay, "Audio", "Mix");
   CHECK(!strstr(get_command(), "amix") && save_video() && strstr(probe, "aac"));
   set_select(overlay, "Audio", "None");
   CHECK(save_video() && !strstr(probe, "aac"));
   set_bool(load2, "Audio", true);
   // >>>

   // all together: a sound chain, nested overlays, the same source twice <<<
   link_video(load, volume, "Video");
   link_video(volume, overlay, "Background");
   link_video(load2, scale2, "Video");
   set_number(scale2, "Width", 80);
   set_number(scale2, "Height", 44);
   link_video(scale2, overlay, "Foreground");
   set_text(load2, "File", in_file);
   static const char *audios[] = {"Background", "Foreground", "None"};
   for (int i = 0; i < 3; i++)
   {
      set_select(overlay, "Audio", audios[i]);
      CHECK(save_video() && ((strstr(probe, "aac") != NULL) == (i < 2)));
   }
   set_select(overlay, "Audio", "Mix");
   for (int i = 0; i < 3; i++)
   {
      set_select(overlay, "Length", lengths[i]);
      CHECK(save_video() && strstr(probe, "aac"));
   }

   RN_Id overlay2 = add_node("Overlay");
   set_select(overlay2, "Position", "Top Left");
   link_video(overlay, overlay2, "Background");
   link_video(overlay, overlay2, "Foreground");
   RN_Id trim3 = add_node("Trim");
   set_number(trim3, "Start", 1);
   set_number(trim3, "Duration", 2);
   link_video(overlay2, trim3, "Video");
   link_to_end(trim3);
   CHECK(save_video() && is_near(get_duration(false), 2) && strstr(probe, "320,180") && see(1.5) && is_color(0.5, 0.5, RGB_YELLOW));

   // the shown text is the same command for a shell, also with a quote in the name
   remove(out_file);
   CHECK((shell("cd /; %s </dev/null 2>/dev/null", get_command()) == 0) && FileExists(out_file));
   // >>>

   // errors <<<
   link_video(volume, overlay, "Background");
   link_to_end(overlay);
   set_text(load, "File", quiet_file);
   CHECK(!save_video() && strstr(get_error(), "no sound"));
   set_text(load, "File", "/no/file.mp4");
   CHECK(!save_video() && strstr(get_error(), "Save Video: /no/file.mp4: No such file"));
   set_text(load, "File", picture_file);
   link_to_end(load);
   CHECK(save_video());
   SaveFileText(quiet_file, "hi");
   set_text(load, "File", quiet_file);
   CHECK(!save_video() && strstr(get_error(), "Invalid data"));
   set_text(load, "File", in_file);
   set_text(save, "File", "/no/dir/x.mp4");
   CHECK(!run_only(save));
   set_text(save, "File", "/tmp");
   CHECK(!run_only(save));
   set_text(save, "File", "");
   CHECK(strcmp(get_command(), "File is empty") == 0);
   set_text(load, "File", "");
   set_text(save, "File", out_file);
   CHECK(strstr(get_command(), "Load Video: File is empty"));
   set_text(load, "File", in_file);
   // >>>

   // the format comes from the name <<<
   snprintf(out_file, sizeof(out_file), "%s/o.gif", folder);
   set_text(save, "File", out_file);
   set_select(save, "Codec", "Auto");
   link_video(load, scale, "Video");
   link_to_end(scale);
   CHECK(save_video() && strstr(probe, "gif"));
   snprintf(part_file, sizeof(part_file), "%s/o.part.gif", folder);
   CHECK(!FileExists(part_file));
   // >>>

   if (frame.data) UnloadImage(frame);
   rn_graph_free(graph);
   rn_pool_free(pool);
   free(folder);
   return test_finish("ffmpeg");
} // >>>

// vim: fdm=marker fmr=<<<,>>>
