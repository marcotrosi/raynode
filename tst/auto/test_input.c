// mouse and keyboard: selecting, moving, linking, parameters, dropdowns, typing, the menu

#include "input_mock.h"
#include "raynode.c"
#include "test.h"

static RN_GraphData   *graph;
static RN_GraphView   *view;
static RN_UIContext   *ui;
static RN_DrawContext  draw;

// the three nodes of the first tests and their pins
static RN_Id   a, b, c;
static RN_Id   a_out, b_in, c_text, c_in;
static Vector2 a_out_pos, b_in_pos, c_text_pos, c_in_pos;

// prototypes <<<
static void      frame(void);
static void      move_to(float x, float y);
static void      press(float x, float y);
static void      release(void);
static void      click(float x, float y, bool is_ctrl);
static void      press_key(int key);
static void      type_chars(const int *chars);
static void      right_click(float x, float y);
static RN_Node * get_node(RN_Id node_id);
static bool      is_selected(RN_Id node_id);
static Rectangle get_value_rec(RN_Id param_id);
static bool      is_number(RN_Id param_id, float value);
static bool      is_text(RN_Id param_id, const char *text);
static void      open_edit(RN_Id param_id);
static bool      start_sleep(RN_Run *run);
static void      test_select_and_move(void);
static void      test_links(void);
static void      test_box_select_and_pan(void);
static void      test_params(void);
static void      test_reset_and_fine_drag(void);
static void      test_dropdown(void);
static void      test_typing(void);
static void      test_menu(void);
static void      test_loops(void);
static void      test_displays(void);
static void      test_copy(void);
static void      test_escape(void);
static void      test_number_bar(void);
static void      test_overlap(void);
static void      test_remove(void);
// >>>

// helpers <<<
static void frame(void) // <<<
{
   // one frame, keys and clicks only last for one
   rn_view_update(&draw, graph);
   rn_ui_update(&draw, graph);
   mock_is_left_pressed   = false;
   mock_is_left_released  = false;
   mock_is_middle_pressed = false;
   mock_is_right_pressed  = false;
   mock_key_pressed       = 0;
   mock_wheel             = 0;
   mock_now              += 0.033;
} // >>>

static void move_to(float x, float y) // <<<
{
   mock_mouse_pos = (Vector2){x, y};
   frame();
} // >>>

static void press(float x, float y) // <<<
{
   mock_mouse_pos       = (Vector2){x, y};
   mock_is_left_pressed = true;
   mock_is_left_down    = true;
   frame();
} // >>>

static void release(void) // <<<
{
   mock_is_left_released = true;
   mock_is_left_down     = false;
   frame();
} // >>>

static void click(float x, float y, bool is_ctrl) // <<<
{
   // a second later, so that two clicks are no double click
   mock_is_ctrl_down = is_ctrl;
   press(x, y);
   mock_is_ctrl_down = false;
   release();
   mock_now += 1.0;
} // >>>

static void press_key(int key) // <<<
{
   mock_key_pressed = key;
   frame();
} // >>>

static void type_chars(const int *chars) // <<<
{
   mock_typed_chars = chars;
   frame();
   mock_typed_chars = NULL;
} // >>>

static void right_click(float x, float y) // <<<
{
   mock_mouse_pos        = (Vector2){x, y};
   mock_is_right_pressed = true;
   frame();
} // >>>

static RN_Node * get_node(RN_Id node_id) // <<<
{
   return rn_graph_get_node(graph, node_id);
} // >>>

static bool is_selected(RN_Id node_id) // <<<
{
   return rn_view_is_node_selected(view, node_id);
} // >>>

static Rectangle get_value_rec(RN_Id param_id) // <<<
{
   return rn_view_get_param_layout(view, param_id)->value_rec;
} // >>>

static bool is_number(RN_Id param_id, float value) // <<<
{
   return fabsf(rn_param_get_number(graph, param_id) - value) < 0.0001f;
} // >>>

static bool is_text(RN_Id param_id, const char *text) // <<<
{
   return strcmp(rn_param_get_text(graph, param_id), text) == 0;
} // >>>

static void open_edit(RN_Id param_id) // <<<
{
   Rectangle rec = get_value_rec(param_id);
   press(rec.x + 20, rec.y + 5);
   release();
} // >>>

static bool start_sleep(RN_Run *run) // <<<
{
   const char *args[] = {"sleep", "30"};
   return rn_run_start_command(run, args, 2, NULL, NULL);
} // >>>
// >>>

static void test_select_and_move(void) // <<<
{
   click(50, 10, false);
   CHECK(is_selected(a) && (view->selection_count == 1));
   click(350, 10, true);
   CHECK(is_selected(a) && is_selected(b) && (view->selection_count == 2));

   // a group moves together, also when zoomed, only after a few pixels
   view->zoom = 2;
   press(100, 20);
   move_to(102, 21);
   CHECK((get_node(a)->x == 0) && (get_node(b)->x == 300));
   move_to(120, 20);
   move_to(140, 40);
   CHECK((get_node(a)->x == 20) && (get_node(a)->y == 10) && (get_node(b)->x == 320) && (get_node(b)->y == 10) && (get_node(c)->x == 600));
   release();
   mock_now += 1;
   CHECK((view->selection_count == 2) && (ui->state == RN_UI_IDLE));
   view->zoom = 1;

   // ctrl click deselects, a plain click selects only the one
   click(350, 20, true);
   CHECK(is_selected(a) && !is_selected(b));
   click(350, 20, true);
   CHECK(view->selection_count == 2);
   click(50, 20, false);
   CHECK(is_selected(a) && (view->selection_count == 1));

   // ctrl drag on a selected node keeps it selected
   mock_is_ctrl_down = true;
   press(50, 20);
   move_to(80, 20);
   mock_is_ctrl_down = false;
   release();
   mock_now += 1;
   CHECK(is_selected(a) && (get_node(a)->x == 50));

   // a double click closes and opens, not with ctrl or after a drag
   press(100, 20); release(); press(100, 20); release();
   CHECK(get_node(a)->is_closed);
   mock_now += 1;
   press(100, 20); release(); press(100, 20); release();
   CHECK(!get_node(a)->is_closed);
   mock_now += 1;
   mock_is_ctrl_down = true;
   press(100, 20); release(); press(100, 20); release();
   mock_is_ctrl_down = false;
   CHECK(!get_node(a)->is_closed);
   mock_now += 1;
   press(100, 20); move_to(110, 20); release(); press(110, 20); release();
   CHECK(!get_node(a)->is_closed);
   mock_now += 1;

   // the background clears the selection
   click(250, 400, false);
   CHECK(view->selection_count == 0);
} // >>>

