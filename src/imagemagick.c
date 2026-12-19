#include "imagemagick.h"
#include "raynode.h"
#include "raylib.h"

#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

// private structs <<<
// An image in a link is the list of arguments that creates it, without the program name.
// It is a list and not one string, so file names can contain spaces.
//
// ImageMagick keeps settings like -gravity for everything that follows,
// so every node has to set what it needs and to reset it afterwards.
typedef struct
{
   char **args;
   int    arg_count;
} IM_Command;
// >>>

// private prototypes <<<
static IM_Command *    im_command_new(void);
static IM_Command *    im_command_copy(const IM_Command *command);
static void            im_command_free(void *value);
static void            im_command_add(IM_Command *command, const char *arg);
static void            im_command_add_option(IM_Command *command, const char *option, const char *value);
static void            im_command_add_group(IM_Command *command, const IM_Command *group);
static char *          im_command_to_text(const IM_Command *command);
static bool            im_command_start(RN_Run *run, IM_Command *command, RN_CommandDone done, void *userdata);

static IM_Command *    im_run_copy_input(RN_Run *run, const char *name);
static const char *    im_run_get_gravity(RN_Run *run);
static const char *    im_run_get_offset(RN_Run *run);
static bool            im_run_error(RN_Run *run, const RN_CommandResult *result);

static const char *    im_font_get_default(void);
static char *          im_text_escape(const char *text);
static RN_Id           im_pool_add_filter(RN_Pool *pool, const char *name, const char *label, const char *category, RN_Action action);
static void            im_type_add_position(RN_Pool *pool, RN_Id type_id, int position);
// >>>

// items <<<
// what the user sees and the value for ImageMagick have the same index
#define IM_COUNT(items) ((int)(sizeof(items) / sizeof((items)[0])))

static const char *im_formats[]        = {"PNG", "JPEG", "WebP", "TIFF"};

static const char *im_positions[]      = {"Top Left",  "Top",   "Top Right", "Left", "Center", "Right", "Bottom Left", "Bottom", "Bottom Right"};
static const char *im_gravities[]      = {"NorthWest", "North", "NorthEast", "West", "Center", "East",  "SouthWest",   "South",  "SouthEast"};

static const char *im_blends[]         = {"Normal", "Multiply", "Screen", "Overlay", "Soft Light", "Hard Light", "Darken", "Lighten", "Difference", "Add"};
static const char *im_blend_composes[] = {"Over",   "Multiply", "Screen", "Overlay", "SoftLight",  "HardLight",  "Darken", "Lighten", "Difference", "Plus"};

static const char *im_resize_modes[]   = {"Percent", "Fit", "Fill", "Stretch"};
static const char *im_flip_modes[]     = {"Horizontal", "Vertical", "Both"};

enum { IM_POSITION_TOP_LEFT = 0, IM_POSITION_CENTER = 4 };
enum { IM_FORMAT_JPEG = 1 };
enum { IM_RESIZE_PERCENT, IM_RESIZE_FIT, IM_RESIZE_FILL, IM_RESIZE_STRETCH };
enum { IM_FLIP_HORIZONTAL, IM_FLIP_VERTICAL, IM_FLIP_BOTH };
// >>>

// commands <<<
static IM_Command * im_command_new(void) // <<<
{
   return calloc(1, sizeof(IM_Command));
} // >>>

static IM_Command * im_command_copy(const IM_Command *command) // <<<
{
   IM_Command *copy = im_command_new();
   for (int i = 0; i < command->arg_count; i++)
   {
      im_command_add(copy, command->args[i]);
   }
   return copy;
} // >>>

static void im_command_free(void *value) // <<<
{
   IM_Command *command = value;
   for (int i = 0; i < command->arg_count; i++)
   {
      free(command->args[i]);
   }
   free(command->args);
   free(command);
} // >>>

