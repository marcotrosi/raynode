// graph files: saving, loading, mistakes in files, damaged files

#include "raynode.c"
#include "test.h"

static RN_Pool      *pool;
static RN_GraphView *view;
static char          file[1100];
static char          message[RN_ERROR_MAX];

// prototypes <<<
static void           write_file(const char *text);
static char         * read_file(void);
static RN_GraphData * load_text(const char *text);
static bool           fails(const char *text, const char *expected);
static bool           warns(const char *text, const char *expected);
static void           add_types(void);
static void           test_save_and_load(void);
static void           test_mistakes(void);
static void           test_damaged_files(void);
// >>>

// helpers <<<
static void write_file(const char *text) // <<<
{
   FILE *f = fopen(file, "wb");
   fputs(text, f);
   fclose(f);
} // >>>

static char * read_file(void) // <<<
{
   FILE *f    = fopen(file, "rb");
   int   size = 0;
   char *text = (char *)rn_file_read(f, &size);
   fclose(f);
   return text;
} // >>>

static RN_GraphData * load_text(const char *text) // <<<
{
   write_file(text);
   return rn_graph_load(pool, view, file, message);
} // >>>

static bool fails(const char *text, const char *expected) // <<<
{
   // nothing is loaded, the view stays as it is
   view->pan.x         = 77;
   RN_GraphData *graph = load_text(text);
   bool          is_ok = !graph && strstr(message, expected) && (view->pan.x == 77);
   if (graph) rn_graph_free(graph);
   if (!is_ok) printf("     \"%s\": %s\n", text, message);
   return is_ok;
} // >>>

static bool warns(const char *text, const char *expected) // <<<
{
   // the graph is loaded, the message tells what was ignored
   RN_GraphData *graph = load_text(text);
   bool          is_ok = graph && (expected[0] ? (strstr(message, expected) != NULL) : (message[0] == 0));
   if (graph) rn_graph_free(graph);
   if (!is_ok) printf("     \"%s\": %s\n", text, message);
   return is_ok;
} // >>>
// >>>

static void add_types(void) // <<<
{
   static const char *items[] = {"PNG", "J \"x\""};

   // names with quotes and backslashes have to be written with escapes
   RN_Id a = rn_pool_add_type(pool, "A \"q\\", NULL, NULL);
   rn_type_add_pin(pool, a, "o", RN_PIN_DIR_OUTPUT, RN_PIN_IMAGE);
   rn_type_add_param_text(pool, a, "t x", "def");
   rn_type_add_param_select(pool, a, "s", items, 2, 0);
   rn_type_add_param_select(pool, a, "none", items, 0, 0); // refused

   RN_Id b = rn_pool_add_type(pool, "B", "Bee", NULL);
   rn_type_add_pin(pool, b, "i", RN_PIN_DIR_INPUT,  RN_PIN_IMAGE);
   rn_type_add_pin(pool, b, "i", RN_PIN_DIR_OUTPUT, RN_PIN_IMAGE);
   rn_type_add_pin(pool, b, "n", RN_PIN_DIR_INPUT,  RN_PIN_NUMBER);
   rn_type_add_param_number(pool, b, "r", 0.5f, 0, 1, 0.01f);
   rn_type_add_param_bool(pool, b, "b", true);
   rn_type_add_display_text(pool, b, "d", 10, 2);
   rn_type_add_display_image(pool, b, "im", 10, 2);
} // >>>

