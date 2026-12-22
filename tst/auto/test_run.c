// runs: order, inputs and outputs, parameters, errors of actions, selected end nodes, displays

#include "raynode.c"
#include "test.h"

static RN_Pool      *pool;
static RN_GraphData *graph;
static char          result[999];   // what the end nodes saw
static int           alive_count;   // values that are not freed yet
static int           action_count;  // actions that were called
static int           wrong_mode;    // what the action of "Wrong" does wrong
static int           display_mode;  // what the action of "Display" does

// prototypes <<<
static void  free_value(void *value);
static char *new_value(const char *text);
static bool  source_action(RN_Run *run);
static bool  middle_action(RN_Run *run);
static bool  pass_action(RN_Run *run);
static bool  end_action(RN_Run *run);
static bool  wrong_action(RN_Run *run);
static bool  display_action(RN_Run *run);
static RN_Id add_type(const char *name);
static RN_Id add_node(RN_Id type_id);
static void  add_link(RN_Id from, RN_Id to, const char *input);
static bool  is_error(const char *text);
static void  add_types(void);
static void  test_errors_and_values(void);
static void  test_wrong_actions(void);
static void  test_selection(void);
static void  test_displays(void);
// >>>

// actions <<<
static void free_value(void *value) // <<<
{
   free(value);
   alive_count--;
} // >>>

static char * new_value(const char *text) // <<<
{
   alive_count++;
   return strdup(text);
} // >>>

static bool source_action(RN_Run *run) // <<<
{
   action_count++;
   return rn_run_set_output(run, "o", new_value(rn_run_get_text(run, "t")));
} // >>>

static bool middle_action(RN_Run *run) // <<<
{
   // (input+input2 number!)
   action_count++;
   char *input  = rn_run_get_input(run, "i");
   char *input2 = rn_run_get_input(run, "j");
   if (!input) return rn_run_set_error(run, "i is not connected");

   CHECK((rn_run_get_userdata(run) == (void *)result) && (rn_run_get_node_id(run) != RN_NO_ID));
   const char *text = TextFormat("(%s%s%s%g%s)", input, input2 ? "+" : "", input2 ? input2 : "", rn_run_get_number(run, "n"), rn_run_get_bool(run, "b") ? "!" : "");
   return rn_run_set_output(run, "o", new_value(text));
} // >>>

static bool pass_action(RN_Run *run) // <<<
{
   // passes on its input, it must not be freed twice
   action_count++;
   return rn_run_set_output(run, "o", rn_run_get_input(run, "i"));
} // >>>

static bool end_action(RN_Run *run) // <<<
{
   action_count++;
   char *input = rn_run_get_input(run, "i");
   if (!input) return rn_run_set_error(run, "i is not connected");

   strcat(result, input);
   strcat(result, rn_run_get_select(run, "s") ? "1;" : "0;");
   return true;
} // >>>

static bool wrong_action(RN_Run *run) // <<<
{
   switch (wrong_mode)
   {
      case 0: return true;  // output not set
      case 1: return false; // failed without a message
      case 2: rn_run_get_input(run, "zz"); return rn_run_set_output(run, "o", new_value("x"));
      case 3: return rn_run_set_output(run, "zz", new_value("x"));
      case 4: rn_run_get_number(run, "b"); return rn_run_set_output(run, "o", new_value("x")); // b is a bool
      case 5: return rn_run_set_output(run, "o", NULL);
      case 6: rn_run_set_output(run, "o", new_value("x")); return rn_run_set_output(run, "o", new_value("y")); // set twice is fine
      case 7: rn_run_get_select(run, NULL); rn_run_get_text(run, "q"); return true;
   }
   return true;
} // >>>

static bool display_action(RN_Run *run) // <<<
{
   if (display_mode == 1) return rn_run_set_image(run, "txt", GenImageColor(4, 4, RED)); // wrong kind of display
   if (display_mode == 2) return rn_run_set_text(run, "b", "x");                         // not a display
   return rn_run_set_image(run, "img", GenImageColor(4, 4, RED)) && rn_run_set_text(run, "txt", "hello");
} // >>>
// >>>

// helpers <<<
static RN_Id add_type(const char *name) // <<<
{
   return rn_pool_add_type(pool, name, NULL, NULL);
} // >>>

static RN_Id add_node(RN_Id type_id) // <<<
{
   return rn_graph_add_node_from_type(graph, pool, type_id);
} // >>>

static void add_link(RN_Id from, RN_Id to, const char *input) // <<<
{
   rn_graph_add_link(graph, rn_node_get_pin_id(graph, from, "o", RN_PIN_DIR_OUTPUT), rn_node_get_pin_id(graph, to, input, RN_PIN_DIR_INPUT));
} // >>>

