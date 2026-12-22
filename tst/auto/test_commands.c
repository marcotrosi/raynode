// programs started by end nodes: order, results, errors, cancelling, removing nodes

#include "raynode.c"
#include "test.h"
#include <signal.h>
#include <time.h>

static RN_Pool      *pool;
static RN_GraphData *graph;
static char          result[4096];  // what the done functions saw
static int           output_size;
static int           started_count;
static int           finished_count;
static int           cancelled_count;
static RN_Id         error_node;

// prototypes <<<
static double get_time(void);
static bool   command_done(RN_Run *run, const RN_CommandResult *command, void *userdata);
static bool   command_action(RN_Run *run);
static bool   error_action(RN_Run *run);
static bool   output_action(RN_Run *run);
static bool   late_done(RN_Run *run, const RN_CommandResult *command, void *userdata);
static bool   late_action(RN_Run *run);
static void   wait_for_run(void);
static void   reset_counts(void);
static RN_Id  add_node(const char *type);
static void   set_script(RN_Id node_id, const char *script);
static bool   run(void);
static bool   is_error(const char *text);
static int    get_process_id(void);
// >>>

// actions <<<
static double get_time(void) // <<<
{
   struct timespec now;
   clock_gettime(CLOCK_MONOTONIC, &now);
   return now.tv_sec + (now.tv_nsec * 1e-9);
} // >>>

static bool command_done(RN_Run *run, const RN_CommandResult *command, void *userdata) // <<<
{
   finished_count++;
   CHECK(rn_run_get_userdata(run) == (void *)result);
   if (command->is_cancelled)
   {
      cancelled_count++;
      free(userdata);
      return rn_run_set_error(run, "must not be shown");
   }

   strcat(result, (char *)userdata);
   free(userdata);
   output_size = command->size;
   if (command->size < 100) strcat(result, (char *)command->output);
   if (!command->is_ok) return rn_run_set_error(run, command->error);
   return true;
} // >>>

static bool command_action(RN_Run *run) // <<<
{
   // runs the script in "c" with sh, or the program in "p"
   started_count++;
   const char *args[]  = {"/bin/sh", "-c", rn_run_get_text(run, "c")};
   const char *program = rn_run_get_text(run, "p");
   if (program[0]) args[0] = program;
   return rn_run_start_command(run, args, 3, command_done, strdup("|"));
} // >>>

static bool error_action(RN_Run *run) // <<<
{
   return rn_run_set_error(run, "bad");
} // >>>

static bool output_action(RN_Run *run) // <<<
{
   // not allowed, the node has an output
   started_count++;
   const char *args[] = {"ls"};
   return rn_run_start_command(run, args, 1, command_done, strdup("|"));
} // >>>

static bool late_done(RN_Run *run, const RN_CommandResult *command, void *userdata) // <<<
{
   (void)command;
   (void)userdata;
   return rn_run_get_input(run, "i") != NULL;
} // >>>

static bool late_action(RN_Run *run) // <<<
{
   const char *args[] = {"true"};
   return rn_run_start_command(run, args, 1, late_done, NULL);
} // >>>
// >>>

// helpers <<<
static void wait_for_run(void) // <<<
{
   double start = get_time();
   while (rn_graph_is_running(graph) && (get_time() - start < 20.0))
   {
      rn_graph_update_run(graph);
      usleep(2000);
   }
} // >>>

static void reset_counts(void) // <<<
{
   result[0]       = 0;
   started_count   = 0;
   finished_count  = 0;
   cancelled_count = 0;
} // >>>

static RN_Id add_node(const char *type) // <<<
{
   return rn_graph_add_node_from_type(graph, pool, rn_pool_get_type_id(pool, type));
} // >>>

static void set_script(RN_Id node_id, const char *script) // <<<
{
   rn_param_set_text(graph, rn_node_get_param_id(graph, node_id, "c"), script);
} // >>>

static bool run(void) // <<<
{
   return rn_graph_run(graph, pool, NULL);
} // >>>

static bool is_error(const char *text) // <<<
{
   return strcmp(rn_graph_get_error(graph, &error_node), text) == 0;
} // >>>

static int get_process_id(void) // <<<
{
   return graph->jobs[0].process_id;
} // >>>
// >>>