static void test_save_and_load(void) // <<<
{
   RN_GraphData *graph = rn_graph_new();
   RN_Id         a1    = rn_graph_add_node_from_type(graph, pool, rn_pool_get_type_id(pool, "A \"q\\"));
   RN_Id         b1    = rn_graph_add_node_from_type(graph, pool, rn_pool_get_type_id(pool, "B"));
   RN_Id         b2    = rn_graph_add_node_from_type(graph, pool, rn_pool_get_type_id(pool, "B"));

   const char *text = "a \"b\" \\n c\\ \n\r\t \xc3\xa4#";
   rn_param_set_text(graph,   rn_node_get_param_id(graph, a1, "t x"), text);
   rn_param_set_select(graph, rn_node_get_param_id(graph, a1, "s"), 1);
   rn_param_set_number(graph, rn_node_get_param_id(graph, b1, "r"), 0.1234567f);
   rn_param_set_bool(graph,   rn_node_get_param_id(graph, b1, "b"), false);
   rn_param_set_text(graph,   rn_node_get_param_id(graph, b1, "d"), "result"); // displays are not saved
   rn_node_set_pos(graph, a1, (Vector2){-12.3456789f, 1e7f});
   rn_graph_get_node(graph, b2)->is_closed = true;

   CHECK(rn_graph_add_link(graph, rn_node_get_pin_id(graph, a1, "o", RN_PIN_DIR_OUTPUT), rn_node_get_pin_id(graph, b1, "i", RN_PIN_DIR_INPUT)));
   CHECK(rn_graph_add_link(graph, rn_node_get_pin_id(graph, b1, "i", RN_PIN_DIR_OUTPUT), rn_node_get_pin_id(graph, b2, "i", RN_PIN_DIR_INPUT)));
   rn_graph_raise_node(graph, a1);

   view->pan  = (Vector2){3.25f, -7};
   view->zoom = 1.3f;
   CHECK(rn_graph_save(graph, view, file));
   char *saved = read_file();
   CHECK(!FileExists(TextFormat("%s.part", file)));

   // load: the same graph, the view is replaced, the selection cleared
   view->pan  = (Vector2){0, 0};
   view->zoom = 1;
   rn_view_select_node(view, a1, false);
   RN_GraphData *loaded = rn_graph_load(pool, view, file, message);
   CHECK(loaded && !message[0]);
   CHECK((view->pan.x == 3.25f) && (view->pan.y == -7) && (view->zoom == 1.3f) && (view->selection_count == 0));
   CHECK((loaded->node_count == 3) && (loaded->link_count == 2));
   CHECK(!loaded->nodes[0].is_closed && loaded->nodes[1].is_closed);
   CHECK((loaded->nodes[2].x == -12.3456789f) && (loaded->nodes[2].y == 1e7f));

   RN_Id la = loaded->nodes[2].id;
   RN_Id lb = loaded->nodes[0].id;
   CHECK(strcmp(rn_param_get_text(loaded, rn_node_get_param_id(loaded, la, "t x")), text) == 0);
   CHECK(rn_param_get_select(loaded, rn_node_get_param_id(loaded, la, "s")) == 1);
   CHECK(rn_param_get_number(loaded, rn_node_get_param_id(loaded, lb, "r")) == 0.1234567f);
   CHECK(!rn_param_get_bool(loaded, rn_node_get_param_id(loaded, lb, "b")));
   CHECK(rn_param_get_text(loaded, rn_node_get_param_id(loaded, lb, "d"))[0] == 0);
   CHECK(rn_pin_get_node_id(loaded, rn_pin_get_source_id(loaded, rn_node_get_pin_id(loaded, lb, "i", RN_PIN_DIR_INPUT))) == la);

   // the defaults come from the type, not from the file
   rn_param_reset(loaded, rn_node_get_param_id(loaded, la, "t x"));
   CHECK(strcmp(rn_param_get_text(loaded, rn_node_get_param_id(loaded, la, "t x")), "def") == 0);
   rn_param_set_text(loaded, rn_node_get_param_id(loaded, la, "t x"), text);

   // saved again, it is the same file
   CHECK(rn_graph_save(loaded, view, file));
   char *saved_again = read_file();
   CHECK(strcmp(saved, saved_again) == 0);
   free(saved_again);
   free(saved);

   CHECK(rn_graph_save(loaded, NULL, file));
   CHECK(!rn_graph_save(loaded, view, "/no/such/dir/x"));
   CHECK(!rn_graph_save(loaded, view, ""));
   CHECK(!rn_graph_save(loaded, view, "/tmp"));
   rn_graph_free(loaded);
   rn_graph_free(graph);

   // empty graph
   graph = rn_graph_new();
   CHECK(rn_graph_save(graph, view, file));
   rn_graph_free(graph);
   graph = rn_graph_load(pool, view, file, message);
   CHECK(graph && (graph->node_count == 0));
   rn_graph_free(graph);
} // >>>

