// links: moving them to another pin, loops, run order

#include "raynode.c"
#include "test.h"

static RN_GraphData *graph;

// prototypes <<<
static RN_Id add_node(RN_Id *input, RN_Id *input2, RN_Id *output);
static bool  is_valid_order(const RN_Id *order, int count);
static bool  is_link_at(RN_Id link_id, RN_Id from_pin_id, RN_Id to_pin_id);
static void  test_move_link(void);
static void  test_loops_and_order(void);
static void  test_random_graphs(void);
// >>>

static RN_Id add_node(RN_Id *input, RN_Id *input2, RN_Id *output) // <<<
{
   RN_Id node_id = rn_graph_add_node(graph, "n", "n");
   *input  = rn_node_add_pin(graph, node_id, "i", RN_PIN_DIR_INPUT,  RN_PIN_ANY);
   *input2 = rn_node_add_pin(graph, node_id, "j", RN_PIN_DIR_INPUT,  RN_PIN_ANY);
   *output = rn_node_add_pin(graph, node_id, "o", RN_PIN_DIR_OUTPUT, RN_PIN_ANY);
   return node_id;
} // >>>

static bool is_valid_order(const RN_Id *order, int count) // <<<
{
   // every node comes after the nodes it depends on
   if (count != graph->node_count) return false;

   for (int i = 0; i < graph->link_count; i++)
   {
      int from_idx = -1;
      int to_idx   = -1;
      for (int k = 0; k < count; k++)
      {
         if (order[k] == rn_pin_get_node_id(graph, graph->links[i].from_pin)) from_idx = k;
         if (order[k] == rn_pin_get_node_id(graph, graph->links[i].to_pin))   to_idx   = k;
      }
      if ((from_idx < 0) || (to_idx < 0) || (from_idx >= to_idx)) return false;
   }
   return true;
} // >>>

static bool is_link_at(RN_Id link_id, RN_Id from_pin_id, RN_Id to_pin_id) // <<<
{
   RN_Link *link = rn_graph_get_link(graph, link_id);
   return link && (link->to_pin == to_pin_id) && (rn_pin_get_link(graph, to_pin_id) == link_id) && (rn_pin_get_link(graph, from_pin_id) == link_id);
} // >>>

static void test_move_link(void) // <<<
{
   graph = rn_graph_new();
   RN_Id a          = rn_graph_add_node(graph, "a", "a");
   RN_Id b          = rn_graph_add_node(graph, "b", "b");
   RN_Id out        = rn_node_add_pin(graph, a, "o",  RN_PIN_DIR_OUTPUT, RN_PIN_IMAGE);
   RN_Id out2       = rn_node_add_pin(graph, a, "o2", RN_PIN_DIR_OUTPUT, RN_PIN_IMAGE);
   RN_Id in1        = rn_node_add_pin(graph, b, "1",  RN_PIN_DIR_INPUT,  RN_PIN_IMAGE);
   RN_Id in2        = rn_node_add_pin(graph, b, "2",  RN_PIN_DIR_INPUT,  RN_PIN_IMAGE);
   RN_Id in_used    = rn_node_add_pin(graph, b, "3",  RN_PIN_DIR_INPUT,  RN_PIN_IMAGE);
   RN_Id in_text    = rn_node_add_pin(graph, b, "t",  RN_PIN_DIR_INPUT,  RN_PIN_TEXT);
   RN_Id in_any     = rn_node_add_pin(graph, b, "x",  RN_PIN_DIR_INPUT,  RN_PIN_ANY);
   RN_Id link       = rn_graph_add_link(graph, out,  in1);
   RN_Id other_link = rn_graph_add_link(graph, out2, in_used);

   // a pin that doesn't fit, the link stays where it was
   rn_graph_update_link(graph, link, in_text);
   CHECK(is_link_at(link, out, in1) && !rn_pin_has_link(graph, in_text));
   rn_graph_update_link(graph, link, in_used);
   CHECK(is_link_at(link, out, in1) && (rn_pin_get_link(graph, in_used) == other_link));
   rn_graph_update_link(graph, link, out2);
   CHECK(is_link_at(link, out, in1) && (rn_pin_get_link(graph, out2) == other_link));
   rn_graph_update_link(graph, link, out);
   CHECK(is_link_at(link, out, in1));
   rn_graph_update_link(graph, link, in1);
   CHECK(is_link_at(link, out, in1));
   rn_graph_update_link(graph, link, 999);
   CHECK(is_link_at(link, out, in1));

   // pins that fit
   rn_graph_update_link(graph, link, in2);
   CHECK(is_link_at(link, out, in2) && !rn_pin_has_link(graph, in1));
   rn_graph_update_link(graph, link, in_any);
   CHECK(is_link_at(link, out, in_any) && !rn_pin_has_link(graph, in2));
   CHECK(graph->link_count == 2);

   rn_graph_free(graph);
} // >>>