static void test_links(void) // <<<
{
   frame();
   a_out_pos  = rn_view_get_pin_pos(view, a_out);
   b_in_pos   = rn_view_get_pin_pos(view, b_in);
   c_text_pos = rn_view_get_pin_pos(view, c_text);
   c_in_pos   = rn_view_get_pin_pos(view, c_in);

   // snapping only to pins that fit
   press(a_out_pos.x, a_out_pos.y);
   move_to(c_text_pos.x, c_text_pos.y);
   CHECK(ui->pin_hovered == RN_NO_ID);
   move_to(b_in_pos.x, b_in_pos.y);
   CHECK(ui->pin_hovered == b_in);
   release();
   CHECK(rn_pin_has_link(graph, b_in));

   // moving the end of a link
   press(b_in_pos.x, b_in_pos.y);
   move_to(b_in_pos.x, b_in_pos.y);
   CHECK(ui->pin_hovered == b_in);
   move_to(c_text_pos.x, c_text_pos.y);
   CHECK(ui->pin_hovered == RN_NO_ID);
   release();
   CHECK(rn_pin_has_link(graph, b_in) && !rn_pin_has_link(graph, c_text));

   press(b_in_pos.x, b_in_pos.y);
   move_to(c_in_pos.x, c_in_pos.y);
   CHECK(ui->pin_hovered == c_in);
   release();
   CHECK(!rn_pin_has_link(graph, b_in) && rn_pin_has_link(graph, c_in));

   // dropped on the background it is removed
   press(c_in_pos.x, c_in_pos.y);
   move_to(250, 400);
   release();
   CHECK(graph->link_count == 0);

   // one output, many inputs
   press(a_out_pos.x, a_out_pos.y); move_to(b_in_pos.x, b_in_pos.y); release();
   press(a_out_pos.x, a_out_pos.y); move_to(c_in_pos.x, c_in_pos.y); release();
   CHECK((graph->link_count == 2) && rn_pin_has_link(graph, b_in) && rn_pin_has_link(graph, c_in));
   press(b_in_pos.x, b_in_pos.y); move_to(250, 400); release();
   CHECK((graph->link_count == 1) && rn_pin_has_link(graph, c_in) && rn_pin_has_link(graph, a_out));
   press(a_out_pos.x, a_out_pos.y); move_to(b_in_pos.x, b_in_pos.y); release();
   press(a_out_pos.x, a_out_pos.y); move_to(b_in_pos.x, b_in_pos.y); release();
   CHECK(graph->link_count == 2);
} // >>>

static void test_box_select_and_pan(void) // <<<
{
   mock_now += 1;
   click(250, 400, false);
   Vector2 pan = view->pan;
   float   a_y = get_node(a)->y;

   // a at x 50, b at 320, c at 600
   press(500, 300);
   move_to(400, 200);
   CHECK((ui->state == RN_UI_SELECT) && (view->pan.x == pan.x));
   move_to(330, 15);
   release();
   CHECK(is_selected(b) && !is_selected(a) && !is_selected(c) && (ui->state == RN_UI_IDLE));
   mock_now += 1;

   // with ctrl it adds to the selection
   mock_is_ctrl_down = true; press(250, 300); mock_is_ctrl_down = false;
   move_to(60, 15);
   release();
   CHECK(is_selected(a) && is_selected(b) && (view->selection_count == 2));
   mock_now += 1;
   mock_is_ctrl_down = true; press(250, 300); mock_is_ctrl_down = false;
   release();
   CHECK(view->selection_count == 2);
   mock_now += 1;
   press(250, 300); move_to(260, 310); release();
   CHECK(view->selection_count == 0);
   mock_now += 1;
   press(250, 300); move_to(1000, -100); release();
   CHECK(!is_selected(a) && is_selected(b) && is_selected(c));
   mock_now += 1;

   // shift + left button or the middle button pan, also on top of nodes
   mock_is_shift_down = true; press(350, 20); mock_is_shift_down = false;
   move_to(380, 50);
   CHECK((ui->state == RN_UI_PAN) && (view->pan.x == pan.x + 30) && (view->pan.y == pan.y + 30));
   release();
   CHECK((ui->state == RN_UI_IDLE) && (view->selection_count == 2) && (get_node(a)->y == a_y));

   mock_mouse_pos         = (Vector2){400, 60};
   mock_is_middle_pressed = true;
   mock_is_middle_down    = true;
   frame();
   move_to(370, 30);
   CHECK(ui->state == RN_UI_PAN);
   mock_is_middle_down = false;
   frame();
   CHECK((ui->state == RN_UI_IDLE) && (view->pan.x == pan.x) && (view->pan.y == pan.y));

   // box selection with zoom and pan
   view->zoom = 2;
   view->pan  = (Vector2){-100, 0};
   frame();
   press(440, 400); move_to(660, 30); release();
   CHECK(is_selected(b) && !is_selected(a) && !is_selected(c));
   view->zoom = 1;
   view->pan  = pan;
   frame();
   mock_now += 1;
   click(250, 400, false);
   CHECK(view->selection_count == 0);
} // >>>

