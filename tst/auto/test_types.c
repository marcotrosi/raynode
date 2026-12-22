// pool, pin types, node types, nodes made from types

#include "raynode.c"
#include "test.h"

int main(void) // <<<
{
   RN_Pool      *pool  = rn_pool_new();
   RN_GraphData *graph = rn_graph_new();

   // the pool has to copy the names, these are changed later
   char        name[16]   = "Blur";
   char        item0[8]   = "one";
   const char *items[]    = {item0, "two"};

   // pin types <<<
   RN_PinType mask     = rn_pool_add_pin_type(pool, "mask",     RN_COLOR_PINK);
   RN_PinType subtitle = rn_pool_add_pin_type(pool, "subtitle", RN_COLOR_PINK);
   CHECK((mask == RN_PIN_CUSTOM) && (subtitle == RN_PIN_CUSTOM + 1));
   CHECK(rn_pool_add_pin_type(pool, "mask",  RN_COLOR_GREEN) == mask);
   CHECK(rn_pool_add_pin_type(pool, "image", RN_COLOR_PINK)  == RN_PIN_IMAGE);
   CHECK(rn_pool_get_pin_type(pool, "subtitle") == subtitle);
   CHECK(rn_pool_get_pin_type(pool, "number")   == RN_PIN_NUMBER);
   CHECK(rn_pool_get_pin_type(pool, "x")        == RN_PIN_UNKNOWN);
   CHECK(rn_pool_get_pin_type(pool, NULL)       == RN_PIN_UNKNOWN);
   // >>>

   // node types <<<
   RN_Id type_id = rn_pool_add_type(pool, name, NULL, NULL);
   CHECK(type_id != RN_NO_ID);
   CHECK(rn_pool_add_type(pool, "Blur", "x", NULL) == RN_NO_ID);
   CHECK(rn_pool_add_type(pool, NULL,   "x", NULL) == RN_NO_ID);
   CHECK(rn_pool_get_type_id(pool, "Blur") == type_id);
   CHECK(rn_pool_get_type_id(pool, "nope") == RN_NO_ID);

   // an input and an output can have the same name, nothing else
   CHECK(rn_type_add_pin(pool, type_id, "Image", RN_PIN_DIR_INPUT,  RN_PIN_IMAGE));
   CHECK(rn_type_add_pin(pool, type_id, "Image", RN_PIN_DIR_OUTPUT, RN_PIN_IMAGE));
   CHECK(!rn_type_add_pin(pool, type_id, "Image", RN_PIN_DIR_INPUT, RN_PIN_IMAGE));
   CHECK(rn_type_add_param_number(pool, type_id, "Radius", 500, 0, 100, 1));
   CHECK(!rn_type_add_param_bool(pool, type_id, "Radius", true));
   CHECK(rn_type_add_param_select(pool, type_id, "Mode", items, 2, 1));
   CHECK(rn_type_add_param_text(pool, type_id, "File", "a.png"));
   CHECK(rn_type_add_param_bool(pool, type_id, "On", true));
   CHECK(rn_type_add_pin(pool, type_id, "Mask", RN_PIN_DIR_INPUT, mask));

   CHECK(!rn_type_add_pin(pool, type_id, "Z", RN_PIN_DIR_INPUT, RN_PIN_UNKNOWN));
   CHECK(!rn_type_add_pin(pool, type_id, "Z", RN_PIN_DIR_INPUT, RN_PIN_CUSTOM + 2));
   CHECK(!rn_type_add_pin(pool, 99,      "Z", RN_PIN_DIR_INPUT, RN_PIN_ANY));
   CHECK(!rn_type_add_pin(pool, type_id, NULL, RN_PIN_DIR_INPUT, RN_PIN_ANY));
   CHECK(!rn_type_add_param_select(pool, type_id, "Z", items, 0, 0));
   CHECK(!rn_type_add_param_text(pool, 99, "Z", ""));

   // the pool reallocates its types, names must stay valid
   strcpy(name,  "gone");
   strcpy(item0, "bad");
   for (int i = 0; i < 20; i++)
   {
      rn_pool_add_type(pool, TextFormat("t%d", i), NULL, "C");
   }
   // >>>

   // nodes <<<
   RN_Id a = rn_graph_add_node_from_type(graph, pool, type_id);
   RN_Id b = rn_graph_add_node_from_type(graph, pool, type_id);
   CHECK(a && b && (a != b));
   CHECK(rn_graph_add_node_from_type(graph, pool, 99) == RN_NO_ID);
   CHECK(graph->node_count == 2);
   CHECK(strcmp(rn_graph_get_node(graph, a)->type,  "Blur") == 0);
   CHECK(strcmp(rn_graph_get_node(graph, a)->label, "Blur") == 0);
   CHECK((graph->pin_count == 6) && (graph->param_count == 8));

   // every node has its own values, the default is limited to min and max
   RN_Id radius_a = rn_node_get_param_id(graph, a, "Radius");
   RN_Id radius_b = rn_node_get_param_id(graph, b, "Radius");
   RN_Id mode_a   = rn_node_get_param_id(graph, a, "Mode");
   CHECK(radius_a && radius_b && (radius_a != radius_b));
   CHECK(rn_param_get_number(graph, radius_a) == 100);
   rn_param_set_number(graph, radius_a, 3);
   CHECK(rn_param_get_number(graph, radius_b) == 100);
   rn_param_reset(graph, radius_a);
   CHECK(rn_param_get_number(graph, radius_a) == 100);

   CHECK(rn_param_get_select(graph, mode_a) == 1);
   CHECK(strcmp(rn_graph_get_param(graph, mode_a)->items[0], "one") == 0);
   rn_param_set_text(graph, rn_node_get_param_id(graph, a, "File"), "b.png");
   CHECK(strcmp(rn_param_get_text(graph, rn_node_get_param_id(graph, b, "File")), "a.png") == 0);
   CHECK(rn_param_get_bool(graph, rn_node_get_param_id(graph, b, "On")));
   CHECK(rn_node_get_param_id(graph, a, "nope") == RN_NO_ID);
   CHECK(rn_node_get_param_id(graph, a, NULL)   == RN_NO_ID);

   // rows: the input and the output with the same name share one
   RN_ItemIterator it    = {0};
   int             rows[7];
   int             count = 0;
   while (rn_node_get_next_item(graph, rn_graph_get_node(graph, b), &it))
   {
      rows[count++] = it.row;
   }
   CHECK((count == 7) && (rows[0] == 0) && (rows[1] == 0) && (rows[2] == 1) && (rows[5] == 4) && (rows[6] == 5));
   // >>>

   // links between pin types <<<
   RN_Id out     = rn_node_get_pin_id(graph, a, "Image", RN_PIN_DIR_OUTPUT);
   RN_Id in      = rn_node_get_pin_id(graph, b, "Image", RN_PIN_DIR_INPUT);
   RN_Id mask_in = rn_node_get_pin_id(graph, b, "Mask",  RN_PIN_DIR_INPUT);
   CHECK(out && in && mask_in);
   CHECK(rn_graph_add_link(graph, out, mask_in) == RN_NO_ID);
   CHECK(rn_graph_add_link(graph, out, in)      != RN_NO_ID);

   RN_Id mask_out     = rn_node_add_pin(graph, a, "m", RN_PIN_DIR_OUTPUT, mask);
   RN_Id subtitle_out = rn_node_add_pin(graph, a, "s", RN_PIN_DIR_OUTPUT, subtitle);
   CHECK(rn_graph_add_link(graph, subtitle_out, mask_in) == RN_NO_ID);
   CHECK(rn_graph_add_link(graph, mask_out,     mask_in) != RN_NO_ID);
   // >>>

   // colors of pin types <<<
   RN_Style       style = { .pin_any = RN_GRAY7, .pin_text = RN_AZURE, .pin_colors[RN_COLOR_PINK] = RN_PINK };
   RN_DrawContext draw  = { &style, NULL, NULL, pool };
   Color          color = rn_pin_get_color(&draw, subtitle);
   CHECK((color.r == RN_PINK.r) && (color.g == RN_PINK.g));
   CHECK(rn_pin_get_color(&draw, RN_PIN_TEXT).b == RN_AZURE.b);
   draw.pool = NULL; // without a pool custom types look like "any"
   CHECK(rn_pin_get_color(&draw, subtitle).r == RN_GRAY7.r);
   // >>>

   rn_graph_remove_node(graph, a);
   rn_graph_free(graph);
   rn_pool_free(pool);
   rn_pool_free(NULL);
   return test_finish("types");
} // >>>

// vim: fdm=marker fmr=<<<,>>>