static void test_loops_and_order(void) // <<<
{
   graph = rn_graph_new();
   RN_Id node[4];
   RN_Id in[4];
   RN_Id in2[4];
   RN_Id out[4];
   RN_Id order[8];
   RN_Id order2[8];

   CHECK(rn_graph_get_run_order(graph, order) == 0);
   for (int i = 0; i < 4; i++)
   {
      node[i] = add_node(&in[i], &in2[i], &out[i]);
   }

   // 2 -> 1 -> 0, no link to itself or back
   CHECK(rn_graph_add_link(graph, out[0], in[0]) == RN_NO_ID);
   CHECK(rn_graph_add_link(graph, out[2], in[1]) && rn_graph_add_link(graph, out[1], in[0]));
   CHECK((rn_graph_add_link(graph, out[0], in[2]) == RN_NO_ID) && (rn_graph_add_link(graph, out[0], in2[1]) == RN_NO_ID) && (rn_graph_add_link(graph, out[1], in[2]) == RN_NO_ID));

   int count = rn_graph_get_run_order(graph, order);
   CHECK((count == 4) && (order[0] == node[2]) && (order[1] == node[1]) && (order[2] == node[0]) && (order[3] == node[3]));

   // the drawing order doesn't change the run order
   rn_graph_raise_node(graph, node[2]);
   rn_graph_raise_node(graph, node[0]);
   rn_graph_raise_node(graph, node[1]);
   count = rn_graph_get_run_order(graph, order2);
   CHECK((count == 4) && (memcmp(order, order2, 4 * sizeof(RN_Id)) == 0));

   // a diamond is no loop
   CHECK(rn_graph_add_link(graph, out[2], in2[0]) && rn_graph_add_link(graph, out[2], in[3]));
   count = rn_graph_get_run_order(graph, order);
   CHECK(is_valid_order(order, count));

   CHECK(rn_pin_get_source_id(graph, in[0]) == out[1]);
   CHECK(rn_pin_get_source_id(graph, in[2]) == RN_NO_ID);
   CHECK(rn_pin_get_source_id(graph, out[2]) == RN_NO_ID);
   CHECK(rn_pin_get_node_id(graph, out[1]) == node[1]);
   CHECK(rn_pin_get_node_id(graph, 999) == RN_NO_ID);

   // moving 2 -> 3 to a pin of 2 itself would be a loop, to a free pin of 3 is fine
   RN_Id link = rn_pin_get_link(graph, in[3]);
   rn_graph_update_link(graph, link, in[2]);
   CHECK(rn_graph_get_link(graph, link)->to_pin == in[3]);
   rn_graph_update_link(graph, link, in2[3]);
   CHECK(rn_graph_get_link(graph, link)->to_pin == in2[3]);

   RN_Id link_to_0 = rn_pin_get_link(graph, in[0]);
   rn_graph_update_link(graph, link_to_0, in[3]);
   CHECK(rn_graph_get_link(graph, link_to_0)->to_pin == in[3]);
   CHECK(rn_graph_add_link(graph, out[3], in[0]) != RN_NO_ID);
   CHECK(rn_graph_add_link(graph, out[0], in[2]) == RN_NO_ID);

   rn_graph_free(graph);
} // >>>

static void test_random_graphs(void) // <<<
{
   enum { NODE_COUNT = 120 };
   RN_Id order[NODE_COUNT];
   bool  is_ok         = true;
   int   refused_count = 0;
   int   made_count    = 0;

   srand(7);
   for (int round = 0; round < 15; round++)
   {
      graph = rn_graph_new();
      RN_Id in[NODE_COUNT];
      RN_Id in2[NODE_COUNT];
      RN_Id out[NODE_COUNT];
      for (int i = 0; i < NODE_COUNT; i++)
      {
         add_node(&in[i], &in2[i], &out[i]);
      }

      for (int i = 0; i < 400; i++)
      {
         int   from = rand() % NODE_COUNT;
         int   to   = rand() % NODE_COUNT;
         RN_Id pin  = (rand() % 2) ? in[to] : in2[to];
         if (rn_pin_has_link(graph, pin)) continue;

         if (rn_graph_add_link(graph, out[from], pin)) made_count++;
         else                                           refused_count++;
      }

      for (int i = 0; i < 10; i++)
      {
         rn_graph_raise_node(graph, graph->nodes[rand() % NODE_COUNT].id);
      }

      int count = rn_graph_get_run_order(graph, order);
      is_ok     = is_ok && is_valid_order(order, count);
      rn_graph_free(graph);
   }
   CHECK(is_ok && (made_count > 500) && (refused_count > 50));
} // >>>

int main(void) // <<<
{
   test_move_link();
   test_loops_and_order();
   test_random_graphs();
   return test_finish("links");
} // >>>

// vim: fdm=marker fmr=<<<,>>>