static void test_params(void) // <<<
{
   RN_Id node_id = rn_graph_add_node(graph, "p", "p");
   rn_node_set_pos(graph, node_id, (Vector2){100, 300});
   RN_Id in0    = rn_node_add_pin(graph, node_id, "i", RN_PIN_DIR_INPUT,  RN_PIN_IMAGE);
   RN_Id in1    = rn_node_add_pin(graph, node_id, "i", RN_PIN_DIR_INPUT,  RN_PIN_IMAGE);
   RN_Id out0   = rn_node_add_pin(graph, node_id, "o", RN_PIN_DIR_OUTPUT, RN_PIN_IMAGE);
   RN_Id number = rn_node_add_param_number(graph, node_id, "n", 5, 0, 10, 0.5f);
   RN_Id flag   = rn_node_add_param_bool(graph, node_id, "b", false);
   RN_Id mask   = rn_node_add_pin(graph, node_id, "m", RN_PIN_DIR_INPUT, RN_PIN_IMAGE);
   CHECK(rn_node_add_param_bool(graph, 999, "x", 1) == RN_NO_ID);
   CHECK(rn_node_add_param_number(graph, 999, "x", 1, 0, 1, 1) == RN_NO_ID);
   CHECK(graph->param_count == 2);
   frame();

   // rows: pins first, then params, then the pin added later
   #define PIN_Y(p) (rn_view_get_pin_pos(view, p).y - 300)
   CHECK((PIN_Y(in0) == PIN_Y(out0)) && (PIN_Y(in1) == PIN_Y(in0) + 24) && (PIN_Y(mask) == PIN_Y(in0) + 96));
   CHECK(get_node(node_id)->height == 21 + (5 * 24) + 10);

   Rectangle number_rec = get_value_rec(number);
   Rectangle flag_rec   = get_value_rec(flag);
   float     x          = number_rec.x + 20;
   float     y          = number_rec.y + 5;
   CHECK((number_rec.y > 300 + PIN_Y(in1)) && (flag_rec.y > number_rec.y) && (flag_rec.y < 300 + PIN_Y(mask)));
   CHECK(number_rec.x + number_rec.width == 100 + get_node(node_id)->width - 10);

   // dragging a number, limited to min and max, the node doesn't move
   int selection_count = view->selection_count;
   press(x, y);
   CHECK(ui->state == RN_UI_PARAM);
   move_to(x + 3, y);
   CHECK(rn_param_get_number(graph, number) == 5);
   move_to(x + 10, y);
   CHECK(rn_param_get_number(graph, number) == 5);
   move_to(x + 16, y);
   CHECK(rn_param_get_number(graph, number) == 6.5f);
   move_to(x + 300, y);
   CHECK(rn_param_get_number(graph, number) == 10);
   move_to(x - 300, y);
   CHECK(rn_param_get_number(graph, number) == 0);
   move_to(x + 10, y);
   release();
   CHECK((rn_param_get_number(graph, number) == 5) && (ui->state == RN_UI_IDLE));
   CHECK((get_node(node_id)->x == 100) && (view->selection_count == selection_count));

   // a bool changes on release, not after a drag away
   press(flag_rec.x + 5, flag_rec.y + 5);
   CHECK(!rn_param_get_bool(graph, flag));
   release();
   CHECK(rn_param_get_bool(graph, flag));
   press(flag_rec.x + 5, flag_rec.y + 5);
   move_to(flag_rec.x + 5, 600);
   release();
   CHECK(rn_param_get_bool(graph, flag));

   // as many decimals as the step needs
   RN_Param *param = rn_graph_get_param(graph, number);
   CHECK(strcmp(rn_param_format_number(param, 2), "2.0") == 0);
   param->step = 0.25f;
   CHECK(strcmp(rn_param_format_number(param, 2), "2.00") == 0);
   param->step = 0.01f;
   CHECK(strcmp(rn_param_format_number(param, 0.5f), "0.50") == 0);
   param->step = 5;
   CHECK(strcmp(rn_param_format_number(param, 5), "5") == 0);

   // wrong types are ignored
   rn_param_set_number(graph, flag, 3);
   rn_param_set_bool(graph, number, true);
   CHECK((rn_param_get_number(graph, flag) == 0) && !rn_param_get_bool(graph, number));
   rn_param_set_number(graph, number, 99);
   CHECK(rn_param_get_number(graph, number) == 10);

   // closed nodes show no params
   get_node(node_id)->is_closed = true;
   frame();
   CHECK(PIN_Y(mask) == PIN_Y(in0) + 28);
   CHECK(rn_param_get_at_pos(&draw, graph, node_id, (Vector2){flag_rec.x + 5, flag_rec.y + 5}) == RN_NO_ID);
   get_node(node_id)->is_closed = false;
   frame();
   #undef PIN_Y

   // removed while it is dragged
   press(x, y);
   move_to(x + 9, y);
   rn_graph_remove_node(graph, node_id);
   CHECK((graph->param_count == 0) && (graph->node_count == 3));
   frame();
   CHECK(ui->state == RN_UI_IDLE);
   release();
   mock_now += 1;
} // >>>

static void test_reset_and_fine_drag(void) // <<<
{
   RN_Id node_id = rn_graph_add_node(graph, "p", "p");
   rn_node_set_pos(graph, node_id, (Vector2){100, 300});
   RN_Id whole = rn_node_add_param_number(graph, node_id, "w", 50, 0, 100, 1);
   RN_Id fine  = rn_node_add_param_number(graph, node_id, "f", 0.5f, 0, 1, 0.01f);
   RN_Id flag  = rn_node_add_param_bool(graph, node_id, "b", true);
   RN_Id big   = rn_node_add_param_number(graph, node_id, "t", 50, 0, 100, 20);
   frame();
   frame();

   #define FORMATTED(p) rn_param_format_number(rn_graph_get_param(graph, p), rn_param_get_number(graph, p))
   float   x   = get_value_rec(whole).x + 20;
   float   y   = get_value_rec(whole).y + 5;
   Vector2 pan = view->pan;

   // alt click resets
   press(x, y); move_to(x + 10, y); move_to(x + 30, y); release();
   CHECK(is_number(whole, 60));
   mock_is_alt_down = true;
   press(x, y);
   CHECK(is_number(whole, 50));
   mock_is_alt_down = false;
   release();
   CHECK(is_number(whole, 50) && (ui->state == RN_UI_IDLE) && !get_node(node_id)->is_closed);

   // a double click on a number edits it instead of closing the node
   press(x, y); release(); press(x, y); release();
   CHECK(!get_node(node_id)->is_closed && is_number(whole, 50) && (ui->state == RN_UI_EDIT));
   press_key(KEY_ESCAPE);
   CHECK(ui->state == RN_UI_IDLE);
   mock_now += 1;

   // shift: steps of a tenth, whole numbers stay whole
   mock_is_shift_down = true;
   press(x, y);
   CHECK(ui->state == RN_UI_PARAM);
   move_to(x + 10, y);
   move_to(x + 24, y);
   CHECK(is_number(whole, 51) && (strcmp(FORMATTED(whole), "51") == 0));
   move_to(x + 50, y);
   CHECK(is_number(whole, 52));
   mock_is_shift_down = false;
   release();
   CHECK(view->pan.x == pan.x);
   rn_param_reset(graph, whole);

   Rectangle big_rec = get_value_rec(big);
   mock_is_shift_down = true;
   press(big_rec.x + 20, big_rec.y + 5);
   move_to(big_rec.x + 30, big_rec.y + 5);
   move_to(big_rec.x + 32, big_rec.y + 5);
   CHECK(is_number(big, 52));
   release();
   mock_is_shift_down = false;

   // switching shift while dragging continues from the current value
   x = get_value_rec(fine).x + 20;
   y = get_value_rec(fine).y + 5;
   mock_is_shift_down = true;
   press(x, y);
   move_to(x + 10, y);
   move_to(x + 16, y);
   CHECK(is_number(fine, 0.503f) && (strcmp(FORMATTED(fine), "0.503") == 0));
   mock_is_shift_down = false;
   move_to(x + 16, y);
   CHECK(is_number(fine, 0.503f));
   move_to(x + 20, y);
   CHECK(is_number(fine, 0.523f));
   mock_is_shift_down = true;
   move_to(x + 20, y);
   CHECK(is_number(fine, 0.523f));
   move_to(x + 22, y);
   CHECK(is_number(fine, 0.524f));
   mock_is_shift_down = false;
   release();
   mock_is_alt_down = true;
   press(x, y);
   release();
   mock_is_alt_down = false;
   CHECK(is_number(fine, 0.5f) && (strcmp(FORMATTED(fine), "0.50") == 0));
   #undef FORMATTED

   // shift on a bool or on the node pans
   Rectangle flag_rec = get_value_rec(flag);
   mock_is_shift_down = true;
   press(flag_rec.x + 5, flag_rec.y + 5);
   CHECK(ui->state == RN_UI_PAN);
   release();
   mock_is_shift_down = false;
   rn_param_set_bool(graph, flag, false);
   rn_param_reset(graph, flag);
   CHECK(rn_param_get_bool(graph, flag));
   rn_param_reset(graph, 999);

   mock_is_shift_down = true;
   press(120, 305);
   CHECK(ui->state == RN_UI_PAN);
   release();
   mock_is_shift_down = false;
   rn_graph_remove_node(graph, node_id);
   mock_now += 1;
   frame();
} // >>>

