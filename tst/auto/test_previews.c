// previews: when they are updated, what they get, errors, no programs

#include "raynode.c"
#include "test.h"

static RN_Pool      *pool;
static RN_GraphData *graph;
static int           action_count;
static int           end_count;
static int           preview_count;
static int           cancelled_count;
static char          userdata[8];

// prototypes <<<
static bool        source_action(RN_Run *run);
static bool        middle_action(RN_Run *run);
static bool        end_action(RN_Run *run);
static bool        command_done(RN_Run *run, const RN_CommandResult *command, void *data);
static bool        end_preview(RN_Run *run);
static RN_Id       add_node(RN_Id type_id);
static RN_Id       get_param(RN_Id node_id, const char *name);
static RN_Id       add_link(RN_Id from, RN_Id to);
static void        update(void);
static const char *get_text(RN_Id node_id);
static const char *get_message(RN_Id node_id);
static bool        is_text(RN_Id node_id, const char *text);
static bool        is_message(RN_Id node_id, const char *text);
// >>>

// actions <<<
static bool source_action(RN_Run *run) // <<<
{
   action_count++;
   const char *text = rn_run_get_text(run, "t");
   if (!text[0]) return rn_run_set_error(run, "empty");
   return rn_run_set_output(run, "o", strdup(text));
} // >>>

static bool middle_action(RN_Run *run) // <<<
{
   action_count++;
   char *input = rn_run_get_input(run, "i");
   if (!input) return rn_run_set_error(run, "no input");

   if (strcmp(input, "cmd") == 0)
   {
      const char *args[] = {"ls"};
      return rn_run_start_command(run, args, 1, NULL, NULL);
   }
   if (strcmp(input, "nothing") == 0) return true;

   char text[99];
   snprintf(text, sizeof(text), "%s+%g%s", input, rn_run_get_number(run, "n"), rn_run_get_bool(run, "b") ? "b" : "");
   return rn_run_set_output(run, "o", strdup(text));
} // >>>

static bool end_action(RN_Run *run) // <<<
{
   (void)run;
   end_count++;
   return true;
} // >>>

static bool command_done(RN_Run *run, const RN_CommandResult *command, void *data) // <<<
{
   (void)run;
   (void)data;
   cancelled_count += command->is_cancelled;
   return true;
} // >>>

static bool end_preview(RN_Run *run) // <<<
{
   preview_count++;
   CHECK(rn_run_get_userdata(run) == (void *)userdata);
   char *input = rn_run_get_input(run, "i");
   if (!input) return rn_run_set_error(run, "not connected");

   if (strcmp(input, "start+1") == 0)
   {
      const char *args[] = {"ls"};
      return rn_run_start_command(run, args, 1, command_done, NULL);
   }
   if (strcmp(input, "false+1") == 0) return false;
   if (strcmp(input, "wrong+1") == 0)
   {
      rn_run_set_text(run, "zz", "x");
      return true;
   }
   return rn_run_set_text(run, "d", input);
} // >>>
// >>>

// helpers <<<
static RN_Id add_node(RN_Id type_id) // <<<
{
   return rn_graph_add_node_from_type(graph, pool, type_id);
} // >>>

static RN_Id get_param(RN_Id node_id, const char *name) // <<<
{
   return rn_node_get_param_id(graph, node_id, name);
} // >>>

static RN_Id add_link(RN_Id from, RN_Id to) // <<<
{
   return rn_graph_add_link(graph, rn_node_get_pin_id(graph, from, "o", RN_PIN_DIR_OUTPUT), rn_node_get_pin_id(graph, to, "i", RN_PIN_DIR_INPUT));
} // >>>

static void update(void) // <<<
{
   action_count  = 0;
   end_count     = 0;
   preview_count = 0;
   rn_graph_update_previews(graph, pool);
} // >>>

static const char * get_text(RN_Id node_id) // <<<
{
   return rn_param_get_text(graph, get_param(node_id, "d"));
} // >>>

