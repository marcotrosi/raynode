// Test program for raynode itself: nodes, layout, view, parameters, shortcuts, running and errors
// The nodes only calculate with numbers and texts, so no other program has to be installed

#include "raynode_app.h"
#include "raylib.h"
#include "raynode.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Values <<<
// a link contains a pointer to a float or to a text, both are freed with free
static bool set_number(RN_Run *run, const char *name, float number)
{
   float *value = malloc(sizeof(float));
   *value = number;
   return rn_run_set_output(run, name, value);
}

static bool set_text(RN_Run *run, const char *name, const char *text)
{
   char *value = malloc(strlen(text) + 1);
   strcpy(value, text);
   return rn_run_set_output(run, name, value);
}
// >>>

// Actions <<<
static bool number_action(RN_Run *run)
{
   return set_number(run, "Number", rn_run_get_number(run, "Value"));
}

static bool math_action(RN_Run *run)
{
   float *a = rn_run_get_input(run, "A");
   float *b = rn_run_get_input(run, "B");
   if (!a) return rn_run_set_error(run, "A is not connected");
   if (!b) return rn_run_set_error(run, "B is not connected");

   switch (rn_run_get_select(run, "Operation"))
   {
      case 0:  return set_number(run, "Number", *a + *b);
      case 1:  return set_number(run, "Number", *a - *b);
      case 2:  return set_number(run, "Number", *a * *b);
      default: return (*b == 0.0f) ? rn_run_set_error(run, "Division by zero") : set_number(run, "Number", *a / *b);
   }
}

static bool text_action(RN_Run *run)
{
   return set_text(run, "Text", rn_run_get_text(run, "Value"));
}

static bool repeat_action(RN_Run *run)
{
   char  *text  = rn_run_get_input(run, "Text");
   float *count = rn_run_get_input(run, "Count");
   if (!text)  return rn_run_set_error(run, "Text is not connected");
   if (!count) return rn_run_set_error(run, "Count is not connected");
   if ((*count < 0.0f) || (*count > 100.0f)) return rn_run_set_error(run, "Count has to be between 0 and 100");

   char *result = calloc((strlen(text) * (int)*count) + 1, 1);
   for (int i = 0; i < (int)*count; i++)
   {
      strcat(result, text);
   }
   return rn_run_set_output(run, "Text", result);
}

// shown while the graph is edited, without a run
static bool show_number_preview(RN_Run *run)
{
   float *number = rn_run_get_input(run, "Number");
   return number ? rn_run_set_text(run, "Result", TextFormat("%g", *number)) : rn_run_set_error(run, "Number is not connected");
}

static bool show_text_preview(RN_Run *run)
{
   char *text = rn_run_get_input(run, "Text");
   return text ? rn_run_set_text(run, "Result", text) : rn_run_set_error(run, "Text is not connected");
}

// shown after a run
static bool picture_action(RN_Run *run)
{
   int cells = (int)rn_run_get_number(run, "Cells");
   int size  = 240 / cells;
   return rn_run_set_image(run, "Picture", GenImageChecked(size * cells, size * cells, size, size, RN_HONEY, RN_NAVY));
}

static bool wait_done(RN_Run *run, const RN_CommandResult *result, void *userdata)
{
   (void)userdata;
   if (!result->is_ok) return rn_run_set_error(run, (result->error[0] != 0) ? result->error : "The command failed");
   return rn_run_set_text(run, "Result", (const char *)result->output);
}

// starts a command in the background, to test running, cancelling and errors
static bool wait_action(RN_Run *run)
{
   char        seconds[32];
   const char *script = rn_run_get_bool(run, "Fail") ? "sleep \"$0\"; printf 'This error is on purpose' >&2; exit 1"
                                                     : "sleep \"$0\"; printf 'Waited %s s' \"$0\"";
   snprintf(seconds, sizeof(seconds), "%g", rn_run_get_number(run, "Seconds"));
   return rn_run_start_command(run, (const char *[]){"sh", "-c", script, seconds}, 4, wait_done, NULL);
}
// >>>