static void im_command_add(IM_Command *command, const char *arg) // <<<
{
   size_t size = strlen(arg) + 1;
   command->args = realloc(command->args, sizeof(char *) * (command->arg_count + 1));
   command->args[command->arg_count] = malloc(size);
   memcpy(command->args[command->arg_count], arg, size);
   command->arg_count++;
} // >>>

static void im_command_add_option(IM_Command *command, const char *option, const char *value) // <<<
{
   im_command_add(command, option);
   im_command_add(command, value);
} // >>>

static void im_command_add_group(IM_Command *command, const IM_Command *group) // <<<
{
   // a second image, calculated on its own
   im_command_add(command, "(");
   for (int i = 0; i < group->arg_count; i++)
   {
      im_command_add(command, group->args[i]);
   }
   im_command_add(command, ")");
} // >>>

static char * im_command_to_text(const IM_Command *command) // <<<
{
   // as it is typed in a shell, with quotes where they are needed, has to be freed
   static const char *program = "magick";
   static const char *safe    = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./:,+%@";

   size_t size = strlen(program) + 1;
   for (int i = 0; i < command->arg_count; i++)
   {
      size += (strlen(command->args[i]) * 4) + 3; // worst case: only quotes
   }

   char *text = malloc(size);
   char *end  = text + strlen(program);
   memcpy(text, program, strlen(program));

   for (int i = 0; i < command->arg_count; i++)
   {
      const char *arg       = command->args[i];
      bool        is_quoted = (arg[0] == 0) || (arg[strspn(arg, safe)] != 0);

      *end++ = ' ';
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
} // >>>

static bool im_command_start(RN_Run *run, IM_Command *command, RN_CommandDone done, void *userdata) // <<<
{
   // runs in the background, done gets the result, the command is freed
   const char **args = malloc(sizeof(char *) * (command->arg_count + 1));
   args[0] = "magick";
   for (int i = 0; i < command->arg_count; i++)
   {
      args[i + 1] = command->args[i];
   }

   bool is_ok = rn_run_start_command(run, args, command->arg_count + 1, done, userdata);
   free(args);
   im_command_free(command);
   return is_ok;
} // >>>
// >>>

// helpers for actions <<<
static IM_Command * im_run_copy_input(RN_Run *run, const char *name) // <<<
{
   // inputs must not be changed, so every node continues with a copy
   IM_Command *input = rn_run_get_input(run, name);
   if (!input)
   {
      rn_run_error(run, TextFormat("%s is not connected", name));
      return NULL;
   }
   return im_command_copy(input);
} // >>>

static const char * im_run_get_gravity(RN_Run *run) // <<<
{
   return im_gravities[rn_run_get_select(run, "Position")];
} // >>>

static const char * im_run_get_offset(RN_Run *run) // <<<
{
   return TextFormat("%+g%+g", rn_run_get_number(run, "X"), rn_run_get_number(run, "Y"));
} // >>>

static bool im_run_error(RN_Run *run, const RN_CommandResult *result) // <<<
{
   // first line without the position in the source code of ImageMagick
   char text[RN_ERROR_MAX];
   snprintf(text, sizeof(text), "%s", result->error);
   char *end = strstr(text, " @ ");
   if (end) *end = 0;
   text[strcspn(text, "\n")] = 0;
   return rn_run_error(run, text[0] ? text : "ImageMagick failed");
} // >>>

static const char * im_font_get_default(void) // <<<
{
   // ImageMagick often doesn't know any font, but a file always works
   static const char *files[] =
   {
      "/System/Library/Fonts/Helvetica.ttc",
      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
      "/usr/share/fonts/TTF/DejaVuSans.ttf",
      "C:/Windows/Fonts/arial.ttf"
   };

   for (int i = 0; i < IM_COUNT(files); i++)
   {
      if (FileExists(files[i])) return files[i];
   }
   return "";
} // >>>

static char * im_text_escape(const char *text) // <<<
{
   // ImageMagick would replace %w with the width and @file with the content of a file, has to be freed
   // only \n stays as it is, so that a text can have more than one line
   char *escaped = malloc((strlen(text) * 5) + 2);
   char *end     = escaped;

   if (text[0] == '@') *end++ = '\\';
   for (const char *c = text; *c != 0; c++)
   {
      bool is_entity = (*c == '&') && ((strncmp(c, "&lt;", 4) == 0) || (strncmp(c, "&gt;", 4) == 0) || (strncmp(c, "&amp;", 5) == 0));

      if (*c == '%')                          *end++ = '%';
      else if ((*c == '\\') && (c[1] != 'n')) *end++ = '\\';

      *end++ = *c;
      if (is_entity)
      {
         memcpy(end, "amp;", 4);
         end += 4;
      }
   }
   *end = 0;
   return escaped;
} // >>>
// >>>

// actions: input/output <<<
static bool im_load_action(RN_Run *run) // <<<
{
   const char *file = rn_run_get_text(run, "File");
   if (file[0] == 0) return rn_run_error(run, "File is empty");

   // these can contain many images, all other nodes expect only one
   // another one can be chosen with the syntax of ImageMagick, e.g. movie.gif[3]
   bool has_frames = IsFileExtension(file, ".gif;.webp;.tif;.tiff;.psd;.psb;.pdf;.heic;.heif;.avif;.ico;.mng");
   bool is_option  = (file[0] == '-');

   size_t size = strlen(file) + 8;
   char  *arg  = malloc(size);
   snprintf(arg, size, "%s%s%s", is_option ? "./" : "", file, has_frames ? "[0]" : "");

   IM_Command *command = im_command_new();
   im_command_add(command, arg);
   free(arg);
   return rn_run_set_output(run, "Image", command);
} // >>>

static IM_Command * im_save_new_command(RN_Run *run, const char *suffix) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return NULL;

   const char *file   = rn_run_get_text(run, "File");
   int         format = rn_run_get_select(run, "Format");
   if (file[0] == 0)
   {
      rn_run_error(run, "File is empty");
      im_command_free(command);
      return NULL;
   }

   if (format == IM_FORMAT_JPEG)
   {
      // can't store transparency, it would become black
      im_command_add_option(command, "-background", "white");
      im_command_add_option(command, "-alpha", "remove");
   }

   size_t size = strlen(file) + strlen(suffix) + 16;
   char  *arg  = malloc(size);
   snprintf(arg, size, "%s:%s%s", im_formats[format], file, suffix);
   im_command_add(command, arg);
   free(arg);
   return command;
} // >>>

