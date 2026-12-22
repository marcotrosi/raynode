#include "ffmpeg.h"
#include "raynode_command.h"
#include "raynode.h"
#include "raylib.h"

#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// How the order of the arguments works <<<
//
//    ffmpeg  -ss 5 -t 10 -i in.mp4   -vf crop=640:360,scale=320:180   -c:v libx264 -crf 23   out.mp4
//            |--- input options ---| |---------- filters ----------|  |- output options -|
//
// 1. An option belongs to the next file. Before -i it changes how the input is read, after the last
//    input it changes how the output is written. So -ss before -i jumps to this time in the input,
//    the same -ss after it reads everything from the beginning and throws the first part away.
// 2. It doesn't matter if -vf or -c:v comes first, they all belong to the same output.
// 3. Filters work from left to right, every filter gets the result of the one before it.
//    This is the order of the nodes.
// 4. -vf and -af are for one input. With more inputs all filters are in -filter_complex, as chains that
//    are connected with names in brackets: [0:v] is the video of the first input, others can be chosen.
//
// That's why the links can't contain a list of arguments like the ones for ImageMagick. They contain a
// description, and the last node writes everything at the right place.
// >>>

// private structs <<<
typedef struct
{
   char  *file;
   float  start;    // seconds
   float  duration; // seconds, 0 = until the end
} FF_Input;

// where a filter gets its pictures or its sound from
typedef struct
{
   bool is_chain;   // otherwise it is an input
   int  index;
} FF_Source;

// filters that are connected with commas
typedef struct
{
   bool       is_audio;
   FF_Source  sources[2];
   int        source_count;
   char      *filters;
} FF_Chain;

typedef struct
{
   FF_Input  *inputs;
   int        input_count;
   FF_Chain  *chains;       // a chain can only use chains that come before it
   int        chain_count;

   FF_Source  video;        // the result up to this point
   FF_Source  audio;
   bool       has_audio;
} FF_Video;
// >>>

// private prototypes <<<
static FF_Video *      ff_video_new(void);
static FF_Video *      ff_video_copy(const FF_Video *video);
static void            ff_video_free(void *value);
static void            ff_video_add_input(FF_Video *video, const char *file, float start, float duration);
static FF_Source       ff_video_add_chain(FF_Video *video, bool is_audio, const FF_Source *sources, int source_count, const char *filters);
static void            ff_video_add_filter(FF_Video *video, bool is_audio, const char *filter);
static void            ff_video_add_video(FF_Video *video, const FF_Video *other, FF_Source *other_video, FF_Source *other_audio);
static void            ff_video_write_args(const FF_Video *video, CMD_Args *args);
static char *          ff_video_write_chains(const FF_Video *video, char (*names)[16]);

static FF_Video *      ff_run_copy_input(RN_Run *run, const char *name);
static bool            ff_run_set_error(RN_Run *run, const RN_CommandResult *result);
static void            ff_run_get_position(RN_Run *run, const char *outer_w, const char *inner_w, const char *outer_h, const char *inner_h, char *x, char *y, int size);
static void            ff_position_write(int side, const char *outer, const char *inner, float offset, char *text, int size);
static char *          ff_file_new_part(const char *file);
static RN_Id           ff_pool_add_filter(RN_Pool *pool, const char *name, const char *label, RN_Action action);
static void            ff_type_add_position(RN_Pool *pool, RN_Id type_id, int position);
// >>>

// items <<<
#define FF_COUNT(items) ((int)(sizeof(items) / sizeof((items)[0])))

// 10 seconds of a test picture with a running clock and a tone, part of FFmpeg
#define FF_TEST_FILE   "test:"
#define FF_TEST_SOURCE "testsrc2=s=1280x720:d=10[out0];sine=d=10[out1]"

static const char *ff_positions[]   = {"Top Left", "Top", "Top Right", "Left", "Center", "Right", "Bottom Left", "Bottom", "Bottom Right"};
static const char *ff_scale_modes[] = {"Fit", "Fill", "Stretch"};
static const char *ff_audios[]      = {"Background", "Foreground", "Mix", "None"};
static const char *ff_lengths[]     = {"Longest", "Shortest", "Background"};
static const char *ff_codecs[]      = {"H.264", "H.265", "Copy", "Auto"};