static bool is_error(const char *text) // <<<
{
   return strcmp(rn_graph_get_error(graph, NULL), text) == 0;
} // >>>
// >>>

static RN_Id type_source, type_middle, type_pass, type_end, type_wrong, type_no_action, type_unused;

static void add_types(void) // <<<
{
   static const char *items[] = {"A", "B"};

   for (int i = 0; i < RN_PIN_CUSTOM; i++)
   {
      rn_pool_set_free_value(pool, i, free_value);
   }

   type_source = add_type("S");
   rn_type_add_pin(pool, type_source, "o", RN_PIN_DIR_OUTPUT, RN_PIN_ANY);
   rn_type_add_param_text(pool, type_source, "t", "s");
   rn_type_set_action(pool, type_source, source_action, NULL);

   type_middle = add_type("M");
   rn_type_add_pin(pool, type_middle, "i", RN_PIN_DIR_INPUT,  RN_PIN_ANY);
   rn_type_add_pin(pool, type_middle, "j", RN_PIN_DIR_INPUT,  RN_PIN_ANY);
   rn_type_add_pin(pool, type_middle, "o", RN_PIN_DIR_OUTPUT, RN_PIN_ANY);
   rn_type_add_param_number(pool, type_middle, "n", 1, 0, 9, 1);
   rn_type_add_param_bool(pool, type_middle, "b", false);
   rn_type_set_action(pool, type_middle, middle_action, result);

   type_pass = add_type("P");
   rn_type_add_pin(pool, type_pass, "i", RN_PIN_DIR_INPUT,  RN_PIN_ANY);
   rn_type_add_pin(pool, type_pass, "o", RN_PIN_DIR_OUTPUT, RN_PIN_ANY);
   rn_type_set_action(pool, type_pass, pass_action, NULL);

   type_end = add_type("E");
   rn_type_add_pin(pool, type_end, "i", RN_PIN_DIR_INPUT, RN_PIN_ANY);
   rn_type_add_param_select(pool, type_end, "s", items, 2, 1);
   rn_type_set_action(pool, type_end, end_action, NULL);

   type_wrong = add_type("O");
   rn_type_add_pin(pool, type_wrong, "o", RN_PIN_DIR_OUTPUT, RN_PIN_ANY);
   rn_type_add_param_bool(pool, type_wrong, "b", true);
   rn_type_set_action(pool, type_wrong, wrong_action, NULL);

   type_no_action = add_type("N");
   rn_type_add_pin(pool, type_no_action, "o", RN_PIN_DIR_OUTPUT, RN_PIN_ANY);

   type_unused = add_type("X");
   rn_type_add_pin(pool, type_unused, "i", RN_PIN_DIR_INPUT, RN_PIN_ANY);

   CHECK(!rn_type_set_action(pool, 99, end_action, NULL));
} // >>>

static void test_errors_and_values(void) // <<<
{
   RN_Id error_node = RN_NO_ID;
   CHECK(!rn_graph_run(graph, pool, NULL) && is_error("There is no node that can be run"));

   RN_Id end    = add_node(type_end);
   RN_Id middle = add_node(type_middle);
   RN_Id source = add_node(type_source);
   add_node(type_unused);
   add_node(type_middle); // not needed, never called

   CHECK(!rn_graph_run(graph, pool, NULL));
   CHECK((strcmp(rn_graph_get_error(graph, &error_node), "E: i is not connected") == 0) && (error_node == end) && (action_count == 1));

   add_link(middle, end, "i");
   action_count = 0;
   CHECK(!rn_graph_run(graph, pool, NULL));
   CHECK((strcmp(rn_graph_get_error(graph, &error_node), "M: i is not connected") == 0) && (error_node == middle) && (action_count == 1));

   add_link(source, middle, "i");
   action_count = 0;
   CHECK(rn_graph_run(graph, pool, NULL));
   CHECK((strcmp(result, "(s1)1;") == 0) && (action_count == 3) && (alive_count == 0));
   CHECK(is_error("") && rn_graph_get_error(graph, &error_node) && (error_node == RN_NO_ID));

   // two inputs, parameters, a node that passes on its input
   RN_Id pass    = add_node(type_pass);
   RN_Id middle2 = add_node(type_middle);
   RN_Id end2    = add_node(type_end);
   add_link(source, pass, "i");
   add_link(pass, middle2, "i");
   add_link(middle, middle2, "j");
   add_link(middle2, end2, "i");
   rn_param_set_number(graph, rn_node_get_param_id(graph, middle2, "n"), 7);
   rn_param_set_bool(graph, rn_node_get_param_id(graph, middle2, "b"), true);
   rn_param_set_text(graph, rn_node_get_param_id(graph, source, "t"), "q");

   result[0]    = 0;
   action_count = 0;
   CHECK(rn_graph_run(graph, pool, NULL));
   CHECK((strcmp(result, "(q1)1;(q+(q1)7!)1;") == 0) && (action_count == 6) && (alive_count == 0));
} // >>>