int main(void) // <<<
{
   pool  = rn_pool_new();
   graph = rn_graph_new();

   // types <<<
   RN_Id type = rn_pool_add_type(pool, "C", NULL, NULL);
   rn_type_add_param_text(pool, type, "c", "");
   rn_type_add_param_text(pool, type, "p", "");
   rn_type_set_action(pool, type, command_action, result);

   type = rn_pool_add_type(pool, "B", NULL, NULL);
   rn_type_set_action(pool, type, error_action, NULL);

   type = rn_pool_add_type(pool, "O", NULL, NULL);
   rn_type_add_pin(pool, type, "o", RN_PIN_DIR_OUTPUT, RN_PIN_ANY);
   rn_type_set_action(pool, type, output_action, result);

   type = rn_pool_add_type(pool, "E", NULL, NULL);
   rn_type_add_pin(pool, type, "i", RN_PIN_DIR_INPUT, RN_PIN_ANY);
   rn_type_set_action(pool, type, error_action, NULL);

   type = rn_pool_add_type(pool, "L", NULL, NULL);
   rn_type_add_pin(pool, type, "i", RN_PIN_DIR_INPUT, RN_PIN_ANY);
   rn_type_set_action(pool, type, late_action, NULL);
   // >>>

   // one after the other, in the background <<<
   RN_Id a = add_node("C");
   RN_Id b = add_node("C");
   RN_Id c = add_node("C");
   set_script(a, "sleep 0.2; printf A");
   set_script(b, "printf B");
   set_script(c, "cat; printf C");

   double start = get_time();
   CHECK(run() && (get_time() - start < 0.1) && rn_graph_is_running(graph) && (started_count == 3));
   CHECK(!run() && (started_count == 3)); // only one run at a time
   set_script(b, "printf changed");       // too late, the command was already made
   wait_for_run();
   CHECK((strcmp(result, "|A|B|C") == 0) && (finished_count == 3) && is_error("") && !rn_graph_is_running(graph));
   // >>>

   // a failed program cancels the rest <<<
   reset_counts();
   set_script(b, "echo oops >&2; exit 3");
   CHECK(run());
   wait_for_run();
   CHECK((strcmp(result, "|A|") == 0) && is_error("C: oops\n") && (error_node == b) && (finished_count == 3) && (cancelled_count == 1));
   // >>>

   // cancel <<<
   reset_counts();
   set_script(a, "sleep 30");
   CHECK(run());
   int process_id = get_process_id();
   CHECK(kill(process_id, 0) == 0);
   start = get_time();
   rn_graph_cancel_run(graph);
   CHECK((get_time() - start < 0.5) && (kill(process_id, 0) != 0) && !rn_graph_is_running(graph));
   CHECK((finished_count == 3) && (cancelled_count == 3) && is_error("") && (result[0] == 0));
   // >>>

   // removing a node cancels only its command <<<
   reset_counts();
   set_script(b, "printf B");
   CHECK(run());
   process_id = get_process_id();
   rn_graph_remove_node(graph, a);
   CHECK((kill(process_id, 0) != 0) && (cancelled_count == 1) && rn_graph_is_running(graph));
   wait_for_run();
   CHECK((strcmp(result, "|B|C") == 0) && (finished_count == 3) && is_error(""));

   reset_counts();
   CHECK(run());
   rn_graph_remove_node(graph, c);
   CHECK(cancelled_count == 1);
   wait_for_run();
   CHECK((strcmp(result, "|B") == 0) && (finished_count == 2));
   // >>>

   // programs that don't exist, large output, killed programs <<<
   reset_counts();
   rn_param_set_text(graph, rn_node_get_param_id(graph, b, "p"), "no-such-program");
   CHECK(!run() && is_error("C: Can't start \"no-such-program\", is it installed?") && (finished_count == 1) && !rn_graph_is_running(graph));
   rn_param_set_text(graph, rn_node_get_param_id(graph, b, "p"), "");

   reset_counts();
   set_script(b, "head -c 5000000 /dev/zero");
   CHECK(run());
   wait_for_run();
   CHECK((output_size == 5000000) && is_error(""));

   set_script(b, "kill -9 $$");
   CHECK(run());
   wait_for_run();
   CHECK(!is_error("") && (error_node == b));
   // >>>

   // an error in another node cancels what was started <<<
   reset_counts();
   set_script(b, "sleep 30");
   RN_Id bad = add_node("B");
   CHECK(!run() && is_error("B: bad") && (started_count == 1) && (cancelled_count == 1) && !rn_graph_is_running(graph));
   rn_graph_remove_node(graph, bad);
   // >>>

   // only end nodes, no inputs in done <<<
   reset_counts();
   RN_Id output = add_node("O");
   RN_Id end    = add_node("E");
   rn_graph_add_link(graph, rn_node_get_pin_id(graph, output, "o", RN_PIN_DIR_OUTPUT), rn_node_get_pin_id(graph, end, "i", RN_PIN_DIR_INPUT));
   CHECK(!run() && strstr(rn_graph_get_error(graph, &error_node), "without outputs") && (error_node == output) && (finished_count == started_count));
   rn_graph_remove_node(graph, output);
   rn_graph_remove_node(graph, end);

   set_script(b, "true");
   RN_Id late = add_node("L");
   CHECK(run());
   wait_for_run();
   CHECK(is_error("L: Inputs are not available after a command") && (error_node == late));
   rn_graph_remove_node(graph, late);
   // >>>

   // freeing the graph cancels <<<
   reset_counts();
   set_script(b, "sleep 30");
   CHECK(run());
   process_id = get_process_id();
   rn_graph_free(graph);
   CHECK((cancelled_count == 1) && (kill(process_id, 0) != 0));
   // >>>

   rn_pool_free(pool);
   return test_finish("commands");
} // >>>

// vim: fdm=marker fmr=<<<,>>>