static void test_dropdown(void) // <<<
{
   static const char *items[] = {"A", "B", "C"};

   RN_Id node_id = rn_graph_add_node(graph, "p", "p");
   rn_node_set_pos(graph, node_id, (Vector2){100, 300});
   RN_Id select = rn_node_add_param_select(graph, node_id, "s", items, 3, 1);
   RN_Id number = rn_node_add_param_number(graph, node_id, "n", 5, 0, 10, 1);
   frame();
   frame();
   CHECK(rn_node_add_param_select(graph, node_id, "x", items, 0, 0) == RN_NO_ID);
   CHECK(rn_node_add_param_select(graph, node_id, "x", NULL, 3, 0)  == RN_NO_ID);
   CHECK(rn_node_add_param_select(graph, 999,     "x", items, 3, 0) == RN_NO_ID);

   #define ITEM_REC(i) rn_param_calc_item_rec(&draw, rn_graph_get_param(graph, select), i)
   Rectangle rec = get_value_rec(select);
   float     x   = rec.x + 9;
   CHECK((rn_param_get_select(graph, select) == 1) && (ITEM_REC(0).y == rec.y + 20) && (ITEM_REC(2).y == rec.y + 60));

   // open, hover, choose
   open_edit(select);
   CHECK((ui->state == RN_UI_DROPDOWN) && (ui->item_hovered == -1));
   move_to(x, ITEM_REC(2).y + 5);
   CHECK((ui->item_hovered == 2) && (rn_param_get_select(graph, select) == 1));
   press(x, ITEM_REC(2).y + 5);
   release();
   CHECK((rn_param_get_select(graph, select) == 2) && (ui->state == RN_UI_IDLE));

   // item 0 covers the number below, the number doesn't get the click
   open_edit(select);
   press(x, ITEM_REC(0).y + 10);
   CHECK(rn_param_get_select(graph, select) == 0);
   move_to(x + 40, ITEM_REC(0).y + 10);
   release();
   CHECK(is_number(number, 5) && (ui->state == RN_UI_IDLE));

   // closing without a change: outside, on itself, Escape
   open_edit(select);
   press(250, 550);
   CHECK((ui->state == RN_UI_IDLE) && (rn_param_get_select(graph, select) == 0));
   release();
   open_edit(select);
   press(x, rec.y + 5);
   release();
   CHECK((ui->state == RN_UI_IDLE) && (rn_param_get_select(graph, select) == 0));
   open_edit(select);
   press_key(KEY_ESCAPE);
   CHECK((ui->state == RN_UI_IDLE) && (rn_param_get_select(graph, select) == 0));

   // Delete doesn't remove the node while it is open
   open_edit(select);
   int node_count = graph->node_count;
   press_key(KEY_DELETE);
   CHECK((graph->node_count == node_count) && (ui->state == RN_UI_DROPDOWN));
   press_key(KEY_ESCAPE);

   // alt click resets
   mock_is_alt_down = true;
   press(x, rec.y + 5);
   mock_is_alt_down = false;
   CHECK((rn_param_get_select(graph, select) == 1) && (ui->state == RN_UI_IDLE));
   release();

   rn_param_set_select(graph, select, 3);
   rn_param_set_select(graph, select, -1);
   CHECK((rn_param_get_select(graph, select) == 1) && (rn_param_get_select(graph, number) == -1) && !rn_param_get_bool(graph, select));

   // near the bottom of the window it opens upwards
   get_node(node_id)->y = 530;
   frame();
   rec = get_value_rec(select);
   CHECK((ITEM_REC(2).y + 20 == rec.y) && (ITEM_REC(0).y == rec.y - 60));
   open_edit(select);
   press(x, ITEM_REC(0).y + 5);
   release();
   CHECK(rn_param_get_select(graph, select) == 0);
   #undef ITEM_REC

   // removed while open
   get_node(node_id)->y = 300;
   frame();
   open_edit(select);
   rn_graph_remove_node(graph, node_id);
   frame();
   CHECK(ui->state == RN_UI_IDLE);
   mock_now += 1;
} // >>>