enum { FF_POSITION_TOP_LEFT = 0, FF_POSITION_CENTER = 4, FF_POSITION_BOTTOM_RIGHT = 8 };
enum { FF_SCALE_FIT, FF_SCALE_FILL, FF_SCALE_STRETCH };
enum { FF_AUDIO_BACKGROUND, FF_AUDIO_FOREGROUND, FF_AUDIO_MIX, FF_AUDIO_NONE };
enum { FF_LENGTH_LONGEST, FF_LENGTH_SHORTEST, FF_LENGTH_BACKGROUND };
enum { FF_CODEC_H264, FF_CODEC_H265, FF_CODEC_COPY, FF_CODEC_AUTO };
// >>>

// videos <<<
static FF_Video * ff_video_new(void) // <<<
{
   return calloc(1, sizeof(FF_Video));
} // >>>

static FF_Video * ff_video_copy(const FF_Video *video) // <<<
{
   FF_Video *copy = ff_video_new();
   ff_video_add_video(copy, video, &copy->video, &copy->audio);
   copy->has_audio = video->has_audio;
   return copy;
} // >>>

static void ff_video_free(void *value) // <<<
{
   FF_Video *video = value;
   for (int i = 0; i < video->input_count; i++)
   {
      free(video->inputs[i].file);
   }
   for (int i = 0; i < video->chain_count; i++)
   {
      free(video->chains[i].filters);
   }
   free(video->inputs);
   free(video->chains);
   free(video);
} // >>>

static void ff_video_add_input(FF_Video *video, const char *file, float start, float duration) // <<<
{
   video->inputs = realloc(video->inputs, sizeof(FF_Input) * (video->input_count + 1));
   video->inputs[video->input_count++] = (FF_Input){ cmd_text_new("%s", file), start, duration };
} // >>>

static FF_Source ff_video_add_chain(FF_Video *video, bool is_audio, const FF_Source *sources, int source_count, const char *filters) // <<<
{
   video->chains = realloc(video->chains, sizeof(FF_Chain) * (video->chain_count + 1));

   FF_Chain *chain = &video->chains[video->chain_count];
   *chain = (FF_Chain){ .is_audio = is_audio, .source_count = source_count, .filters = cmd_text_new("%s", filters) };
   for (int i = 0; i < source_count; i++)
   {
      chain->sources[i] = sources[i];
   }
   return (FF_Source){ true, video->chain_count++ };
} // >>>

static void ff_video_add_filter(FF_Video *video, bool is_audio, const char *filter) // <<<
{
   FF_Source *source = is_audio ? &video->audio : &video->video;

   if (is_audio && !video->has_audio) return;

   if (source->is_chain)
   {
      // works with the result of the filters that are already there
      FF_Chain *chain   = &video->chains[source->index];
      char     *filters = cmd_text_new("%s,%s", chain->filters, filter);
      free(chain->filters);
      chain->filters = filters;
   }
   else
   {
      *source = ff_video_add_chain(video, is_audio, source, 1, filter);
   }
} // >>>

static void ff_video_add_video(FF_Video *video, const FF_Video *other, FF_Source *other_video, FF_Source *other_audio) // <<<
{
   // adds all inputs and chains of the other one, its numbers change because they come after the existing ones
   int first_input = video->input_count;
   int first_chain = video->chain_count;

   for (int i = 0; i < other->input_count; i++)
   {
      ff_video_add_input(video, other->inputs[i].file, other->inputs[i].start, other->inputs[i].duration);
   }

   for (int i = 0; i < other->chain_count; i++)
   {
      FF_Chain  *chain = &other->chains[i];
      FF_Source  sources[2];
      for (int j = 0; j < chain->source_count; j++)
      {
         sources[j]        = chain->sources[j];
         sources[j].index += sources[j].is_chain ? first_chain : first_input;
      }
      (void)ff_video_add_chain(video, chain->is_audio, sources, chain->source_count, chain->filters);
   }

   *other_video        = other->video;
   *other_audio        = other->audio;
   other_video->index += other_video->is_chain ? first_chain : first_input;
   other_audio->index += other_audio->is_chain ? first_chain : first_input;
} // >>>