static void test_wrong_actions(void) // <<<
{
   static const char *errors[] =
   {
      "O: The action didn't set the output \"o\"",
      "O: The action failed",
      "O: The action uses an input \"zz\" that doesn't exist",
      "O: The action uses an output \"zz\" that doesn't exist",
      "O: The action uses a parameter \"b\" that doesn't exist or has another type",
      "E: i is not connected",
      "",
      "O: The action uses a parameter \"\" that doesn't exist or has another type"
   };

   RN_Id wrong = add_node(type_wrong);
   RN_Id end   = add_node(type_end);
   add_link(wrong, end, "i");

   for (wrong_mode = 0; wrong_mode < 8; wrong_mode++)
   {
      bool is_ok = rn_graph_run(graph, pool, NULL);
      if (!CHECK((is_ok == (wrong_mode == 6)) && is_error(errors[wrong_mode]) && (alive_count == 0)))
      {
         printf("     wrong action %d: %s\n", wrong_mode, rn_graph_get_error(graph, NULL));
      }
   }

   rn_graph_remove_node(graph, wrong);
   CHECK(!rn_graph_run(graph, pool, NULL) && is_error("E: i is not connected"));

   RN_Id no_action = add_node(type_no_action);
   add_link(no_action, end, "i");
   CHECK(!rn_graph_run(graph, pool, NULL) && is_error("N: This node has no action") && (alive_count == 0));
} // >>>

static void test_selection(void) // <<<
{
   // only selected end nodes run, if there are any
   RN_GraphView *view   = rn_view_new();
   RN_Id         source = add_node(type_source);
   RN_Id         end1   = add_node(type_end);
   RN_Id         end2   = add_node(type_end);
   RN_Id         middle = add_node(type_middle);
   add_link(source, end1, "i");
   add_link(source, middle, "i");
   add_link(middle, end2, "i");

   result[0] = 0;
   CHECK(rn_graph_run(graph, pool, view) && (strcmp(result, "s1;(s1)1;") == 0));
   result[0] = 0;
   rn_view_select_node(view, middle, false);
   CHECK(rn_graph_run(graph, pool, view) && (strcmp(result, "s1;(s1)1;") == 0));
   result[0] = 0;
   rn_view_select_node(view, end1, true);
   CHECK(rn_graph_run(graph, pool, view) && (strcmp(result, "s1;") == 0));
   result[0] = 0;
   rn_view_select_node(view, end2, false);
   CHECK(rn_graph_run(graph, pool, view) && (strcmp(result, "(s1)1;") == 0));
   rn_view_free(view);
} // >>>

static void test_displays(void) // <<<
{
   RN_Id type_display = add_type("D");
   rn_type_add_pin(pool, type_display, "i", RN_PIN_DIR_INPUT, RN_PIN_ANY);
   CHECK(rn_type_add_display_image(pool, type_display, "img", 200, 5));
   CHECK(rn_type_add_display_text(pool, type_display, "txt", 100, 0));
   CHECK(!rn_type_add_display_text(pool, type_display, "img", 1, 1));
   rn_type_add_param_bool(pool, type_display, "b", false);
   rn_type_set_action(pool, type_display, display_action, NULL);

   RN_GraphView *view    = rn_view_new();
   RN_Id         display = add_node(type_display);
   rn_view_select_node(view, display, false);

   display_mode = 0;
   CHECK(rn_graph_run(graph, pool, view) && rn_graph_run(graph, pool, view));
   CHECK(strcmp(rn_param_get_text(graph, rn_node_get_param_id(graph, display, "txt")), "hello") == 0);
   CHECK(rn_graph_get_param(graph, rn_node_get_param_id(graph, display, "img"))->image.width == 4);

   display_mode = 1;
   CHECK(!rn_graph_run(graph, pool, view));
   display_mode = 2;
   CHECK(!rn_graph_run(graph, pool, view));
   CHECK(rn_node_count_rows(graph, rn_graph_get_node(graph, display)) == 8);

   rn_graph_remove_node(graph, display);
   rn_view_free(view);
} // >>>

int main(void) // <<<
{
   pool  = rn_pool_new();
   graph = rn_graph_new();
   add_types();

   test_errors_and_values();
   test_wrong_actions();
   rn_graph_free(graph);

   graph = rn_graph_new();
   test_selection();
   test_displays();
   rn_graph_free(graph);
   rn_pool_free(pool);
   return test_finish("run");
} // >>>

// vim: fdm=marker fmr=<<<,>>>