static void test_typing(void) // <<<
{
   RN_Id node_id = rn_graph_add_node(graph, "p", "p");
   rn_node_set_pos(graph, node_id, (Vector2){100, 300});
   RN_Id text   = rn_node_add_param_text(graph, node_id, "t", "in.png");
   RN_Id number = rn_node_add_param_number(graph, node_id, "n", 5, 0, 100, 1);
   rn_node_add_param_bool(graph, node_id, "b", false);
   RN_Id fine   = rn_node_add_param_number(graph, node_id, "f", 0.5f, 0, 1, 0.01f);
   RN_Id text2  = rn_node_add_param_text(graph, node_id, "t2", NULL);
   frame();
   frame();

   // typing, cursor keys, Enter takes it over
   open_edit(text);
   CHECK((ui->state == RN_UI_EDIT) && (ui->text_anchor == 0) && (ui->text_cursor == 6));
   type_chars((const int[]){'a', 'b', 0xE4, 'c', 0});
   CHECK((strcmp(ui->text_buffer, "ab\xC3\xA4" "c") == 0) && is_text(text, "in.png"));
   press_key(KEY_LEFT);
   press_key(KEY_BACKSPACE);
   CHECK((strcmp(ui->text_buffer, "abc") == 0) && (ui->text_cursor == 2));
   press_key(KEY_ENTER);
   CHECK(is_text(text, "abc") && (ui->state == RN_UI_IDLE));

   // Delete and Backspace don't remove the node, Escape keeps the old text
   int node_count = graph->node_count;
   open_edit(text);
   press_key(KEY_DELETE);
   CHECK((ui->text_buffer[0] == 0) && (graph->node_count == node_count));
   press_key(KEY_BACKSPACE);
   press_key(KEY_ESCAPE);
   CHECK(is_text(text, "abc") && (ui->state == RN_UI_IDLE) && (graph->node_count == node_count));

   // numbers: only number characters, limited, rounded to the step, wrong ones keep the value
   open_edit(number);
   type_chars((const int[]){'4', 'x', '2', 0});
   CHECK(strcmp(ui->text_buffer, "42") == 0);
   press_key(KEY_ENTER);
   CHECK(is_number(number, 42));
   open_edit(number);
   type_chars((const int[]){'7', '.', '6', 0});
   press_key(KEY_ENTER);
   CHECK(is_number(number, 8));
   open_edit(number);
   type_chars((const int[]){'9', '9', '9', 0});
   press_key(KEY_ENTER);
   CHECK(is_number(number, 100));
   open_edit(number);
   type_chars((const int[]){'-', '-', 0});
   press_key(KEY_ENTER);
   CHECK(is_number(number, 100));
   open_edit(number);
   press_key(KEY_BACKSPACE);
   press_key(KEY_ENTER);
   CHECK(is_number(number, 100));

   // a comma works too, an unchanged text keeps all decimals
   open_edit(fine);
   type_chars((const int[]){'0', ',', '2', '5', 0});
   press_key(KEY_KP_ENTER);
   CHECK(is_number(fine, 0.25f));
   rn_param_set_number(graph, fine, 0.12345f);
   open_edit(fine);
   press_key(KEY_ENTER);
   CHECK(is_number(fine, 0.12345f));

   // Tab goes to the next number or text, Shift+Tab back
   open_edit(text);
   press_key(KEY_TAB);
   CHECK((ui->param_clicked == number) && (ui->state == RN_UI_EDIT));
   type_chars((const int[]){'3', 0});
   press_key(KEY_TAB);
   CHECK(is_number(number, 3) && (ui->param_clicked == fine));
   press_key(KEY_TAB);
   CHECK(ui->param_clicked == text2);
   press_key(KEY_TAB);
   CHECK(ui->param_clicked == text);
   mock_is_shift_down = true;
   press_key(KEY_TAB);
   mock_is_shift_down = false;
   CHECK(ui->param_clicked == text2);
   press_key(KEY_ESCAPE);

   // copy, paste, cut, select all, line ends are removed
   open_edit(text);
   mock_is_ctrl_down = true; press_key(KEY_C); mock_is_ctrl_down = false;
   CHECK(strcmp(mock_clipboard, "abc") == 0);
   press_key(KEY_RIGHT);
   CHECK((ui->text_cursor == 3) && (ui->text_anchor == 3));
   mock_is_ctrl_down = true; press_key(KEY_V); mock_is_ctrl_down = false;
   CHECK(strcmp(ui->text_buffer, "abcabc") == 0);
   mock_is_shift_down = true; press_key(KEY_LEFT); press_key(KEY_LEFT); mock_is_shift_down = false;
   mock_is_ctrl_down = true; press_key(KEY_X); mock_is_ctrl_down = false;
   CHECK((strcmp(ui->text_buffer, "abca") == 0) && (strcmp(mock_clipboard, "bc") == 0));
   strcpy(mock_clipboard, "x\ny\tz");
   mock_is_ctrl_down = true; press_key(KEY_A); press_key(KEY_V); mock_is_ctrl_down = false;
   CHECK(strcmp(ui->text_buffer, "xyz") == 0);

   // a click on another param takes the text over
   Rectangle number_rec = get_value_rec(number);
   press(number_rec.x + 20, number_rec.y + 5);
   CHECK(is_text(text, "xyz") && (ui->state == RN_UI_PARAM));
   release();
   CHECK((ui->state == RN_UI_EDIT) && (ui->param_clicked == number));
   press_key(KEY_ESCAPE);

   // long texts scroll, the mouse moves the cursor and selects
   rn_param_set_text(graph, text, "/Users/somebody/pictures/holiday/img_0001.png");
   Rectangle text_rec = get_value_rec(text);
   open_edit(text);
   frame();
   CHECK((ui->text_scroll > 0) && ((ui->text_cursor - ui->text_scroll) * 8 <= text_rec.width - 12));
   press_key(KEY_HOME);
   CHECK((ui->text_scroll == 0) && (ui->text_cursor == 0));
   press(text_rec.x + 6 + 17, text_rec.y + 5);
   CHECK(ui->text_cursor == 2);
   move_to(text_rec.x + 6 + 41, text_rec.y + 5);
   CHECK((ui->text_cursor == 5) && (ui->text_anchor == 2));
   release();
   move_to(text_rec.x + 6, text_rec.y + 5);
   CHECK(ui->text_cursor == 5);
   press_key(KEY_ESCAPE);

   // texts are limited to RN_TEXT_MAX
   memset(mock_clipboard, 'a', 3000);
   mock_clipboard[3000] = 0;
   open_edit(text2);
   mock_is_ctrl_down = true; press_key(KEY_V); press_key(KEY_V); mock_is_ctrl_down = false;
   CHECK(strlen(ui->text_buffer) == RN_TEXT_MAX - 1);
   press_key(KEY_END);
   type_chars((const int[]){'b', 0});
   press_key(KEY_ENTER);
   CHECK(strlen(rn_param_get_text(graph, text2)) == RN_TEXT_MAX - 1);

   // alt click resets
   mock_is_alt_down = true;
   press(text_rec.x + 20, text_rec.y + 5);
   mock_is_alt_down = false;
   release();
   CHECK(is_text(text, "in.png") && (ui->state == RN_UI_IDLE));
   rn_param_reset(graph, text2);
   CHECK(is_text(text2, "") && (rn_param_get_text(graph, number) == NULL));

   // removed while it is edited
   open_edit(text);
   type_chars((const int[]){'q', 0});
   rn_graph_remove_node(graph, node_id);
   frame();
   CHECK(ui->state == RN_UI_IDLE);
   mock_now += 1;
} // >>>