static char * ff_video_write_chains(const FF_Video *video, char (*names)[16]) // <<<
{
   // chains that nobody uses are an error for FFmpeg, e.g. the sound that was not chosen in Overlay
   bool *is_needed = calloc(video->chain_count + 1, sizeof(bool));
   if (video->video.is_chain)                     is_needed[video->video.index] = true;
   if (video->audio.is_chain && video->has_audio) is_needed[video->audio.index] = true;
   for (int i = video->chain_count - 1; i >= 0; i--)
   {
      for (int j = 0; is_needed[i] && (j < video->chains[i].source_count); j++)
      {
         FF_Source source = video->chains[i].sources[j];
         if (source.is_chain) is_needed[source.index] = true;
      }
   }

   // every chain gets a name and its own line, FFmpeg ignores the spaces
   char *text        = cmd_text_new("");
   int   video_count = 0;
   int   audio_count = 0;
   for (int i = 0; i < video->chain_count; i++)
   {
      if (!is_needed[i]) continue;

      FF_Chain *chain       = &video->chains[i];
      char      sources[64] = "";
      for (int j = 0; j < chain->source_count; j++)
      {
         FF_Source source = chain->sources[j];
         size_t    length = strlen(sources);
         if (source.is_chain) snprintf(sources + length, sizeof(sources) - length, "[%s]", names[source.index]);
         else                 snprintf(sources + length, sizeof(sources) - length, "[%d:%c]", source.index, chain->is_audio ? 'a' : 'v');
      }
      snprintf(names[i], sizeof(names[i]), "%s%d", chain->is_audio ? "sound" : "video", chain->is_audio ? ++audio_count : ++video_count);

      char *longer = cmd_text_new("%s%s\n      %s%s[%s]", text, (text[0] != 0) ? ";" : "", sources, chain->filters, names[i]);
      free(text);
      text = longer;
   }
   free(is_needed);
   return text;
} // >>>

static void ff_video_write_args(const FF_Video *video, CMD_Args *args) // <<<
{
   // inputs, the options have to be in front of the file they belong to
   for (int i = 0; i < video->input_count; i++)
   {
      FF_Input *input = &video->inputs[i];
      cmd_args_add_break(args);
      if (input->start    > 0.0f) cmd_args_add_option(args, "-ss", TextFormat("%.7g", input->start));
      if (input->duration > 0.0f) cmd_args_add_option(args, "-t",  TextFormat("%.7g", input->duration));

      if (strcmp(input->file, FF_TEST_FILE) == 0)
      {
         cmd_args_add_option(args, "-f", "lavfi");
         cmd_args_add_option(args, "-i", FF_TEST_SOURCE);
      }
      else cmd_args_add_option(args, "-i", input->file);
   }

   if (video->input_count == 1)
   {
      // short form
      if (video->video.is_chain)
      {
         cmd_args_add_break(args);
         cmd_args_add_option(args, "-vf", video->chains[video->video.index].filters);
      }
      if (video->has_audio && video->audio.is_chain)
      {
         cmd_args_add_break(args);
         cmd_args_add_option(args, "-af", video->chains[video->audio.index].filters);
      }
      cmd_args_add_break(args);
      if (!video->has_audio) cmd_args_add(args, "-an");
      return;
   }

   char (*names)[16] = calloc(video->chain_count + 1, sizeof(*names));
   char  *chains     = ff_video_write_chains(video, names);
   cmd_args_add_break(args);
   cmd_args_add_option(args, "-filter_complex", chains);

   // FFmpeg has to know what to take for the output
   cmd_args_add_break(args);
   cmd_args_add_option(args, "-map", video->video.is_chain ? TextFormat("[%s]", names[video->video.index]) : TextFormat("%d:v", video->video.index));
   if (video->has_audio)
   {
      // the question mark means that it is no error if there is no sound
      cmd_args_add_option(args, "-map", video->audio.is_chain ? TextFormat("[%s]", names[video->audio.index]) : TextFormat("%d:a?", video->audio.index));
   }
   cmd_args_add_break(args);
   free(chains);
   free(names);
} // >>>
// >>>

// helpers for actions <<<
static FF_Video * ff_run_copy_input(RN_Run *run, const char *name) // <<<
{
   // inputs must not be changed, so every node continues with a copy
   FF_Video *input = rn_run_get_input(run, name);
   if (!input)
   {
      rn_run_set_error(run, TextFormat("%s is not connected", name));
      return NULL;
   }
   return ff_video_copy(input);
} // >>>