static void add_types(RN_Pool *pool)
{
   static const char *operations[] = {"Add", "Subtract", "Multiply", "Divide"};
   static const char *blends[]     = {"Normal", "Multiply", "Screen", "Overlay", "Difference"};

   rn_pool_set_free_value(pool, RN_PIN_NUMBER, free);
   rn_pool_set_free_value(pool, RN_PIN_TEXT,   free);

   // nodes that calculate something <<<
   RN_Id number = rn_pool_add_type(pool, "Number", NULL, "Value");
   rn_type_set_color       (pool, number, RN_COLOR_BLUE);
   rn_type_add_pin         (pool, number, "Number", RN_PIN_DIR_OUTPUT, RN_PIN_NUMBER);
   rn_type_add_param_number(pool, number, "Value", 3.0f, -1000.0f, 1000.0f, 0.5f);
   rn_type_set_action      (pool, number, number_action, NULL);

   RN_Id math = rn_pool_add_type(pool, "Math", NULL, "Value");
   rn_type_set_color       (pool, math, RN_COLOR_BLUE);
   rn_type_add_pin         (pool, math, "A",      RN_PIN_DIR_INPUT,  RN_PIN_NUMBER);
   rn_type_add_pin         (pool, math, "Number", RN_PIN_DIR_OUTPUT, RN_PIN_NUMBER);
   rn_type_add_pin         (pool, math, "B",      RN_PIN_DIR_INPUT,  RN_PIN_NUMBER);
   rn_type_add_param_select(pool, math, "Operation", operations, 4, 0);
   rn_type_set_action      (pool, math, math_action, NULL);

   RN_Id text = rn_pool_add_type(pool, "Text", NULL, "Value");
   rn_type_set_color       (pool, text, RN_COLOR_BLUE);
   rn_type_add_pin         (pool, text, "Text", RN_PIN_DIR_OUTPUT, RN_PIN_TEXT);
   rn_type_add_param_text  (pool, text, "Value", "Hello ");
   rn_type_set_action      (pool, text, text_action, NULL);

   RN_Id repeat = rn_pool_add_type(pool, "Repeat", "Repeat Text", "Value");
   rn_type_set_color       (pool, repeat, RN_COLOR_BLUE);
   rn_type_add_pin         (pool, repeat, "Text",  RN_PIN_DIR_INPUT,  RN_PIN_TEXT);
   rn_type_add_pin         (pool, repeat, "Text",  RN_PIN_DIR_OUTPUT, RN_PIN_TEXT);
   rn_type_add_pin         (pool, repeat, "Count", RN_PIN_DIR_INPUT,  RN_PIN_NUMBER);
   rn_type_set_action      (pool, repeat, repeat_action, NULL);
   // >>>

   // nodes that show something <<<
   RN_Id show_number = rn_pool_add_type(pool, "ShowNumber", "Show Number", "Show");
   rn_type_set_color         (pool, show_number, RN_COLOR_GREEN);
   rn_type_add_pin          (pool, show_number, "Number", RN_PIN_DIR_INPUT, RN_PIN_NUMBER);
   rn_type_add_display_text (pool, show_number, "Result", 140.0f, 1);
   rn_type_set_preview      (pool, show_number, "Result", show_number_preview);

   RN_Id show_text = rn_pool_add_type(pool, "ShowText", "Show Text", "Show");
   rn_type_set_color         (pool, show_text, RN_COLOR_GREEN);
   rn_type_add_pin          (pool, show_text, "Text", RN_PIN_DIR_INPUT, RN_PIN_TEXT);
   rn_type_add_display_text (pool, show_text, "Result", 200.0f, 4);
   rn_type_set_preview      (pool, show_text, "Result", show_text_preview);

   RN_Id picture = rn_pool_add_type(pool, "Picture", NULL, "Show");
   rn_type_set_color         (pool, picture, RN_COLOR_GREEN);
   rn_type_add_param_number (pool, picture, "Cells", 8.0f, 1.0f, 40.0f, 1.0f);
   rn_type_add_display_image(pool, picture, "Picture", 160.0f, 6);
   rn_type_set_action       (pool, picture, picture_action, NULL);

   RN_Id wait = rn_pool_add_type(pool, "Wait", NULL, "Show");
   rn_type_set_color         (pool, wait, RN_COLOR_ORANGE);
   rn_type_add_param_number (pool, wait, "Seconds", 3.0f, 0.0f, 60.0f, 0.5f);
   rn_type_add_param_bool   (pool, wait, "Fail", false);
   rn_type_add_display_text (pool, wait, "Result", 160.0f, 1);
   rn_type_set_action       (pool, wait, wait_action, NULL);
   // >>>

   // nodes that can't do anything, only for the layout <<<
   RN_PinType mask = rn_pool_add_pin_type(pool, "mask", RN_COLOR_PINK);

   RN_Id types = rn_pool_add_type(pool, "Types", "Pin Types", "Layout");
   rn_type_add_pin         (pool, types, "Any",    RN_PIN_DIR_INPUT, RN_PIN_ANY);
   rn_type_add_pin         (pool, types, "Image",  RN_PIN_DIR_INPUT, RN_PIN_IMAGE);
   rn_type_add_pin         (pool, types, "Audio",  RN_PIN_DIR_INPUT, RN_PIN_AUDIO);
   rn_type_add_pin         (pool, types, "Video",  RN_PIN_DIR_INPUT, RN_PIN_VIDEO);
   rn_type_add_pin         (pool, types, "Text",   RN_PIN_DIR_INPUT, RN_PIN_TEXT);
   rn_type_add_pin         (pool, types, "Number", RN_PIN_DIR_INPUT, RN_PIN_NUMBER);
   rn_type_add_pin         (pool, types, "Mask",   RN_PIN_DIR_INPUT, mask);

   RN_Id mix = rn_pool_add_type(pool, "Mix", NULL, "Layout");
   rn_type_add_pin         (pool, mix, "Background Video", RN_PIN_DIR_INPUT,  RN_PIN_VIDEO);
   rn_type_add_pin         (pool, mix, "Combined Result",  RN_PIN_DIR_OUTPUT, RN_PIN_VIDEO);
   rn_type_add_param_number(pool, mix, "Opacity", 0.5f, 0.0f, 1.0f, 0.01f);
   rn_type_add_param_number(pool, mix, "Pan", -30.0f, -100.0f, 100.0f, 1.0f);
   rn_type_add_param_bool  (pool, mix, "Mute", true);
   rn_type_add_param_select(pool, mix, "Blend", blends, 5, 1);
   rn_type_add_param_text  (pool, mix, "Note", "a text that is too long for the box");
   rn_type_add_pin         (pool, mix, "Mask", RN_PIN_DIR_INPUT, mask); // a pin below the parameters

   (void)rn_pool_add_type(pool, "Empty", NULL, "Layout");
   // >>>

   // all header colors, each with a pin of the same color <<<
   static const char *colors[RN_COLOR_COUNT] = {"Default", "Gray", "Red", "Orange", "Yellow", "Green", "Teal", "Blue", "Purple", "Pink"};
   for (int i = 0; i < RN_COLOR_COUNT; i++)
   {
      RN_Id color = rn_pool_add_type(pool, colors[i], NULL, "Colors");
      rn_type_set_color(pool, color, i);
      rn_type_add_pin  (pool, color, "Pin", RN_PIN_DIR_INPUT, rn_pool_add_pin_type(pool, colors[i], i));
   }
   // >>>
}