static bool im_save_done(RN_Run *run, const RN_CommandResult *result, void *userdata) // <<<
{
   char   *file  = userdata;
   size_t  size  = strlen(file) + sizeof(".part");
   char   *part  = malloc(size);
   bool    is_ok = result->is_ok;
   snprintf(part, size, "%s.part", file);

   if (!is_ok)
   {
      remove(part);
      im_run_error(run, result);
   }
   else
   {
#if defined(_WIN32)
      remove(file); // rename doesn't replace files there
#endif
      if (rename(part, file) != 0) is_ok = rn_run_error(run, "Can't write the file");
   }
   free(part);
   free(file);
   return is_ok;
} // >>>

static bool im_save_action(RN_Run *run) // <<<
{
   // the file gets its real name when it is complete, so a cancelled run doesn't leave a broken file
   IM_Command *command = im_save_new_command(run, ".part");
   if (!command) return false;

   const char *file = rn_run_get_text(run, "File");
   size_t      size = strlen(file) + 1;
   char       *copy = malloc(size);
   memcpy(copy, file, size);
   return im_command_start(run, command, im_save_done, copy);
} // >>>

static bool im_save_preview(RN_Run *run) // <<<
{
   IM_Command *command = im_save_new_command(run, "");
   if (!command) return false;

   char *text  = im_command_to_text(command);
   bool  is_ok = rn_run_set_text(run, "Command", text);
   free(text);
   im_command_free(command);
   return is_ok;
} // >>>