static bool ff_run_set_error(RN_Run *run, const RN_CommandResult *result) // <<<
{
   // FFmpeg writes many lines, find the one that helps
   const char *error  = result->error;
   const char *reason = strstr(error, "Error opening input: ");
   const char *file   = strstr(error, "Error opening input file ");

   if (strstr(error, "matches no streams") && strstr(error, ":a'"))
   {
      return rn_run_set_error(run, "The video has no sound, switch Audio off in Load Video");
   }
   if (reason && file)
   {
      reason += strlen("Error opening input: ");
      file   += strlen("Error opening input file ");
      int file_length = strcspn(file, "\n");
      if ((file_length > 0) && (file[file_length - 1] == '.')) file_length--;
      return rn_run_set_error(run, TextFormat("%.*s: %.*s", file_length, file, (int)strcspn(reason, "\n"), reason));
   }

   // the first line without the part of the program in brackets, e.g. [vf#0:0 @ 0xadcc4c000]
   const char *start = error;
   const char *end   = strstr(error, "] ");
   if ((error[0] == '[') && end && ((int)strcspn(error, "\n") > (int)(end - error))) start = end + 2;
   int length = strcspn(start, "\n");
   return rn_run_set_error(run, (length > 0) ? TextFormat("%.*s", length, start) : "FFmpeg failed");
} // >>>

static void ff_position_write(int side, const char *outer, const char *inner, float offset, char *text, int size) // <<<
{
   // a formula, because the size of the video is not known here
   char sign[32] = "";
   if (offset != 0.0f) snprintf(sign, sizeof(sign), "%+g", (side == 2) ? -offset : offset);

   if      (side == 0) snprintf(text, size, "%g", offset);
   else if (side == 1) snprintf(text, size, "(%s-%s)/2%s", outer, inner, sign);
   else                snprintf(text, size, "%s-%s%s", outer, inner, sign);
} // >>>

static void ff_run_get_position(RN_Run *run, const char *outer_w, const char *inner_w, const char *outer_h, const char *inner_h, char *x, char *y, int size) // <<<
{
   int position = rn_run_get_select(run, "Position");
   ff_position_write(position % 3, outer_w, inner_w, rn_run_get_number(run, "X"), x, size);
   ff_position_write(position / 3, outer_h, inner_h, rn_run_get_number(run, "Y"), y, size);
} // >>>

static char * ff_file_new_part(const char *file) // <<<
{
   // movie.mp4 -> movie.part.mp4, FFmpeg needs the extension to choose the format
   const char *extension = GetFileExtension(file);
   int         length    = strlen(file) - (extension ? strlen(extension) : 0);
   return cmd_text_new("%.*s.part%s", length, file, extension ? extension : "");
} // >>>
// >>>

// actions: input/output <<<
static bool ff_load_action(RN_Run *run) // <<<
{
   const char *file = rn_run_get_text(run, "File");
   if (file[0] == 0) return rn_run_set_error(run, "File is empty");

   FF_Video *video  = ff_video_new();
   video->has_audio = rn_run_get_bool(run, "Audio");
   ff_video_add_input(video, file, 0.0f, 0.0f); // video and audio are 0 = this input
   return rn_run_set_output(run, "Video", video);
} // >>>