static void test_mistakes(void) // <<<
{
   #define HEAD  "raynode 1\n"
   #define NODES "node 1 \"B\" 1 2\nnode 2 \"B\" 1 2\n"
   #define NODE_A "node 1 \"A \\\"q\\\\\" 1 2\n"

   // not a graph file
   CHECK(fails("", "not a raynode"));
   CHECK(fails("hello", "not a raynode"));
   CHECK(fails("raynode x", "not a raynode"));
   CHECK(fails("raynode 2\n", "newer"));

   FILE *f = fopen(file, "wb");
   fwrite("raynode 1\n\0abc", 1, 14, f);
   fclose(f);
   CHECK(!rn_graph_load(pool, view, file, message) && strstr(message, "not a raynode"));

   CHECK(!rn_graph_load(pool, view, "/no/file", message));
   CHECK(!rn_graph_load(pool, view, "/tmp", message) && strstr(message, "Can't open"));
   CHECK(!rn_graph_load(pool, view, "/no/file", NULL));
   CHECK(!rn_graph_load(pool, view, NULL, message));
   CHECK(!rn_graph_load(NULL, view, file, message));

   // lines that make it fail
   CHECK(fails(HEAD "node 1 \"Foo\" 1 2\n", "Line 2: Unknown node type \"Foo\""));
   CHECK(fails(HEAD "\n\nnode 1 \"B 1 2\n", "Line 4"));
   CHECK(fails(HEAD "node 1 \"B\"x 1 2", "Line 2"));
   CHECK(fails(HEAD "node 0 \"B\" 1 2", "Line 2"));
   CHECK(fails(HEAD "node 1 \"B\" nan 2", "Line 2"));
   CHECK(fails(HEAD "node 1 \"B\" 1", "Line 2"));
   CHECK(fails(HEAD "node 1 \"B\" 1 2 open", "Line 2"));
   CHECK(fails(HEAD "a b c d e f g h i j", "Line 2"));
   CHECK(fails(HEAD "param \"r\" 1", "Line 2"));
   CHECK(fails(HEAD NODES "node 2 \"B\" 1 2", "twice"));
   CHECK(fails(HEAD NODES "link 1 \"i\" 3 \"i\"", "doesn't exist"));
   CHECK(fails(HEAD "node 1 \"B\\", "Line 2"));
   CHECK(fails(HEAD "node 1 \"B\" 1 2\nparam \"zz\" 1\nfoo", "Line 4: Can't be read"));

   // lines that are ignored
   CHECK(warns("raynode 1\r\nnode 1 \"B\" 1 2\r\n\r\n   param \"r\" 1\r\n", ""));
   CHECK(warns(HEAD NODES "param \"zz\" 3\nparam \"r\" on", "Line 4: Bee has no \"zz\""));
   CHECK(warns(HEAD NODES "param \"r\" \"1\"", "doesn't fit"));
   CHECK(warns(HEAD NODES "param \"r\" 1,5", "doesn't fit"));
   CHECK(warns(HEAD NODES "param \"b\" 1", "doesn't fit"));
   CHECK(warns(HEAD NODES "param \"d\" \"x\"", "doesn't fit"));
   CHECK(warns(HEAD NODE_A "param \"s\" \"GIF\"", "doesn't fit"));
   CHECK(warns(HEAD NODE_A "param \"t x\" hi", "doesn't fit"));
   CHECK(warns(HEAD NODES "link 1 \"i\" 2 \"i\"", ""));
   CHECK(warns(HEAD NODES "link 1 \"i\" 2 \"i\"\nlink 2 \"i\" 1 \"i\"", "Line 5: Link"));
   CHECK(warns(HEAD NODES "link 1 \"i\" 2 \"n\"", "not possible"));
   CHECK(warns(HEAD NODES "link 1 \"x\" 2 \"i\"", "not possible"));
   CHECK(warns(HEAD NODES "link 1 \"i\" 1 \"i\"", "not possible"));

   // values are limited, zoom too
   RN_GraphData *graph = load_text(HEAD "view 1 2 99\nnode 7 \"B\" 1 2\nparam \"r\" 55\n");
   CHECK(graph && (view->zoom == 4) && (rn_param_get_number(graph, rn_node_get_param_id(graph, graph->nodes[0].id, "r")) == 1));
   rn_graph_free(graph);

   #undef HEAD
   #undef NODES
   #undef NODE_A
} // >>>