static bool im_view_done(RN_Run *run, const RN_CommandResult *result, void *userdata) // <<<
{
   (void)userdata;
   if (!result->is_ok) return im_run_error(run, result);

   Image preview = LoadImageFromMemory(".png", result->output, result->size);
   if (!preview.data) return rn_run_error(run, "Can't read the result of ImageMagick");
   return rn_run_set_image(run, "Preview", preview);
} // >>>

static bool im_view_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   // only the first frame, not bigger than needed and written to stdout instead of a file
   im_command_add_option(command, "-delete", "1--1");
   im_command_add_option(command, "-resize", "800x800>");
   im_command_add_option(command, "-depth", "8");
   im_command_add(command, "PNG:-");
   return im_command_start(run, command, im_view_done, NULL);
} // >>>

static bool im_info_done(RN_Run *run, const RN_CommandResult *result, void *userdata) // <<<
{
   (void)userdata;
   if (!result->is_ok) return im_run_error(run, result);
   return rn_run_set_text(run, "Info", (const char *)result->output);
} // >>>

static bool im_info_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   im_command_add_option(command, "-format", "Size: %w x %h\\nFormat: %m\\nColors: %[colorspace], %z bit\\nUnique colors: %k\\n");
   im_command_add(command, "info:-");
   return im_command_start(run, command, im_info_done, NULL);
} // >>>
// >>>

// actions: size <<<
static bool im_resize_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   const char *size = TextFormat("%gx%g", rn_run_get_number(run, "Width"), rn_run_get_number(run, "Height"));
   switch (rn_run_get_select(run, "Mode"))
   {
      case IM_RESIZE_PERCENT:
         im_command_add_option(command, "-resize", TextFormat("%g%%", rn_run_get_number(run, "Percent")));
         break;

      case IM_RESIZE_FIT: // keeps the aspect ratio, not bigger than the size
         im_command_add_option(command, "-resize", size);
         break;

      case IM_RESIZE_FILL: // keeps the aspect ratio, cuts off what is too much
         im_command_add_option(command, "-resize", TextFormat("%s^", size));
         im_command_add_option(command, "-gravity", "Center");
         im_command_add_option(command, "-extent", size);
         im_command_add(command, "+gravity");
         break;

      case IM_RESIZE_STRETCH:
         im_command_add_option(command, "-resize", TextFormat("%s!", size));
         break;
   }
   return rn_run_set_output(run, "Image", command);
} // >>>

static bool im_crop_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   im_command_add_option(command, "-gravity", im_run_get_gravity(run));
   im_command_add_option(command, "-crop", TextFormat("%gx%g%s", rn_run_get_number(run, "Width"), rn_run_get_number(run, "Height"), im_run_get_offset(run)));
   im_command_add(command, "+repage"); // otherwise it remembers the old size and position
   im_command_add(command, "+gravity");
   return rn_run_set_output(run, "Image", command);
} // >>>

static bool im_rotate_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   float       angle   = rn_run_get_number(run, "Angle");
   const char *value   = TextFormat("%g", angle);
   bool        is_rect = (fmodf(angle, 90.0f) == 0.0f);

   if (angle != 0.0f)
   {
      if (is_rect)
      {
         im_command_add_option(command, "-rotate", value);
      }
      else
      {
         // the new corners are transparent
         im_command_add_option(command, "-background", "none");
         im_command_add_option(command, "-rotate", value);
         im_command_add(command, "+repage");
         im_command_add(command, "+background");
      }
   }
   return rn_run_set_output(run, "Image", command);
} // >>>

static bool im_flip_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   int mode = rn_run_get_select(run, "Direction");
   if (mode != IM_FLIP_VERTICAL)   im_command_add(command, "-flop");
   if (mode != IM_FLIP_HORIZONTAL) im_command_add(command, "-flip");
   return rn_run_set_output(run, "Image", command);
} // >>>
// >>>