static CMD_Args * ff_save_new_args(RN_Run *run, const char *file) // <<<
{
   FF_Video *video = ff_run_copy_input(run, "Video");
   if (!video) return NULL;

   int         codec       = rn_run_get_select(run, "Codec");
   bool        has_filters = video->video.is_chain || (video->has_audio && video->audio.is_chain);
   const char *error       = NULL;
   if (file[0] == 0)                                error = "File is empty";
   else if ((codec == FF_CODEC_COPY) && has_filters) error = "Copy doesn't decode the video, so only one Trim directly after Load Video is possible";

   if (error)
   {
      rn_run_set_error(run, error);
      ff_video_free(video);
      return NULL;
   }

   CMD_Args *args = cmd_args_new();
   ff_video_write_args(video, args);
   ff_video_free(video);

   // output options
   switch (codec)
   {
      case FF_CODEC_H264:
      case FF_CODEC_H265:
         cmd_args_add_option(args, "-c:v", (codec == FF_CODEC_H264) ? "libx264" : "libx265");
         cmd_args_add_option(args, "-crf", TextFormat("%g", rn_run_get_number(run, "CRF")));
         cmd_args_add_option(args, "-pix_fmt", "yuv420p"); // many players can't show anything else
         if (codec == FF_CODEC_H265) cmd_args_add_option(args, "-tag:v", "hvc1"); // for QuickTime
         break;

      case FF_CODEC_COPY:
         cmd_args_add_option(args, "-c", "copy");
         break;

      default: // FFmpeg chooses something that fits to the extension of the file
         break;
   }

   cmd_args_add_break(args);
   cmd_args_add(args, TextFormat("%s%s", (file[0] == '-') ? "./" : "", file));
   return args;
} // >>>

static bool ff_save_done(RN_Run *run, const RN_CommandResult *result, void *userdata) // <<<
{
   char *file  = userdata;
   char *part  = ff_file_new_part(file);
   bool  is_ok = result->is_ok;

   if (!is_ok)
   {
      remove(part);
      ff_run_set_error(run, result);
   }
   else
   {
#if defined(_WIN32)
      remove(file); // rename doesn't replace files there
#endif
      if (rename(part, file) != 0) is_ok = rn_run_set_error(run, "Can't write the file");
   }
   free(part);
   free(file);
   return is_ok;
} // >>>

static bool ff_save_action(RN_Run *run) // <<<
{
   const char *file = rn_run_get_text(run, "File");
   char       *part = (file[0] != 0) ? ff_file_new_part(file) : cmd_text_new("");
   CMD_Args   *save = ff_save_new_args(run, part);
   free(part);
   if (!save) return false;

   // only errors and don't ask if the file can be replaced, that's not interesting for the text in the node
   CMD_Args *args = cmd_args_new();
   cmd_args_add(args, "-hide_banner");
   cmd_args_add_option(args, "-loglevel", "error");
   cmd_args_add(args, "-y");
   cmd_args_add_args(args, save);
   cmd_args_free(save);
   return cmd_args_start(run, "ffmpeg", args, ff_save_done, cmd_text_new("%s", file));
} // >>>

static bool ff_save_preview(RN_Run *run) // <<<
{
   CMD_Args *args = ff_save_new_args(run, rn_run_get_text(run, "File"));
   if (!args) return false;

   char *text  = cmd_args_to_text(args, "ffmpeg");
   bool  is_ok = rn_run_set_text(run, "Command", text);
   free(text);
   cmd_args_free(args);
   return is_ok;
} // >>>

static bool ff_view_done(RN_Run *run, const RN_CommandResult *result, void *userdata) // <<<
{
   (void)userdata;
   if (!result->is_ok)    return ff_run_set_error(run, result);
   if (result->size == 0) return rn_run_set_error(run, "There is no frame at this time, the video is shorter");

   Image preview = LoadImageFromMemory(".png", result->output, result->size);
   if (!preview.data) return rn_run_set_error(run, "Can't read the result of FFmpeg");
   return rn_run_set_image(run, "Preview", preview);
} // >>>

static bool ff_view_action(RN_Run *run) // <<<
{
   FF_Video *video = ff_run_copy_input(run, "Video");
   if (!video) return false;

   float     time  = rn_run_get_number(run, "Time");
   FF_Input *input = &video->inputs[0];
   video->has_audio = false;

   if (!video->video.is_chain && (input->duration == 0.0f))
   {
      // no filters that change the time, so it can jump there, which is much faster in long videos
      input->start += time;
      time          = 0.0f;
   }
   ff_video_add_filter(video, false, "scale=800:800:force_original_aspect_ratio=decrease");

   CMD_Args *args = cmd_args_new();
   cmd_args_add(args, "-hide_banner");
   cmd_args_add_option(args, "-loglevel", "error");
   ff_video_write_args(video, args);
   ff_video_free(video);

   // written to stdout instead of a file
   if (time > 0.0f) cmd_args_add_option(args, "-ss", TextFormat("%.7g", time));
   cmd_args_add_option(args, "-frames:v", "1");
   cmd_args_add_option(args, "-c:v", "png");
   cmd_args_add_option(args, "-f", "image2pipe");
   cmd_args_add(args, "-");
   return cmd_args_start(run, "ffmpeg", args, ff_view_done, NULL);
} // >>>
// >>>