static void add_example(RN_GraphData *gd, RN_Pool *pool)
{
   RN_Id three       = app_add_node(gd, pool, "Number",      40,  60);
   RN_Id two         = app_add_node(gd, pool, "Number",      40, 180);
   RN_Id math        = app_add_node(gd, pool, "Math",       300,  60);
   RN_Id show_number = app_add_node(gd, pool, "ShowNumber", 730,  60);
   RN_Id text        = app_add_node(gd, pool, "Text",        40, 300);
   RN_Id repeat      = app_add_node(gd, pool, "Repeat",     540, 300);
   RN_Id show_text   = app_add_node(gd, pool, "ShowText",   730, 300);
   (void)app_add_node(gd, pool, "Wait",    970,  60);
   (void)app_add_node(gd, pool, "Picture", 970, 300);
   (void)app_add_node(gd, pool, "Types",    40, 530);
   (void)app_add_node(gd, pool, "Mix",     300, 530);
   (void)app_add_node(gd, pool, "Empty",   700, 530);

   rn_param_set_number(gd, rn_node_get_param_id(gd, two, "Value"), 2.0f); // the other one keeps its default

   app_link_nodes(gd, three,  "Number", math,        "A");
   app_link_nodes(gd, two,    "Number", math,        "B");
   app_link_nodes(gd, math,   "Number", show_number, "Number");
   app_link_nodes(gd, math,   "Number", repeat,      "Count");
   app_link_nodes(gd, text,   "Text",   repeat,      "Text");
   app_link_nodes(gd, repeat, "Text",   show_text,   "Text");
}

int main(int argc, char **argv)
{
   App app = { "RAYNODE TEST", add_types, add_example };
   return app_run(&app, argc, argv);
}

// vim: fdm=marker fmr=<<<,>>>