static void test_menu(void) // <<<
{
   #define SELECTED() ((ui->menu_row_selected < 0) ? "-" : ui->menu_rows[ui->menu_row_selected].text)

   RN_Pool *pool       = rn_pool_new();
   int      node_count = graph->node_count;
   click(250, 550, false);

   // no menu without a pool or without types
   right_click(250, 400);
   CHECK(ui->state == RN_UI_IDLE);
   draw.pool = pool;
   right_click(250, 400);
   CHECK(ui->state == RN_UI_IDLE);

   rn_pool_add_type(pool, "load", "Load Image", "IO");
   rn_pool_add_type(pool, "blur", "Blur", "Filter");
   rn_pool_add_type(pool, "save", "Save Image", "IO");
   RN_Id sharpen = rn_pool_add_type(pool, "sharp", "Sharpen", "Filter");
   rn_pool_add_type(pool, "x", NULL, NULL);
   rn_type_add_pin(pool, sharpen, "Image", RN_PIN_DIR_INPUT, RN_PIN_IMAGE);

   // categories in the order they were added, keys skip the titles
   right_click(250, 400);
   CHECK((ui->state == RN_UI_MENU) && (ui->menu_row_count == 8));
   CHECK((strcmp(ui->menu_rows[0].text, "IO") == 0) && (strcmp(ui->menu_rows[2].text, "Save Image") == 0));
   CHECK((strcmp(ui->menu_rows[3].text, "Filter") == 0) && (strcmp(ui->menu_rows[6].text, "Other") == 0));
   CHECK(strcmp(SELECTED(), "Load Image") == 0);
   press_key(KEY_UP);
   CHECK(strcmp(SELECTED(), "Load Image") == 0);
   press_key(KEY_DOWN);
   press_key(KEY_DOWN);
   CHECK(strcmp(SELECTED(), "Blur") == 0);
   press_key(KEY_UP);
   CHECK(strcmp(SELECTED(), "Save Image") == 0);
   press_key(KEY_ESCAPE);
   CHECK((ui->state == RN_UI_IDLE) && (graph->node_count == node_count));

   // search, Enter adds the node where the menu was opened, also with zoom and pan
   view->zoom = 2;
   view->pan  = (Vector2){-100, -50};
   right_click(240, 400);
   CHECK(ui->state == RN_UI_MENU);
   type_chars((const int[]){'S', 'H', 'A', 0});
   CHECK((ui->menu_row_count == 2) && (strcmp(SELECTED(), "Sharpen") == 0));
   press_key(KEY_ENTER);
   RN_Node *added = &graph->nodes[graph->node_count - 1];
   CHECK((graph->node_count == node_count + 1) && (strcmp(added->label, "Sharpen") == 0));
   CHECK((added->x == 170) && (added->y == 225) && is_selected(added->id) && (view->selection_count == 1));
   CHECK(rn_node_get_pin_id(graph, added->id, "Image", RN_PIN_DIR_INPUT) != RN_NO_ID);
   frame();
   rn_graph_remove_node(graph, added->id);
   view->zoom = 1;
   view->pan  = (Vector2){0, 0};
   frame();

   // nothing found
   right_click(250, 400);
   type_chars((const int[]){'q', 'q', 0});
   CHECK((ui->menu_row_count == 0) && (ui->menu_row_selected == -1));
   press_key(KEY_ENTER);
   CHECK((graph->node_count == node_count) && (ui->state == RN_UI_MENU));
   press_key(KEY_BACKSPACE);
   press_key(KEY_BACKSPACE);
   CHECK((ui->menu_row_count == 8) && (strcmp(SELECTED(), "Load Image") == 0));

   // the mouse selects, a title does nothing, a click adds
   Rectangle blur_rec  = rn_ui_calc_menu_row_rec(&draw, 4);
   Rectangle title_rec = rn_ui_calc_menu_row_rec(&draw, 0);
   move_to(blur_rec.x + 20, blur_rec.y + 5);
   CHECK(strcmp(SELECTED(), "Blur") == 0);
   press_key(KEY_DOWN);
   CHECK(strcmp(SELECTED(), "Sharpen") == 0);
   press(title_rec.x + 20, title_rec.y + 5);
   release();
   CHECK((ui->state == RN_UI_MENU) && (graph->node_count == node_count));
   press(blur_rec.x + 20, blur_rec.y + 5);
   release();
   CHECK((ui->state == RN_UI_IDLE) && (graph->node_count == node_count + 1) && (strcmp(graph->nodes[node_count].label, "Blur") == 0));
   CHECK((graph->nodes[node_count].x == 250) && (graph->nodes[node_count].y == 400));
   rn_graph_remove_node(graph, graph->nodes[node_count].id);
   frame();

   // a click outside closes it, a right click outside opens it there
   right_click(250, 300);
   press(30, 580);
   CHECK(ui->state == RN_UI_IDLE);
   release();
   right_click(250, 300);
   right_click(30, 400);
   CHECK((ui->state == RN_UI_MENU) && (ui->menu_pos.x == 30));
   press_key(KEY_ESCAPE);

   // it stays inside the window
   right_click(790, 595);
   Rectangle menu_rec = rn_ui_calc_menu_rec(&draw);
   CHECK((menu_rec.x + menu_rec.width <= 800) && (menu_rec.y + menu_rec.height <= 600) && (menu_rec.x > 500));
   press_key(KEY_ESCAPE);

   // not on a node
   right_click(get_node(b)->x + 60, get_node(b)->y + 8);
   CHECK(ui->state == RN_UI_IDLE);

   // many rows scroll with the keys and the mock_wheel
   for (int i = 0; i < 30; i++)
   {
      rn_pool_add_type(pool, TextFormat("m%d", i), NULL, "Many");
   }
   right_click(250, 200);
   CHECK(ui->menu_row_count == 39);
   for (int i = 0; i < 40; i++) press_key(KEY_DOWN);
   CHECK((strcmp(SELECTED(), "m29") == 0) && (ui->menu_scroll == 27));
   for (int i = 0; i < 40; i++) press_key(KEY_UP);
   CHECK((strcmp(SELECTED(), "Load Image") == 0) && (ui->menu_scroll == 0));
   mock_wheel = -5;
   frame();
   CHECK(ui->menu_scroll == 5);
   mock_wheel = -500;
   frame();
   CHECK(ui->menu_scroll == 27);
   mock_wheel = 500;
   frame();
   CHECK(ui->menu_scroll == 0);
   menu_rec = rn_ui_calc_menu_rec(&draw);
   CHECK(menu_rec.y + menu_rec.height <= 600);
   press_key(KEY_ESCAPE);

   draw.pool = NULL;
   rn_pool_free(pool);
   CHECK(graph->node_count == node_count);
   mock_now += 1;
   #undef SELECTED
} // >>>

static void test_loops(void) // <<<
{
   // links that would make a loop can't be made with the mouse
   RN_Id node_a = rn_graph_add_node(graph, "p", "p");
   RN_Id node_b = rn_graph_add_node(graph, "p", "p");
   rn_node_set_pos(graph, node_a, (Vector2){100, 300});
   rn_node_set_pos(graph, node_b, (Vector2){400, 300});
   RN_Id a_in      = rn_node_add_pin(graph, node_a, "i", RN_PIN_DIR_INPUT,  RN_PIN_IMAGE);
   RN_Id a_out2    = rn_node_add_pin(graph, node_a, "o", RN_PIN_DIR_OUTPUT, RN_PIN_IMAGE);
   RN_Id b_in2     = rn_node_add_pin(graph, node_b, "i", RN_PIN_DIR_INPUT,  RN_PIN_IMAGE);
   RN_Id b_out2    = rn_node_add_pin(graph, node_b, "o", RN_PIN_DIR_OUTPUT, RN_PIN_IMAGE);
   frame();
   frame();

   #define PIN_POS(p) rn_view_get_pin_pos(view, p)
   int link_count = graph->link_count;
   press(PIN_POS(a_out2).x, PIN_POS(a_out2).y);
   move_to(PIN_POS(b_in2).x, PIN_POS(b_in2).y);
   CHECK(ui->pin_hovered == b_in2);
   release();
   CHECK(graph->link_count == link_count + 1);

   press(PIN_POS(b_out2).x, PIN_POS(b_out2).y);
   move_to(PIN_POS(a_in).x, PIN_POS(a_in).y);
   CHECK(ui->pin_hovered == RN_NO_ID);
   release();
   CHECK((graph->link_count == link_count + 1) && !rn_pin_has_link(graph, a_in));

   press(PIN_POS(a_out2).x, PIN_POS(a_out2).y);
   move_to(PIN_POS(a_in).x, PIN_POS(a_in).y);
   CHECK(ui->pin_hovered == RN_NO_ID);
   release();
   CHECK(graph->link_count == link_count + 1);

   press(PIN_POS(b_in2).x, PIN_POS(b_in2).y);
   move_to(PIN_POS(a_in).x, PIN_POS(a_in).y);
   CHECK(ui->pin_hovered == RN_NO_ID);
   release();
   CHECK(rn_pin_has_link(graph, b_in2) && !rn_pin_has_link(graph, a_in));
   #undef PIN_POS

   rn_graph_remove_node(graph, node_a);
   rn_graph_remove_node(graph, node_b);
   frame();
   mock_now += 1;
} // >>>