// actions: time and sound <<<
static bool ff_trim_action(RN_Run *run) // <<<
{
   FF_Video *video = ff_run_copy_input(run, "Video");
   if (!video) return false;

   float     start    = rn_run_get_number(run, "Start");
   float     duration = rn_run_get_number(run, "Duration");
   FF_Input *input    = &video->inputs[0];
   bool      is_first = (video->input_count == 1) && (video->chain_count == 0) && (input->start == 0.0f) && (input->duration == 0.0f);

   if (is_first)
   {
      // nothing happened before, so only the needed part of the file has to be read
      input->start    = start;
      input->duration = duration;
   }
   else if ((start > 0.0f) || (duration > 0.0f))
   {
      // the times belong to the result of the nodes before, setpts lets the clock start at 0 again
      char range[96];
      snprintf(range, sizeof(range), "trim=start=%.7g", start);
      if (duration > 0.0f) snprintf(range + strlen(range), sizeof(range) - strlen(range), ":duration=%.7g", duration);

      ff_video_add_filter(video, false, TextFormat("%s,setpts=PTS-STARTPTS", range));
      ff_video_add_filter(video, true,  TextFormat("a%s,asetpts=PTS-STARTPTS", range));
   }
   return rn_run_set_output(run, "Video", video);
} // >>>

static bool ff_speed_action(RN_Run *run) // <<<
{
   FF_Video *video = ff_run_copy_input(run, "Video");
   if (!video) return false;

   float speed = rn_run_get_number(run, "Speed");
   if (speed != 1.0f)
   {
      ff_video_add_filter(video, false, TextFormat("setpts=PTS/%g", speed));

      // one atempo can be 0.5 to 2 without skipping sound
      float rest = speed;
      for (; rest > 2.0f; rest /= 2.0f) ff_video_add_filter(video, true, "atempo=2");
      for (; rest < 0.5f; rest *= 2.0f) ff_video_add_filter(video, true, "atempo=0.5");
      ff_video_add_filter(video, true, TextFormat("atempo=%g", rest));
   }
   return rn_run_set_output(run, "Video", video);
} // >>>

static bool ff_volume_action(RN_Run *run) // <<<
{
   FF_Video *video = ff_run_copy_input(run, "Video");
   if (!video) return false;

   ff_video_add_filter(video, true, TextFormat("volume=%g", rn_run_get_number(run, "Percent") / 100.0f));
   return rn_run_set_output(run, "Video", video);
} // >>>
// >>>

// actions: picture <<<
static bool ff_scale_action(RN_Run *run) // <<<
{
   FF_Video *video = ff_run_copy_input(run, "Video");
   if (!video) return false;

   const char *size = TextFormat("%g:%g", rn_run_get_number(run, "Width"), rn_run_get_number(run, "Height"));
   switch (rn_run_get_select(run, "Mode"))
   {
      case FF_SCALE_FIT: // keeps the aspect ratio, most codecs need an even size
         ff_video_add_filter(video, false, TextFormat("scale=%s:force_original_aspect_ratio=decrease:force_divisible_by=2", size));
         break;

      case FF_SCALE_FILL: // keeps the aspect ratio, cuts off what is too much
         ff_video_add_filter(video, false, TextFormat("scale=%s:force_original_aspect_ratio=increase,crop=%s", size, size));
         break;

      case FF_SCALE_STRETCH: // without setsar a player would undo it
         ff_video_add_filter(video, false, TextFormat("scale=%s,setsar=1", size));
         break;
   }
   return rn_run_set_output(run, "Video", video);
} // >>>

static bool ff_crop_action(RN_Run *run) // <<<
{
   FF_Video *video = ff_run_copy_input(run, "Video");
   if (!video) return false;

   char x[64], y[64];
   ff_run_get_position(run, "iw", "ow", "ih", "oh", x, y, sizeof(x));
   ff_video_add_filter(video, false, TextFormat("crop=%g:%g:%s:%s", rn_run_get_number(run, "Width"), rn_run_get_number(run, "Height"), x, y));
   return rn_run_set_output(run, "Video", video);
} // >>>