// actions: color <<<
static bool im_brightness_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   im_command_add_option(command, "-channel", "RGB"); // not the transparency
   im_command_add_option(command, "-brightness-contrast", TextFormat("%gx%g", rn_run_get_number(run, "Brightness"), rn_run_get_number(run, "Contrast")));
   im_command_add(command, "+channel");
   return rn_run_set_output(run, "Image", command);
} // >>>

static bool im_modulate_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   // 100 is no change, the hue goes from 0 to 200 for a full turn
   float hue = 100.0f + (rn_run_get_number(run, "Hue") / 1.8f);
   im_command_add_option(command, "-modulate", TextFormat("%g,%g,%g", rn_run_get_number(run, "Brightness"), rn_run_get_number(run, "Saturation"), hue));
   return rn_run_set_output(run, "Image", command);
} // >>>

static bool im_grayscale_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   im_command_add_option(command, "-colorspace", "Gray");
   return rn_run_set_output(run, "Image", command);
} // >>>

static bool im_invert_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   im_command_add_option(command, "-channel", "RGB"); // not the transparency
   im_command_add(command, "-negate");
   im_command_add(command, "+channel");
   return rn_run_set_output(run, "Image", command);
} // >>>
// >>>

// actions: filter <<<
static bool im_blur_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   im_command_add_option(command, "-blur", TextFormat("0x%g", rn_run_get_number(run, "Radius")));
   return rn_run_set_output(run, "Image", command);
} // >>>

static bool im_sharpen_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   im_command_add_option(command, "-unsharp", TextFormat("0x%g+%g+0", rn_run_get_number(run, "Radius"), rn_run_get_number(run, "Amount")));
   return rn_run_set_output(run, "Image", command);
} // >>>
// >>>

// actions: combine and draw <<<
static bool im_composite_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Background");
   if (!command) return false;

   IM_Command *foreground = im_run_copy_input(run, "Foreground");
   if (!foreground)
   {
      im_command_free(command);
      return false;
   }

   int   blend   = rn_run_get_select(run, "Blend");
   float opacity = rn_run_get_number(run, "Opacity");
   if (opacity < 100.0f)
   {
      im_command_add_option(foreground, "-alpha", "set");
      im_command_add_option(foreground, "-channel", "A");
      im_command_add_option(foreground, "-evaluate", "multiply");
      im_command_add(foreground, TextFormat("%g", opacity / 100.0f));
      im_command_add(foreground, "+channel");
   }

   im_command_add_option(command, "-colorspace", "sRGB"); // on a gray background everything would become gray
   im_command_add_group(command, foreground);
   im_command_add_option(command, "-gravity", im_run_get_gravity(run));
   im_command_add_option(command, "-geometry", im_run_get_offset(run));
   im_command_add_option(command, "-compose", im_blend_composes[blend]);
   im_command_add(command, "-composite");
   im_command_add(command, "+compose");
   im_command_add(command, "+gravity");
   im_command_free(foreground);
   return rn_run_set_output(run, "Image", command);
} // >>>

static bool im_text_action(RN_Run *run) // <<<
{
   IM_Command *command = im_run_copy_input(run, "Image");
   if (!command) return false;

   const char *text  = rn_run_get_text(run, "Text");
   const char *font  = rn_run_get_text(run, "Font");
   const char *color = rn_run_get_text(run, "Color");
   if (text[0] != 0)
   {
      char *escaped = im_text_escape(text);
      if (font[0]  != 0) im_command_add_option(command, "-font", font);
      if (color[0] != 0) im_command_add_option(command, "-fill", color);
      im_command_add_option(command, "-pointsize", TextFormat("%g", rn_run_get_number(run, "Size")));
      im_command_add_option(command, "-gravity", im_run_get_gravity(run));
      im_command_add_option(command, "-annotate", im_run_get_offset(run));
      im_command_add(command, escaped);
      im_command_add(command, "+gravity");
      if (color[0] != 0) im_command_add(command, "+fill");
      if (font[0]  != 0) im_command_add(command, "+font");
      free(escaped);
   }
   return rn_run_set_output(run, "Image", command);
} // >>>
// >>>