static void test_displays(void) // <<<
{
   RN_Id node_id = rn_graph_add_node(graph, "p", "p");
   rn_node_set_pos(graph, node_id, (Vector2){100, 300});
   RN_Id in0   = rn_node_add_pin(graph, node_id, "i", RN_PIN_DIR_INPUT, RN_PIN_ANY);
   RN_Id image = rn_node_add_display_image(graph, node_id, "im", 250, 4);
   rn_node_add_param_bool(graph, node_id, "b", false);
   RN_Id text  = rn_node_add_display_text(graph, node_id, "tx", 100, 2);
   RN_Id in9   = rn_node_add_pin(graph, node_id, "k", RN_PIN_DIR_INPUT, RN_PIN_ANY);
   frame();
   frame();

   // displays are as wide as the widest, over the whole node, and as high as their rows
   Rectangle image_rec = get_value_rec(image);
   Rectangle text_rec  = get_value_rec(text);
   CHECK((get_node(node_id)->width == 270) && (get_node(node_id)->height == 21 + (9 * 24) + 10));
   CHECK((image_rec.width == 250) && (image_rec.height == 20 + (3 * 24)));
   CHECK((text_rec.y == image_rec.y + (5 * 24)) && (text_rec.width == 250) && (text_rec.height == 44));
   CHECK(rn_view_get_pin_pos(view, in9).y == rn_view_get_pin_pos(view, in0).y + (8 * 24));

   // dragging a display moves the node
   press(image_rec.x + 30, image_rec.y + 30);
   CHECK(ui->state == RN_UI_MOVE);
   move_to(image_rec.x + 50, image_rec.y + 30);
   release();
   CHECK((get_node(node_id)->x == 120) && (ui->state == RN_UI_IDLE));

   // wrapped text: at spaces, inside long words, at line ends, cut at the bottom
   Rectangle rec = {0, 0, 80, 200};
   CHECK(rn_text_draw_wrapped(&draw, "aaaa bbbb cccc",        rec, RED, true) == 2 * 17.5f);
   CHECK(rn_text_draw_wrapped(&draw, "abcdefghijklmnopqrstu", rec, RED, true) == 3 * 17.5f);
   CHECK(rn_text_draw_wrapped(&draw, "a\nb\n\nc",             rec, RED, true) == 4 * 17.5f);
   CHECK(rn_text_draw_wrapped(&draw, "",                      rec, RED, true) == 0);
   rec.width = 1;
   CHECK(rn_text_draw_wrapped(&draw, "abc", rec, RED, true) == 3 * 17.5f);
   rec.height = 20;
   CHECK(rn_text_draw_wrapped(&draw, "a\nb\nc", rec, RED, true) == 17.5f);

   rn_graph_remove_node(graph, node_id);
   frame();
   mock_now += 1;
} // >>>

static void test_copy(void) // <<<
{
   // a click on a text display copies it
   RN_Id node_id = rn_graph_add_node(graph, "p", "p");
   rn_node_set_pos(graph, node_id, (Vector2){100, 300});
   RN_Id text = rn_node_add_display_text(graph, node_id, "tx", 150, 3);
   frame();
   frame();
   rn_view_clear_selection(view);

   Rectangle rec = get_value_rec(text);
   float     x   = rec.x + 20;
   float     y   = rec.y + 20;

   // an empty one selects the node
   strcpy(mock_clipboard, "old");
   click(x, y, false);
   CHECK((strcmp(mock_clipboard, "old") == 0) && is_selected(node_id));
   rn_view_clear_selection(view);

   // results are no change of the graph
   int change_count = graph->change_count;
   rn_param_set_text(graph, text, "magick 'a b'");
   CHECK(change_count == graph->change_count);

   click(x, y, false);
   CHECK((strcmp(mock_clipboard, "magick 'a b'") == 0) && !is_selected(node_id) && (ui->param_copied == text) && (ui->state == RN_UI_IDLE));

   // a double click doesn't close the node
   strcpy(mock_clipboard, "old");
   mock_now -= 0.9;
   click(x, y, false);
   mock_now -= 0.9;
   click(x, y, false);
   CHECK((strcmp(mock_clipboard, "magick 'a b'") == 0) && !get_node(node_id)->is_closed);

   // alt doesn't reset a display, ctrl selects
   strcpy(mock_clipboard, "old");
   mock_is_alt_down = true;
   click(x, y, false);
   mock_is_alt_down = false;
   CHECK(strcmp(rn_param_get_text(graph, text), "magick 'a b'") == 0);
   strcpy(mock_clipboard, "old");
   click(x, y, true);
   CHECK((strcmp(mock_clipboard, "old") == 0) && is_selected(node_id));
   click(x, y, true);
   CHECK(!is_selected(node_id));

   // a drag moves the node and doesn't copy
   float node_x = get_node(node_id)->x;
   press(x, y);
   move_to(x + 2, y);
   CHECK(get_node(node_id)->x == node_x);
   move_to(x + 30, y + 10);
   CHECK((get_node(node_id)->x == node_x + 30) && (ui->state == RN_UI_MOVE) && is_selected(node_id));
   move_to(x + 40, y + 10);
   release();
   CHECK((get_node(node_id)->x == node_x + 40) && (strcmp(mock_clipboard, "old") == 0));
   CHECK((ui->state == RN_UI_IDLE) && (ui->param_clicked == RN_NO_ID));

   rn_graph_remove_node(graph, node_id);
   frame();
   mock_now += 1;
} // >>>

static void test_escape(void) // <<<
{
   // Escape first closes a text field, then cancels the run
   RN_Pool *pool    = rn_pool_new();
   RN_Id    type_id = rn_pool_add_type(pool, "t", NULL, NULL);
   rn_type_add_param_text(pool, type_id, "x", "y");
   rn_type_set_action(pool, type_id, start_sleep, NULL);
   RN_Id node_id = rn_graph_add_node_from_type(graph, pool, type_id);
   rn_node_set_pos(graph, node_id, (Vector2){100, 300});
   frame();
   frame();

   CHECK(rn_graph_run(graph, pool, NULL) && rn_graph_is_running(graph));
   frame();
   CHECK(rn_graph_is_running(graph));
   open_edit(rn_node_get_param_id(graph, node_id, "x"));
   CHECK(ui->state == RN_UI_EDIT);
   press_key(KEY_ESCAPE);
   CHECK((ui->state == RN_UI_IDLE) && rn_graph_is_running(graph));
   press_key(KEY_ESCAPE);
   CHECK(!rn_graph_is_running(graph));

   rn_graph_remove_node(graph, node_id);
   frame();
   rn_pool_free(pool);
   mock_now += 1;
} // >>>