static bool ff_overlay_action(RN_Run *run) // <<<
{
   FF_Video *video = ff_run_copy_input(run, "Background");
   if (!video) return false;

   FF_Video *foreground = rn_run_get_input(run, "Foreground");
   if (!foreground)
   {
      ff_video_free(video);
      return rn_run_set_error(run, "Foreground is not connected");
   }

   // the inputs of the foreground come after the ones of the background
   FF_Source videos[2] = { video->video };
   FF_Source audios[2] = { video->audio };
   ff_video_add_video(video, foreground, &videos[1], &audios[1]);

   int length = rn_run_get_select(run, "Length");
   if (length == FF_LENGTH_BACKGROUND)
   {
      // repeat the last picture of the foreground forever, then the background is always the shorter one
      videos[1] = ff_video_add_chain(video, false, &videos[1], 1, "tpad=stop=-1:stop_mode=clone");
   }

   char x[64], y[64];
   ff_run_get_position(run, "W", "w", "H", "h", x, y, sizeof(x));
   video->video = ff_video_add_chain(video, false, videos, 2, TextFormat("overlay=%s:%s%s", x, y, (length == FF_LENGTH_LONGEST) ? "" : ":shortest=1"));

   // sound
   bool has_background = video->has_audio;
   bool has_foreground = foreground->has_audio;
   int  audio          = rn_run_get_select(run, "Audio");
   if ((audio == FF_AUDIO_MIX) && !(has_background && has_foreground))
   {
      audio = has_foreground ? FF_AUDIO_FOREGROUND : FF_AUDIO_BACKGROUND; // nothing to mix
   }

   switch (audio)
   {
      case FF_AUDIO_BACKGROUND:
         break;

      case FF_AUDIO_FOREGROUND:
         video->audio     = audios[1];
         video->has_audio = has_foreground;
         break;

      case FF_AUDIO_MIX:
         video->audio = ff_video_add_chain(video, true, audios, 2, TextFormat("amix=inputs=2:normalize=0:duration=%s", (length == FF_LENGTH_LONGEST) ? "longest" : (length == FF_LENGTH_SHORTEST) ? "shortest" : "first"));
         break;

      default:
         video->has_audio = false;
         break;
   }
   return rn_run_set_output(run, "Video", video);
} // >>>
// >>>

// types <<<
static RN_Id ff_pool_add_filter(RN_Pool *pool, const char *name, const char *label, RN_Action action) // <<<
{
   // one video in, one video out
   RN_Id type_id = rn_pool_add_type(pool, name, label, "Video");
   rn_type_add_pin   (pool, type_id, "Video", RN_PIN_DIR_INPUT,  RN_PIN_VIDEO);
   rn_type_add_pin   (pool, type_id, "Video", RN_PIN_DIR_OUTPUT, RN_PIN_VIDEO);
   rn_type_set_action(pool, type_id, action, NULL);
   return type_id;
} // >>>

static void ff_type_add_position(RN_Pool *pool, RN_Id type_id, int position) // <<<
{
   // the offset goes from the chosen side to the inside
   rn_type_add_param_select(pool, type_id, "Position", ff_positions, FF_COUNT(ff_positions), position);
   rn_type_add_param_number(pool, type_id, "X", 0.0f, -10000.0f, 10000.0f, 1.0f);
   rn_type_add_param_number(pool, type_id, "Y", 0.0f, -10000.0f, 10000.0f, 1.0f);
} // >>>