// types <<<
static RN_Id im_pool_add_filter(RN_Pool *pool, const char *name, const char *label, const char *category, RN_Action action) // <<<
{
   // one image in, one image out
   RN_Id type_id = rn_pool_add_type(pool, name, label, category);
   rn_type_add_pin   (pool, type_id, "Image", RN_PIN_INPUT,  RN_PIN_IMAGE);
   rn_type_add_pin   (pool, type_id, "Image", RN_PIN_OUTPUT, RN_PIN_IMAGE);
   rn_type_set_action(pool, type_id, action, NULL);
   return type_id;
} // >>>

static void im_type_add_position(RN_Pool *pool, RN_Id type_id, int position) // <<<
{
   // the offset goes from the chosen side to the inside
   rn_type_add_param_select(pool, type_id, "Position", im_positions, IM_COUNT(im_positions), position);
   rn_type_add_param_number(pool, type_id, "X", 0.0f, -10000.0f, 10000.0f, 1.0f);
   rn_type_add_param_number(pool, type_id, "Y", 0.0f, -10000.0f, 10000.0f, 1.0f);
} // >>>

void im_pool_add_types(RN_Pool *pool) // <<<
{
   rn_pool_set_free_value(pool, im_command_free);

   // input/output <<<
   RN_Id load = rn_pool_add_type(pool, "Load", "Load Image", "Input/Output");
   rn_type_add_pin         (pool, load, "Image", RN_PIN_OUTPUT, RN_PIN_IMAGE);
   rn_type_add_param_text  (pool, load, "File", "logo:"); // test image that is part of ImageMagick
   rn_type_set_action      (pool, load, im_load_action, NULL);

   RN_Id save = rn_pool_add_type(pool, "Save", "Save Image", "Input/Output");
   rn_type_add_pin         (pool, save, "Image", RN_PIN_INPUT, RN_PIN_IMAGE);
   rn_type_add_param_text  (pool, save, "File", "out/output.png");
   rn_type_add_param_select(pool, save, "Format", im_formats, IM_COUNT(im_formats), 0);
   rn_type_add_display_text(pool, save, "Command", 240.0f, 5);
   rn_type_set_action      (pool, save, im_save_action, NULL);
   rn_type_set_preview     (pool, save, "Command", im_save_preview);

   RN_Id view = rn_pool_add_type(pool, "View", "View Image", "Input/Output");
   rn_type_add_pin          (pool, view, "Image", RN_PIN_INPUT, RN_PIN_IMAGE);
   rn_type_add_display_image(pool, view, "Preview", 240.0f, 8);
   rn_type_set_action       (pool, view, im_view_action, NULL);

   RN_Id info = rn_pool_add_type(pool, "Info", "Image Info", "Input/Output");
   rn_type_add_pin         (pool, info, "Image", RN_PIN_INPUT, RN_PIN_IMAGE);
   rn_type_add_display_text(pool, info, "Info", 200.0f, 4);
   rn_type_set_action      (pool, info, im_info_action, NULL);
   // >>>

   // size <<<
   RN_Id resize = im_pool_add_filter(pool, "Resize", NULL, "Size", im_resize_action);
   rn_type_add_param_select(pool, resize, "Mode", im_resize_modes, IM_COUNT(im_resize_modes), IM_RESIZE_PERCENT);
   rn_type_add_param_number(pool, resize, "Percent", 50.0f, 1.0f, 1000.0f, 1.0f); // only for the mode with the same name
   rn_type_add_param_number(pool, resize, "Width",  800.0f, 1.0f, 20000.0f, 1.0f); // for all others
   rn_type_add_param_number(pool, resize, "Height", 600.0f, 1.0f, 20000.0f, 1.0f);

   RN_Id crop = im_pool_add_filter(pool, "Crop", NULL, "Size", im_crop_action);
   rn_type_add_param_number(pool, crop, "Width",  400.0f, 1.0f, 20000.0f, 1.0f);
   rn_type_add_param_number(pool, crop, "Height", 300.0f, 1.0f, 20000.0f, 1.0f);
   im_type_add_position    (pool, crop, IM_POSITION_CENTER);

   RN_Id rotate = im_pool_add_filter(pool, "Rotate", NULL, "Size", im_rotate_action);
   rn_type_add_param_number(pool, rotate, "Angle", 90.0f, -180.0f, 180.0f, 1.0f);

   RN_Id flip = im_pool_add_filter(pool, "Flip", NULL, "Size", im_flip_action);
   rn_type_add_param_select(pool, flip, "Direction", im_flip_modes, IM_COUNT(im_flip_modes), IM_FLIP_HORIZONTAL);
   // >>>

   // color <<<
   RN_Id brightness = im_pool_add_filter(pool, "Brightness", "Brightness/Contrast", "Color", im_brightness_action);
   rn_type_add_param_number(pool, brightness, "Brightness", 0.0f, -100.0f, 100.0f, 1.0f);
   rn_type_add_param_number(pool, brightness, "Contrast",   0.0f, -100.0f, 100.0f, 1.0f);

   RN_Id modulate = im_pool_add_filter(pool, "Modulate", NULL, "Color", im_modulate_action);
   rn_type_add_param_number(pool, modulate, "Brightness", 100.0f, 0.0f, 200.0f, 1.0f); // percent
   rn_type_add_param_number(pool, modulate, "Saturation", 100.0f, 0.0f, 200.0f, 1.0f);
   rn_type_add_param_number(pool, modulate, "Hue", 0.0f, -180.0f, 180.0f, 1.0f);       // degrees

   (void)im_pool_add_filter(pool, "Grayscale", NULL, "Color", im_grayscale_action);
   (void)im_pool_add_filter(pool, "Invert",    NULL, "Color", im_invert_action);
   // >>>

   // filter <<<
   RN_Id blur = im_pool_add_filter(pool, "Blur", NULL, "Filter", im_blur_action);
   rn_type_add_param_number(pool, blur, "Radius", 5.0f, 0.0f, 100.0f, 1.0f);

   RN_Id sharpen = im_pool_add_filter(pool, "Sharpen", NULL, "Filter", im_sharpen_action);
   rn_type_add_param_number(pool, sharpen, "Radius", 1.0f, 0.0f, 20.0f, 0.1f);
   rn_type_add_param_number(pool, sharpen, "Amount", 1.0f, 0.0f, 10.0f, 0.1f);
   // >>>

   // combine and draw <<<
   RN_Id composite = rn_pool_add_type(pool, "Composite", NULL, "Combine");
   rn_type_add_pin         (pool, composite, "Background", RN_PIN_INPUT,  RN_PIN_IMAGE);
   rn_type_add_pin         (pool, composite, "Image",      RN_PIN_OUTPUT, RN_PIN_IMAGE);
   rn_type_add_pin         (pool, composite, "Foreground", RN_PIN_INPUT,  RN_PIN_IMAGE);
   rn_type_add_param_select(pool, composite, "Blend", im_blends, IM_COUNT(im_blends), 0);
   rn_type_add_param_number(pool, composite, "Opacity", 100.0f, 0.0f, 100.0f, 1.0f);
   im_type_add_position    (pool, composite, IM_POSITION_CENTER);
   rn_type_set_action      (pool, composite, im_composite_action, NULL);

   RN_Id text = im_pool_add_filter(pool, "Text", "Draw Text", "Draw", im_text_action);
   rn_type_add_param_text  (pool, text, "Text", "Text");
   rn_type_add_param_text  (pool, text, "Font", im_font_get_default());
   rn_type_add_param_number(pool, text, "Size", 48.0f, 1.0f, 2000.0f, 1.0f);
   rn_type_add_param_text  (pool, text, "Color", "black");
   im_type_add_position    (pool, text, IM_POSITION_CENTER);
   // >>>
} // >>>
// >>>

// vim: fdm=marker fmr=<<<,>>>