static const char * get_message(RN_Id node_id) // <<<
{
   const char *message = rn_graph_get_param(graph, get_param(node_id, "d"))->display_message;
   return message ? message : "";
} // >>>

static bool is_text(RN_Id node_id, const char *text) // <<<
{
   return strcmp(get_text(node_id), text) == 0;
} // >>>

static bool is_message(RN_Id node_id, const char *text) // <<<
{
   return strcmp(get_message(node_id), text) == 0;
} // >>>
// >>>

int main(void) // <<<
{
   pool  = rn_pool_new();
   graph = rn_graph_new();
   for (int i = 0; i < RN_PIN_CUSTOM; i++)
   {
      rn_pool_set_free_value(pool, i, free);
   }

   // types <<<
   RN_Id type_source = rn_pool_add_type(pool, "S", NULL, NULL);
   rn_type_add_pin(pool, type_source, "o", RN_PIN_DIR_OUTPUT, RN_PIN_ANY);
   rn_type_add_param_text(pool, type_source, "t", "x");
   rn_type_set_action(pool, type_source, source_action, NULL);

   RN_Id type_middle = rn_pool_add_type(pool, "M", NULL, NULL);
   rn_type_add_pin(pool, type_middle, "i", RN_PIN_DIR_INPUT,  RN_PIN_ANY);
   rn_type_add_pin(pool, type_middle, "o", RN_PIN_DIR_OUTPUT, RN_PIN_ANY);
   rn_type_add_param_number(pool, type_middle, "n", 1, 0, 10, 1);
   rn_type_add_param_bool(pool, type_middle, "b", false);
   rn_type_set_action(pool, type_middle, middle_action, NULL);

   RN_Id type_end = rn_pool_add_type(pool, "E", NULL, NULL);
   rn_type_add_pin(pool, type_end, "i", RN_PIN_DIR_INPUT, RN_PIN_ANY);
   rn_type_add_display_text(pool, type_end, "d", 100, 2);
   rn_type_add_display_image(pool, type_end, "im", 100, 2);
   rn_type_add_param_text(pool, type_end, "t", "");
   rn_type_set_action(pool, type_end, end_action, userdata);

   // only a text display of the type
   CHECK(!rn_type_set_preview(pool, type_end, "t",  end_preview));
   CHECK(!rn_type_set_preview(pool, type_end, "i",  end_preview));
   CHECK(!rn_type_set_preview(pool, type_end, NULL, end_preview));
   CHECK(!rn_type_set_preview(pool, 99,       "d",  end_preview));
   CHECK(rn_type_set_preview(pool, type_end,  "d",  end_preview));

   RN_Id type_no_action = rn_pool_add_type(pool, "X", NULL, NULL);
   rn_type_add_pin(pool, type_no_action, "o", RN_PIN_DIR_OUTPUT, RN_PIN_ANY);
   // >>>

   // only after changes <<<
   update();
   CHECK(preview_count == 0);
   RN_Id source  = add_node(type_source);
   RN_Id middle  = add_node(type_middle);
   RN_Id end     = add_node(type_end);
   RN_Id source2 = add_node(type_source);
   update();
   CHECK((preview_count == 1) && (action_count == 0) && is_message(end, "not connected") && is_text(end, ""));
   CHECK(rn_graph_get_error(graph, NULL)[0] == 0); // not an error of the graph
   update();
   CHECK((preview_count == 0) && (action_count == 0));
   // >>>

   // errors of the nodes before, with their name <<<
   RN_Id link = add_link(middle, end);
   CHECK(link);
   update();
   CHECK((preview_count == 0) && (action_count == 1) && is_message(end, "M: no input"));
   add_link(source, middle);
   update();
   CHECK((preview_count == 1) && (action_count == 2) && (end_count == 0) && is_text(end, "x+1") && is_message(end, ""));
   update();
   CHECK((preview_count == 0) && (action_count == 0));
   // >>>

   // parameters <<<
   rn_param_set_number(graph, get_param(middle, "n"), 1); // the same value is no change
   update();
   CHECK(preview_count == 0);
   rn_param_set_number(graph, get_param(middle, "n"), 4);
   update();
   CHECK(is_text(end, "x+4"));
   rn_param_set_number(graph, get_param(middle, "n"), 99);
   update();
   CHECK(is_text(end, "x+10"));
   rn_param_set_number(graph, get_param(middle, "n"), 50); // still 10
   update();
   CHECK(preview_count == 0);
   rn_param_set_bool(graph, get_param(middle, "b"), true);
   update();
   CHECK(is_text(end, "x+10b"));
   rn_param_reset(graph, get_param(middle, "b"));
   rn_param_reset(graph, get_param(middle, "n"));
   update();
   CHECK(is_text(end, "x+1"));

   // moving is no change
   rn_node_set_pos(graph, middle, (Vector2){5, 5});
   rn_graph_raise_node(graph, source);
   update();
   CHECK(preview_count == 0);
   // >>>

   // errors <<<
   rn_param_set_text(graph, get_param(source, "t"), "");
   update();
   CHECK(is_message(end, "S: empty") && is_text(end, "") && (action_count == 1) && (preview_count == 0));

   rn_param_set_text(graph, get_param(source, "t"), "cmd");
   update();
   CHECK(strstr(get_message(end), "M: A preview can't") && (graph->job_count == 0));
   rn_param_set_text(graph, get_param(source, "t"), "nothing");
   update();
   CHECK(strstr(get_message(end), "M: The action didn't set"));
   rn_param_set_text(graph, get_param(source, "t"), "start");
   update();
   CHECK(is_message(end, "A preview can't start a command") && (graph->job_count == 0) && (cancelled_count == 1));
   rn_param_set_text(graph, get_param(source, "t"), "false");
   update();
   CHECK(is_message(end, "The preview failed"));
   rn_param_set_text(graph, get_param(source, "t"), "wrong");
   update();
   CHECK(strstr(get_message(end), "\"zz\""));
   // >>>

   // two previews, an error in one doesn't change the other <<<
   rn_param_set_text(graph, get_param(source, "t"), "y");
   RN_Id end2 = add_node(type_end);
   add_link(source2, end2);
   update();
   CHECK((action_count == 3) && (preview_count == 2) && is_text(end, "y+1") && is_text(end2, "x"));
   rn_param_set_text(graph, get_param(source2, "t"), "");
   update();
   CHECK(is_text(end, "y+1") && is_message(end2, "S: empty"));
   // >>>

   // previews and runs don't change each other's errors <<<
   CHECK(!rn_graph_run(graph, pool, NULL) && (strcmp(rn_graph_get_error(graph, NULL), "S: empty") == 0));
   rn_param_set_text(graph, get_param(source2, "t"), "z");
   update();
   CHECK((strcmp(rn_graph_get_error(graph, NULL), "S: empty") == 0) && is_text(end2, "z"));
   CHECK(rn_graph_run(graph, pool, NULL) && (end_count == 2));
   update();
   CHECK(preview_count == 0);
   // >>>

   // links and nodes removed <<<
   rn_graph_remove_link(graph, link);
   update();
   CHECK(is_message(end, "not connected"));
   add_link(middle, end);
   update();
   CHECK(is_text(end, "y+1"));
   rn_graph_remove_node(graph, middle);
   update();
   CHECK(is_message(end, "not connected"));
   RN_Id no_action = add_node(type_no_action);
   add_link(no_action, end);
   update();
   CHECK(is_message(end, "X: This node has no action"));
   // >>>

   rn_graph_update_previews(graph, NULL);
   rn_graph_free(graph);
   rn_pool_free(pool);
   return test_finish("previews");
} // >>>

// vim: fdm=marker fmr=<<<,>>>