static void test_number_bar(void) // <<<
{
   // the bar starts at 0, or at the side of the range that is nearer to 0
   static const struct { float min, max, value, x, width; } cases[] =
   {
      {   0, 1000,    0, 104,  0 },
      {   0, 1000,  500, 104, 26 },
      {   0, 1000, 1000, 104, 52 },
      {-100,  100,    0, 130,  0 },
      {-100,  100, -100, 104, 26 },
      {-100,  100,  -50, 117, 13 },
      {-100,  100,   50, 130, 13 },
      {-100,  100,  100, 130, 26 },
      { -60,   12,  -30, 117, 13 },
      { -60,   12,    6, 130, 13 },
      {  10,   20,   15, 104, 26 },
      { -20,  -10,  -20, 104,  0 },
      {   5,    5,    5, 104,  0 },
   };

   Rectangle rec = {100, 50, 60, 20}; // the bar can use 104 to 156
   for (int i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++)
   {
      RN_Param  param = { .min = cases[i].min, .max = cases[i].max, .value_number = cases[i].value };
      Rectangle bar   = rn_param_calc_bar(&param, rec);
      if (!CHECK((fabsf(bar.x - cases[i].x) < 0.01f) && (fabsf(bar.width - cases[i].width) < 0.01f) && (bar.y == 68) && (bar.height == 2)))
      {
         printf("     %g..%g value %g: x %.1f width %.1f\n", cases[i].min, cases[i].max, cases[i].value, bar.x, bar.width);
      }
   }
} // >>>

static void test_overlap(void) // <<<
{
   // c covers the input pin of b
   mock_now += 1;
   Vector2 old_pos = {get_node(c)->x, get_node(c)->y};
   get_node(c)->x = get_node(b)->x - 80;
   get_node(c)->y = get_node(b)->y + 5;
   rn_graph_raise_node(graph, c);
   frame();

   Vector2 pin_pos = rn_view_get_pin_pos(view, b_in);
   CHECK(rn_node_contains_pos(get_node(c), pin_pos));
   move_to(pin_pos.x, pin_pos.y);
   CHECK((ui->pin_hovered == RN_NO_ID) && (ui->node_hovered == c));

   // a click on b raises it, the pin can be used again
   RN_Id old_to_pin = graph->links[0].to_pin;
   click(get_node(b)->x + 150, pin_pos.y, false);
   CHECK((graph->nodes[graph->node_count - 1].id == b) && is_selected(b));
   frame();
   CHECK(graph->links[0].to_pin == old_to_pin);
   move_to(pin_pos.x, pin_pos.y);
   CHECK(ui->pin_hovered == b_in);

   int link_count = graph->link_count;
   press(pin_pos.x, pin_pos.y);
   move_to(get_node(b)->x + 70, get_node(b)->y + 8);
   release();
   CHECK((graph->link_count == link_count) && rn_pin_has_link(graph, b_in));
   CHECK((get_node(a)->id == a) && (graph->node_count == 3));

   get_node(c)->x = old_pos.x;
   get_node(c)->y = old_pos.y;
   frame();
   mock_now += 1;
   click(250, 400, false);
   CHECK(view->selection_count == 0);
} // >>>

static void test_remove(void) // <<<
{
   // a link removed while it is dragged
   press(b_in_pos.x, b_in_pos.y);
   move_to(250, 400);
   rn_graph_remove_link(graph, ui->link_floating);
   frame();
   CHECK((ui->state == RN_UI_IDLE) && (ui->link_floating == RN_NO_ID));
   release();
   CHECK(graph->link_count == 1);
   press(a_out_pos.x, a_out_pos.y);
   move_to(b_in_pos.x, b_in_pos.y);
   release();
   mock_now += 1;

   // Delete without a selection does nothing
   press_key(KEY_DELETE);
   CHECK(graph->node_count == 3);

   // Delete removes the node, its pins and links
   click(350, 20, false);
   CHECK(is_selected(b));
   press_key(KEY_DELETE);
   CHECK((graph->node_count == 2) && !get_node(b) && !rn_graph_get_pin(graph, b_in));
   CHECK((graph->pin_count == 3) && (graph->link_count == 1) && (view->selection_count == 0));
   frame();
   CHECK((graph->links[0].from_pin == a_out) && (graph->links[0].to_pin == c_in));

   RN_Id node_id = rn_graph_add_node(graph, "n", "n");
   rn_node_set_pos(graph, node_id, (Vector2){300, 300});
   CHECK(rn_node_add_pin(graph, node_id, "i", RN_PIN_DIR_INPUT, RN_PIN_ANY) != RN_NO_ID);
   frame();
   CHECK(!get_node(node_id)->is_closed);

   rn_graph_remove_node(graph, 999);
   rn_graph_remove_link(graph, 999);
   CHECK((graph->node_count == 3) && (graph->link_count == 1));

   // Backspace removes all selected nodes
   click(100, 20, false);
   click(350, 310, true);
   press_key(KEY_BACKSPACE);
   CHECK((graph->node_count == 1) && (graph->link_count == 0) && (graph->pin_count == 2));
   frame();
   click(650, 10, false);
   press_key(KEY_DELETE);
   frame();
   CHECK((graph->node_count == 0) && (graph->pin_count == 0) && (ui->state == RN_UI_IDLE));
} // >>>

int main(void) // <<<
{
   RN_Style style =
   {
      .node_min_width     = 160,
      .param_value_width  = 60,
      .pin_label_spacing  = 20,
      .node_radius        = 10,
      .pin_radius         = 5,
      .pin_spacing_open   = 10,
      .pin_spacing_closed = 4,
      .font_size          = 14,
      .font_spacing       = 1
   };

   graph = rn_graph_new();
   view  = rn_view_new();
   ui    = rn_ui_new();
   draw  = (RN_DrawContext){ &style, view, ui, NULL };
   mock_now   = 10;

   a = rn_graph_add_node(graph, "a", "a");
   b = rn_graph_add_node(graph, "b", "b");
   c = rn_graph_add_node(graph, "c", "c");
   rn_node_set_pos(graph, a, (Vector2){0,   0});
   rn_node_set_pos(graph, b, (Vector2){300, 0});
   rn_node_set_pos(graph, c, (Vector2){600, 0});
   a_out  = rn_node_add_pin(graph, a, "o", RN_PIN_DIR_OUTPUT, RN_PIN_IMAGE);
   b_in   = rn_node_add_pin(graph, b, "i", RN_PIN_DIR_INPUT,  RN_PIN_IMAGE);
   c_text = rn_node_add_pin(graph, c, "t", RN_PIN_DIR_INPUT,  RN_PIN_TEXT);
   c_in   = rn_node_add_pin(graph, c, "i", RN_PIN_DIR_INPUT,  RN_PIN_IMAGE);

   test_select_and_move();
   test_links();
   test_box_select_and_pan();
   test_params();
   test_reset_and_fine_drag();
   test_dropdown();
   test_typing();
   test_menu();
   test_loops();
   test_displays();
   test_copy();
   test_escape();
   test_number_bar();
   test_overlap();
   test_remove();

   rn_graph_free(graph);
   rn_view_free(view);
   rn_ui_free(ui);
   return test_finish("input");
} // >>>

// vim: fdm=marker fmr=<<<,>>>