void ff_pool_add_types(RN_Pool *pool) // <<<
{
   rn_pool_set_free_value(pool, RN_PIN_VIDEO, ff_video_free);

   // input/output <<<
   RN_Id load = rn_pool_add_type(pool, "LoadVideo", "Load Video", "Video");
   rn_type_add_pin         (pool, load, "Video", RN_PIN_DIR_OUTPUT, RN_PIN_VIDEO);
   rn_type_add_param_text  (pool, load, "File", FF_TEST_FILE);
   rn_type_add_param_bool  (pool, load, "Audio", true);
   rn_type_set_action      (pool, load, ff_load_action, NULL);

   RN_Id save = rn_pool_add_type(pool, "SaveVideo", "Save Video", "Video");
   rn_type_add_pin         (pool, save, "Video", RN_PIN_DIR_INPUT, RN_PIN_VIDEO);
   rn_type_add_param_text  (pool, save, "File", "out/output.mp4");
   rn_type_add_param_select(pool, save, "Codec", ff_codecs, FF_COUNT(ff_codecs), FF_CODEC_H264);
   rn_type_add_param_number(pool, save, "CRF", 23.0f, 0.0f, 51.0f, 1.0f); // quality, lower is better and bigger
   rn_type_add_display_text(pool, save, "Command", 380.0f, 11);
   rn_type_set_action      (pool, save, ff_save_action, NULL);
   rn_type_set_preview     (pool, save, "Command", ff_save_preview);

   RN_Id view = rn_pool_add_type(pool, "ViewFrame", "View Frame", "Video");
   rn_type_add_pin          (pool, view, "Video", RN_PIN_DIR_INPUT, RN_PIN_VIDEO);
   rn_type_add_param_number (pool, view, "Time", 0.0f, 0.0f, 36000.0f, 0.1f); // seconds
   rn_type_add_display_image(pool, view, "Preview", 240.0f, 6);
   rn_type_set_action       (pool, view, ff_view_action, NULL);
   // >>>

   // time and sound <<<
   RN_Id trim = ff_pool_add_filter(pool, "Trim", NULL, ff_trim_action);
   rn_type_add_param_number(pool, trim, "Start",    0.0f, 0.0f, 36000.0f, 0.1f); // seconds
   rn_type_add_param_number(pool, trim, "Duration", 0.0f, 0.0f, 36000.0f, 0.1f); // 0 = until the end

   RN_Id speed = ff_pool_add_filter(pool, "Speed", NULL, ff_speed_action);
   rn_type_add_param_number(pool, speed, "Speed", 2.0f, 0.1f, 20.0f, 0.1f);

   RN_Id volume = ff_pool_add_filter(pool, "Volume", NULL, ff_volume_action);
   rn_type_add_param_number(pool, volume, "Percent", 100.0f, 0.0f, 400.0f, 1.0f);
   // >>>

   // picture <<<
   RN_Id scale = ff_pool_add_filter(pool, "Scale", NULL, ff_scale_action);
   rn_type_add_param_select(pool, scale, "Mode", ff_scale_modes, FF_COUNT(ff_scale_modes), FF_SCALE_FIT);
   rn_type_add_param_number(pool, scale, "Width",  1280.0f, 2.0f, 16000.0f, 2.0f);
   rn_type_add_param_number(pool, scale, "Height",  720.0f, 2.0f, 16000.0f, 2.0f);

   RN_Id crop = ff_pool_add_filter(pool, "CropVideo", "Crop Video", ff_crop_action);
   rn_type_add_param_number(pool, crop, "Width",  640.0f, 2.0f, 16000.0f, 2.0f);
   rn_type_add_param_number(pool, crop, "Height", 360.0f, 2.0f, 16000.0f, 2.0f);
   ff_type_add_position    (pool, crop, FF_POSITION_CENTER);

   RN_Id overlay = rn_pool_add_type(pool, "Overlay", NULL, "Video");
   rn_type_add_pin         (pool, overlay, "Background", RN_PIN_DIR_INPUT,  RN_PIN_VIDEO);
   rn_type_add_pin         (pool, overlay, "Video",      RN_PIN_DIR_OUTPUT, RN_PIN_VIDEO);
   rn_type_add_pin         (pool, overlay, "Foreground", RN_PIN_DIR_INPUT,  RN_PIN_VIDEO); // can also be an image
   ff_type_add_position    (pool, overlay, FF_POSITION_BOTTOM_RIGHT);
   rn_type_add_param_select(pool, overlay, "Length", ff_lengths, FF_COUNT(ff_lengths), FF_LENGTH_LONGEST);
   rn_type_add_param_select(pool, overlay, "Audio",  ff_audios,  FF_COUNT(ff_audios),  FF_AUDIO_BACKGROUND);
   rn_type_set_action      (pool, overlay, ff_overlay_action, NULL);
   // >>>
} // >>>
// >>>

// vim: fdm=marker fmr=<<<,>>>