static void test_damaged_files(void) // <<<
{
   // a file with random changes must never crash, and a failure always has a message
   RN_GraphData *graph = rn_graph_new();
   RN_Id         a     = rn_graph_add_node_from_type(graph, pool, rn_pool_get_type_id(pool, "A \"q\\"));
   RN_Id         b     = rn_graph_add_node_from_type(graph, pool, rn_pool_get_type_id(pool, "B"));
   rn_param_set_text(graph, rn_node_get_param_id(graph, a, "t x"), "a \"b\" \\n");
   rn_graph_add_link(graph, rn_node_get_pin_id(graph, a, "o", RN_PIN_DIR_OUTPUT), rn_node_get_pin_id(graph, b, "i", RN_PIN_DIR_INPUT));
   rn_graph_save(graph, view, file);
   rn_graph_free(graph);

   char *original = read_file();
   int   length   = strlen(original);
   bool  is_ok    = true;

   srand(1);
   for (int i = 0; i < 20000; i++)
   {
      char *damaged = malloc(length + 1);
      memcpy(damaged, original, length + 1);
      for (int k = 1 + rand() % 4; k > 0; k--)
      {
         int pos = rand() % length;
         damaged[pos] = (rand() % 3 == 0) ? 0 : " \"\\\n19xk-\xff"[rand() % 10];
      }

      FILE *f = fopen(file, "wb");
      fwrite(damaged, 1, (rand() % 4) ? length : rand() % length, f);
      fclose(f);
      free(damaged);

      RN_GraphData *loaded = rn_graph_load(pool, view, file, message);
      if (!loaded && !message[0]) is_ok = false;
      if (loaded) rn_graph_free(loaded);
   }
   CHECK(is_ok);
   free(original);
} // >>>

int main(void) // <<<
{
   SetTraceLogLevel(LOG_NONE);
   char *folder = test_new_folder();
   snprintf(file, sizeof(file), "%s/test.graph", folder);

   pool = rn_pool_new();
   view = rn_view_new();
   add_types();

   test_save_and_load();
   test_mistakes();
   test_damaged_files();

   // a new graph needs a reset of the UI, the memory of the menu is kept
   RN_UIContext *ui = rn_ui_new();
   ui->menu_rows         = malloc(8);
   ui->menu_row_capacity = 3;
   ui->state             = RN_UI_EDIT;
   ui->param_clicked     = 5;
   rn_ui_reset(ui);
   CHECK(ui->menu_rows && (ui->menu_row_capacity == 3) && (ui->state == RN_UI_IDLE) && !ui->param_clicked);
   rn_ui_free(ui);

   rn_view_free(view);
   rn_pool_free(pool);
   free(folder);
   return test_finish("files");
} // >>>

// vim: fdm=marker fmr=<<<,>>>
