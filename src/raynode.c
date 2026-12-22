#include "raynode.h"
#include "raynode_font.h"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

#if defined(__APPLE__)
#include <CoreGraphics/CoreGraphics.h>
#endif

#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>

#if !defined(_WIN32)
#include <spawn.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <sys/wait.h>
extern char **environ;
#endif
#include <string.h>

// defines <<<
#define RN_TITLE_X_OPEN   8.0f
#define RN_TITLE_X_CLOSED 30.0f
#define RN_PARAM_ROUNDNESS  0.4f
#define RN_PARAM_BAR_HEIGHT 2.0f
#define RN_PARAM_PADDING    6.0f
#define RN_PARAM_ARROW_SIZE 6.0f
#define RN_ERROR_WIDTH      220.0f
#define RN_COPIED_TIME      1.0 // seconds
#define RN_RUNNING_DELAY    0.3 // seconds, short runs don't show a message
#define RN_MENU_WIDTH       200.0f
#define RN_MENU_PADDING     6.0f
#define RN_MENU_ROWS        12 // more rows can be scrolled
#define RN_ZOOM_MIN         0.4f
#define RN_ZOOM_MAX         4.0f
#define RN_FILE_VERSION     1
#define RN_FILE_WORDS       7  // one more than the longest line has
// >>>

// private structs <<<
// walks through the pins and params of a node in the order they were added
typedef struct
{
   RN_Pin   *pin;       // current item is either a pin
   RN_Param *param;     // or a param, the other one is NULL
   int       row;       // row of the current item in an open node
   int       pin_order; // nth pin of its direction, used in a closed node
   int       row_count;

   // internal state
   int       pin_idx, param_idx;
   int       in_row, out_row;
   int       in_order, out_order;
} RN_ItemIterator;

typedef struct
{
   void         *value;
   RN_FreeValue  free_value;
} RN_RunValue;

struct RN_Run
{
   RN_GraphData *data;
   RN_Pool      *pool;
   RN_NodeType  *type;         // of the current node
   RN_Id         node_id;      // current node

   void        **outputs;      // value for each pin, same index as in data->pins
   bool         *has_output;

   RN_RunValue  *values;       // every value only once, a node can also pass on its input
   int           value_count;

   bool          is_preview;   // errors are not shown as an error of the graph
   char          error_text[RN_ERROR_MAX];
};

struct RN_Job
{
   RN_Id            node_id;
   RN_Pool         *pool;
   char           **args;       // ends with NULL
   RN_CommandDone   done;
   void            *userdata;

   bool             is_started;
   int              process_id;
   FILE            *out;        // temporary files, deleted automatically
   FILE            *err;
};

typedef struct
{
   char *pos;                      // rest of the file
   int   number;                   // for messages
   char *words[RN_FILE_WORDS];     // without quotes
   bool  is_quoted[RN_FILE_WORDS];
   int   word_count;
   bool  is_valid;
} RN_FileLine;

// graph that is being loaded
typedef struct
{
   RN_GraphData *data;
   RN_Pool      *pool;
   int          *node_numbers;     // numbers in the file, same index as in data->nodes
   Vector2       pan;
   float         zoom;
} RN_FileGraph;
// >>>

// private prototypes <<<
static inline RN_Id    rn_graph_get_new_id(RN_GraphData *data);
static        void     rn_text_draw(RN_DrawContext *draw, const char *text, Vector2 pos, Color color);
static        float    rn_text_measure(RN_DrawContext *draw, const char *text);

static void            rn_view_select_node(RN_GraphView *view, RN_Id id, bool is_multi);
static void            rn_view_deselect_node(RN_GraphView *view, RN_Id id);
static void            rn_view_clear_selection(RN_GraphView *view);
static bool            rn_view_is_node_selected(RN_GraphView *view, RN_Id id);
static Vector2         rn_view_get_world_pos(RN_GraphView *view, Vector2 screen_pos);
static Vector2         rn_view_get_pin_pos(RN_GraphView *view, RN_Id pin_id);
static RN_NodeLayout * rn_view_get_node_layout(RN_GraphView *view, RN_Id node_id);
static RN_PinLayout  * rn_view_get_pin_layout(RN_GraphView *view, RN_Id pin_id);
static RN_ParamLayout *rn_view_get_param_layout(RN_GraphView *view, RN_Id param_id);

static void            rn_ui_update_idle  (RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_move  (RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_link  (RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_unlink(RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_pan   (RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_select(RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_zoom  (RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_node  (RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_param (RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_dropdown(RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_draw_dropdown(RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_edit(RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_text(RN_DrawContext *draw, Rectangle rec, Vector2 m, bool is_number);
static void            rn_ui_open_edit(RN_DrawContext *draw, RN_GraphData *data, RN_Id param_id);
static void            rn_ui_close_edit(RN_DrawContext *draw, RN_GraphData *data, bool is_confirmed);
static void            rn_ui_insert_text(RN_UIContext *ui, const char *text, bool is_number);
static void            rn_ui_remove_selected_text(RN_UIContext *ui);
static void            rn_ui_scroll_text(RN_DrawContext *draw, Rectangle value_rec);
static int             rn_ui_get_cursor_at_pos(RN_DrawContext *draw, Rectangle value_rec, Vector2 pos);
static void            rn_ui_draw_edit(RN_DrawContext *draw, Rectangle value_rec);

static void            rn_ui_open_menu(RN_DrawContext *draw, Vector2 pos);
static void            rn_ui_update_menu(RN_DrawContext *draw, RN_GraphData *data);
static void            rn_ui_update_menu_rows(RN_UIContext *ui, RN_Pool *pool);
static void            rn_ui_move_menu_row(RN_UIContext *ui, int row, int direction);
static Rectangle       rn_ui_calc_menu_rec(RN_DrawContext *draw);
static Rectangle       rn_ui_calc_menu_row_rec(RN_DrawContext *draw, int row);
static void            rn_ui_draw_menu(RN_DrawContext *draw);

static bool            rn_text_contains(const char *text, const char *part);
static int             rn_text_get_next_char(const char *text, int pos);
static int             rn_text_get_prev_char(const char *text, int pos);
static char *          rn_text_copy(const char *text);
static float           rn_text_measure_range(RN_DrawContext *draw, const char *text, int start, int end);
static float           rn_text_draw_wrapped(RN_DrawContext *draw, const char *text, Rectangle rec, Color color, bool is_measure_only);
static void            rn_text_draw_range(RN_DrawContext *draw, const char *text, int start, int end, Vector2 pos, Color color);

static Rectangle       rn_ui_get_select_rec(RN_DrawContext *draw);

static RN_NodeType *   rn_pool_get_type(RN_Pool *pool, RN_Id type_id);
static bool            rn_pool_has_pin_type(RN_Pool *pool, RN_PinType type);
static RN_FreeValue    rn_pool_get_free_value(RN_Pool *pool, RN_PinType type);
static RN_TypeItem *   rn_type_new_param(RN_Pool *pool, RN_Id type_id, const char *name, RN_ParamType type);
static RN_TypeItem *   rn_type_new_item(RN_NodeType *type);
static void            rn_type_free_item(RN_TypeItem *item);

static bool            rn_run_call_action(RN_Run *run, RN_Id node_id);
static void            rn_run_init(RN_Run *run, RN_GraphData *data, RN_Pool *pool);
static void            rn_run_free(RN_Run *run);
static bool            rn_run_has_error(RN_Run *run);
static void            rn_run_mark_sources(RN_Run *run, const RN_Id *order, bool *is_needed, int count);
static RN_Job *        rn_graph_get_job(RN_GraphData *data, RN_Id node_id);
static void            rn_graph_cancel_job(RN_GraphData *data, int job_idx);
static bool            rn_graph_finish_job(RN_GraphData *data, int job_idx, RN_CommandResult result);
static bool            rn_job_start(RN_Job *job);
static bool            rn_job_is_finished(RN_Job *job, bool *is_ok);
static void            rn_job_kill(RN_Job *job);
static unsigned char * rn_file_read(FILE *file, int *size);
static void            rn_file_write_text(FILE *file, const char *text);
static void            rn_file_write_number(FILE *file, float value);
static bool            rn_file_get_next_line(RN_FileLine *line);
static void            rn_file_set_message(RN_FileLine *line, char *message, const char *text, bool is_error);
static bool            rn_file_load_line(RN_FileLine *line, RN_FileGraph *graph, char *message);
static bool            rn_file_load_param(RN_FileLine *line, RN_GraphData *data, RN_Id param_id);
static RN_Id           rn_file_get_node_id(RN_FileGraph *graph, const char *number);
static bool            rn_text_parse_number(const char *text, float *value);
static bool            rn_run_is_end_node(RN_Run *run, RN_Node *n);
static RN_Id           rn_run_get_param_id(RN_Run *run, const char *name, RN_ParamType type);

static RN_Node *       rn_graph_get_node(RN_GraphData *data, RN_Id node_id);
static int             rn_graph_get_node_index(RN_GraphData *data, RN_Id node_id);
static RN_Pin  *       rn_graph_get_pin (RN_GraphData *data, RN_Id pin_id );
static RN_Param *      rn_graph_get_param(RN_GraphData *data, RN_Id param_id);
static RN_Param *      rn_graph_new_param(RN_GraphData *data, RN_Id node_id, const char *name, RN_ParamType type);
static RN_Link *       rn_graph_get_link(RN_GraphData *data, RN_Id link_id);
static bool            rn_graph_can_link(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id);
static bool            rn_graph_has_path(RN_GraphData *data, RN_Id from_node_id, RN_Id to_node_id);
static RN_Id           rn_graph_link_pins(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id);
static void            rn_graph_update_link(RN_GraphData *data, RN_Id link_id, RN_Id to_pin_id);
static void            rn_graph_raise_node(RN_GraphData *data, RN_Id node_id);
static void            rn_graph_move_selected_nodes(RN_GraphData *data, RN_GraphView *view, Vector2 delta);
static void            rn_graph_remove_selected_nodes(RN_GraphData *data, RN_GraphView *view);

static bool            rn_node_get_next_item(RN_GraphData *data, RN_Node *n, RN_ItemIterator *it);
static int             rn_node_count_rows(RN_GraphData *data, RN_Node *n);
static float           rn_node_calc_width(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n);
static void            rn_node_calc_layout(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n, RN_NodeLayout *layout);
static void            rn_node_draw(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n);
static Color           rn_node_get_title_bg(RN_DrawContext *draw, RN_Node *n);
static Color           rn_style_get_title_fg(RN_Style *style, Color title_bg);
static float           rn_color_get_luminance(Color color);
static float           rn_color_get_contrast(Color a, Color b);
static void            rn_node_draw_title(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n, RN_NodeLayout *layout);
static void            rn_node_draw_messages(RN_DrawContext *draw, RN_GraphData *data);
static void            rn_node_draw_message(RN_DrawContext *draw, RN_Id node_id, const char *text, Color color);
static void            rn_node_draw_body (RN_DrawContext *draw, RN_GraphData *data, RN_Node *n, RN_NodeLayout *layout);
static bool            rn_node_contains_pos(RN_Node *n, Vector2 pos);
static RN_Id           rn_node_get_at_pos(RN_GraphData *data, Vector2 pos);

static bool            rn_pin_is_type_compatible(RN_PinType a, RN_PinType b);
static bool            rn_pin_has_link(RN_GraphData *data, RN_Id pin_id);
static bool            rn_pin_has_direction(RN_GraphData *data, RN_Id pin_id, RN_PinDirection dir);
static RN_Id           rn_pin_get_link(RN_GraphData *data, RN_Id pin_id);
static RN_Id           rn_pin_get_at_pos(RN_DrawContext *draw, RN_GraphData *data, Vector2 pos, float radius);
static void            rn_pin_calc_layout(RN_DrawContext *draw, RN_GraphData *data, RN_Pin *pin, RN_PinLayout *layout, int pin_idx);
static Color           rn_pin_get_color(RN_DrawContext *draw, RN_PinType type);
static void            rn_pin_draw(RN_DrawContext *draw, RN_Node *n, RN_Pin *p);
static void            rn_pin_draw_label(RN_DrawContext *draw, RN_Pin *p, RN_PinLayout *layout);

static float           rn_param_calc_value_width(RN_DrawContext *draw, RN_Param *param);
static void            rn_param_calc_layout(RN_DrawContext *draw, RN_Param *param, RN_NodeLayout *node_layout, RN_ParamLayout *layout, int row);
static bool            rn_param_is_whole(RN_Param *param);
static int             rn_param_count_decimals(RN_Param *param);
static void            rn_param_free(RN_Param *param);
static void            rn_param_clear_display(RN_Param *param);
static bool            rn_param_is_display(RN_Param *param);
static void            rn_param_draw_display(RN_DrawContext *draw, RN_Param *param, Rectangle rec);
static const char *    rn_param_format_number(RN_Param *param, float value);
static float           rn_param_calc_drag(RN_Param *param, float start_value, float distance, bool is_fine);
static bool            rn_param_is_number(RN_GraphData *data, RN_Id param_id);
static RN_Id           rn_param_get_at_pos(RN_DrawContext *draw, RN_GraphData *data, RN_Id node_id, Vector2 pos);
static RN_Id           rn_param_get_next_edit(RN_GraphData *data, RN_Id param_id, int direction);
static Rectangle       rn_param_calc_item_rec(RN_DrawContext *draw, RN_Param *param, int item);
static Rectangle       rn_param_calc_bar(RN_Param *param, Rectangle value_rec);
static void            rn_param_draw(RN_DrawContext *draw, RN_Param *param);

static void            rn_link_draw(RN_DrawContext *draw, RN_GraphData *data, RN_Link *link);
// >>>

// private functions <<<
static inline RN_Id rn_graph_get_new_id(RN_GraphData *data) // <<<
{
   return data->next_id++;
} // >>>

static void rn_text_draw(RN_DrawContext *draw, const char *text, Vector2 pos, Color color) // <<<
{
    DrawTextEx(draw->style->font, text, pos, draw->style->font_size, draw->style->font_spacing, color);
} // >>>

static float rn_text_measure(RN_DrawContext *draw, const char *text) // <<<
{
   if (!text) return 0.0f;

   return MeasureTextEx(draw->style->font, text, draw->style->font_size, draw->style->font_spacing).x;
} // >>>

static bool rn_graph_can_link(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id) // <<<
{
   RN_Pin *from = rn_graph_get_pin(data, from_pin_id);
   RN_Pin *to   = rn_graph_get_pin(data, to_pin_id);

   if (!from || !to)
   {
      return false;
   }

   if (from->direction != RN_PIN_DIR_OUTPUT)
   {
      return false;
   }

   if (to->direction != RN_PIN_DIR_INPUT)
   {
      return false;
   }

   if (!rn_pin_is_type_compatible(from->type, to->type))
   {
      return false;
   }

   if (rn_pin_has_link(data, to_pin_id)) // outputs can have many links, inputs only one
   {
      return false;
   }

   if (rn_graph_has_path(data, to->node_id, from->node_id)) // the link would close a loop
   {
      return false;
   }

   return true;
} // >>>

static bool rn_graph_has_path(RN_GraphData *data, RN_Id from_node_id, RN_Id to_node_id) // <<<
{
   if (from_node_id == to_node_id)
   {
      return true;
   }

   // mark all nodes that can be reached, until there are no new ones
   bool *is_reached = calloc(data->node_count + 1, sizeof(bool));
   int   from_idx   = rn_graph_get_node_index(data, from_node_id);
   int   to_idx     = rn_graph_get_node_index(data, to_node_id);
   bool  has_path   = false;
   bool  is_changed = (from_idx >= 0) && (to_idx >= 0);

   if (is_changed) is_reached[from_idx] = true;

   while (is_changed && !has_path)
   {
      is_changed = false;
      for (int i = 0; i < data->link_count; i++)
      {
         int source = rn_graph_get_node_index(data, rn_pin_get_node_id(data, data->links[i].from_pin));
         int target = rn_graph_get_node_index(data, rn_pin_get_node_id(data, data->links[i].to_pin));
         if ((source >= 0) && (target >= 0) && is_reached[source] && !is_reached[target])
         {
            is_reached[target] = true;
            is_changed         = true;
         }
      }
      has_path = is_reached[to_idx];
   }

   free(is_reached);
   return has_path;
} // >>>

static RN_Id rn_graph_link_pins(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id) // <<<
{
   data->links = realloc(data->links, sizeof(RN_Link) * (data->link_count + 1));

   RN_Link *l = &data->links[data->link_count++];

   memset(l, 0, sizeof(*l));
   l->id       = rn_graph_get_new_id(data);
   l->from_pin = from_pin_id;
   l->to_pin   = to_pin_id;
   data->change_count++;

   return l->id;
} // >>>

void rn_graph_update_link(RN_GraphData *data, RN_Id link_id, RN_Id to_pin_id) // <<<
{
   RN_Link *link = rn_graph_get_link(data, link_id);

   // if the new pin is not a valid target the link stays where it was
   if (!link || !rn_graph_can_link(data, link->from_pin, to_pin_id))
   {
      return;
   }

   link->to_pin = to_pin_id;
   data->change_count++;
} // >>>

static Vector2 rn_view_get_pin_pos(RN_GraphView *view, RN_Id pin_id) // <<<
{
   RN_PinLayout *pin_layout = rn_view_get_pin_layout(view, pin_id);
   if (!pin_layout)
   {
       return (Vector2){0, 0};
   }
   return pin_layout->world_pos;
} // >>>

static RN_NodeLayout * rn_view_get_node_layout(RN_GraphView *view, RN_Id node_id) // <<<
{
   for (int i = 0; i < view->node_layout_count; i++)
   {
      if ( view->node_layouts[i].node_id == node_id)
      {
         return &(view->node_layouts[i]);
      }
   }

   return NULL;
} // >>>

static RN_PinLayout * rn_view_get_pin_layout(RN_GraphView *view, RN_Id pin_id) // <<<
{
   for (int i = 0; i < view->pin_layout_count; i++)
   {
      if ( view->pin_layouts[i].pin_id == pin_id)
      {
         return &(view->pin_layouts[i]);
      }
   }

   return NULL;
} // >>>

static RN_ParamLayout * rn_view_get_param_layout(RN_GraphView *view, RN_Id param_id) // <<<
{
   for (int i = 0; i < view->param_layout_count; i++)
   {
      if (view->param_layouts[i].param_id == param_id)
      {
         return &(view->param_layouts[i]);
      }
   }

   return NULL;
} // >>>

static RN_Node *rn_graph_get_node(RN_GraphData *data, RN_Id node_id) // <<<
{
   if (node_id == RN_NO_ID) return NULL;

   for (int i = 0; i < data->node_count; i++)
   {
      if (data->nodes[i].id == node_id)
      {
         return &data->nodes[i];
      }
   }
   return NULL;
} // >>>

static int rn_graph_get_node_index(RN_GraphData *data, RN_Id node_id) // <<<
{
   for (int i = 0; i < data->node_count; i++)
   {
      if (data->nodes[i].id == node_id)
      {
         return i;
      }
   }
   return -1;
} // >>>

static RN_Pin *rn_graph_get_pin(RN_GraphData *data, RN_Id pin_id) // <<<
{
   for (int i = 0; i < data->pin_count; i++)
   {
      if (data->pins[i].id == pin_id)
      {
         return &data->pins[i];
      }
   }
   return NULL;
} // >>>

static RN_Param *rn_graph_get_param(RN_GraphData *data, RN_Id param_id) // <<<
{
   for (int i = 0; i < data->param_count; i++)
   {
      if (data->params[i].id == param_id)
      {
         return &data->params[i];
      }
   }
   return NULL;
} // >>>

static RN_Param *rn_graph_new_param(RN_GraphData *data, RN_Id node_id, const char *name, RN_ParamType type) // <<<
{
   if (!rn_graph_get_node(data, node_id))
   {
      return NULL;
   }

   data->params = realloc(data->params, sizeof(RN_Param) * (data->param_count + 1));

   RN_Param *param = &data->params[data->param_count++];

   memset(param, 0, sizeof(*param));
   param->id      = rn_graph_get_new_id(data);
   param->name    = name;
   param->type    = type;
   param->node_id = node_id;
   data->change_count++;

   return param;
} // >>>

static RN_Link *rn_graph_get_link(RN_GraphData *data, RN_Id link_id) // <<<
{
   for (int i = 0; i < data->link_count; i++)
   {
      if (data->links[i].id == link_id)
      {
         return &data->links[i];
      }
   }
   return NULL;
} // >>>

static bool rn_node_get_next_item(RN_GraphData *data, RN_Node *n, RN_ItemIterator *it) // <<<
{
   // pins and params share the id counter, so the smaller id was added first
   while (it->pin_idx   < data->pin_count   && data->pins[it->pin_idx].node_id     != n->id) it->pin_idx++;
   while (it->param_idx < data->param_count && data->params[it->param_idx].node_id != n->id) it->param_idx++;

   it->pin   = (it->pin_idx   < data->pin_count)   ? &data->pins[it->pin_idx]     : NULL;
   it->param = (it->param_idx < data->param_count) ? &data->params[it->param_idx] : NULL;

   if (it->pin && it->param)
   {
      if (it->pin->id < it->param->id) it->param = NULL;
      else                             it->pin   = NULL;
   }

   if (it->pin)
   {
      // consecutive pins share rows, the nth input is next to the nth output
      bool is_input = (it->pin->direction == RN_PIN_DIR_INPUT);
      it->row       = is_input ? it->in_row++   : it->out_row++;
      it->pin_order = is_input ? it->in_order++ : it->out_order++;
      it->pin_idx++;
   }
   else if (it->param)
   {
      // a param has its own row, a display more than one, pins that follow start below
      it->row       = it->row_count;
      it->row_count = it->row + (rn_param_is_display(it->param) ? it->param->display_rows : 1);
      it->in_row    = it->row_count;
      it->out_row   = it->row_count;
      it->param_idx++;
   }
   else
   {
      return false;
   }

   if (it->row >= it->row_count) it->row_count = it->row + 1;

   return true;
} // >>>

static int rn_node_count_rows(RN_GraphData *data, RN_Node *n) // <<<
{
   RN_ItemIterator it = {0};
   while (rn_node_get_next_item(data, n, &it));
   return it.row_count;
} // >>>

static float rn_node_calc_width(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n) // <<<
{
   // title, uses the bigger offset of the closed node so that the width doesn't change on toggle
   float width = fmaxf(draw->style->node_min_width, RN_TITLE_X_CLOSED + rn_text_measure(draw, n->label) + RN_TITLE_X_OPEN);

   // widest row, left is an input or param label, right is an output label or param value
   int row_count = rn_node_count_rows(data, n);
   for (int row = 0; row < row_count; row++)
   {
      float left_width  = 0.0f;
      float right_width = 0.0f;

      RN_ItemIterator it = {0};
      while (rn_node_get_next_item(data, n, &it))
      {
         if (it.row != row) continue;

         if (it.param)
         {
            left_width  = rn_param_is_display(it.param) ? 0.0f : rn_text_measure(draw, it.param->name);
            right_width = rn_param_calc_value_width(draw, it.param);
         }
         else if (it.pin->direction == RN_PIN_DIR_INPUT)
         {
            left_width = rn_text_measure(draw, it.pin->name);
         }
         else
         {
            right_width = rn_text_measure(draw, it.pin->name);
         }
      }

      float spacing = ((left_width > 0.0f) && (right_width > 0.0f)) ? draw->style->pin_label_spacing : 0.0f;
      width = fmaxf(width, (draw->style->pin_radius * 4.0f) + left_width + spacing + right_width); // label offset is 2x radius per side
   }

   return ceilf(width);
} // >>>

static void rn_node_calc_layout(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n, RN_NodeLayout *layout) // <<<
{
   float title_height = draw->style->font_size * 1.5f; // 50% more than the font size

   n->width = rn_node_calc_width(draw, data, n);

   if(n->is_closed)
   {
      float pin_spacing  = draw->style->pin_spacing_closed;

      n->height = (fmaxf(n->pin_in_count, n->pin_out_count) * ((draw->style->pin_radius * 2.0f) + pin_spacing)) + pin_spacing;
      n->height = fmaxf(n->height, title_height); // the name has to fit, also with few or no pins

      layout->node_rec        = (Rectangle){n->x, n->y, n->width, n->height};
      layout->node_roundness  = draw->style->node_radius / (fminf(n->width, n->height) * 0.5f);
      /* layout->body_rec        = (Rectangle){n->x, n->y + title_height, n->width, n->height - title_height}; */
      /* layout->body_roundness  = draw->style->node_radius / (fminf(n->width, (n->height - title_height)) * 0.5f); */
      /* layout->coverup_rec     = (Rectangle){n->x, n->y + title_height, n->width, draw->style->node_radius}; */
      layout->title_x         = RN_TITLE_X_CLOSED;
      layout->title_y         = (n->height*0.5) - (draw->style->font_size * 0.5f);
      layout->title_height    = n->height;
      layout->pin_spacing     = pin_spacing;
   }
   else
   {
      float pin_spacing = draw->style->pin_spacing_open;
      float body_height = (rn_node_count_rows(data, n) * (draw->style->font_size + pin_spacing)) + pin_spacing;

      n->height = title_height + fmaxf(body_height, draw->style->node_radius * 2.0f); // the round corners have to fit

      layout->node_rec        = (Rectangle){n->x, n->y, n->width, n->height};
      layout->node_roundness  = draw->style->node_radius / (fminf(n->width, n->height) * 0.5f);
      layout->body_rec        = (Rectangle){n->x, n->y + title_height, n->width, n->height - title_height};
      layout->body_roundness  = draw->style->node_radius / (fminf(n->width, (n->height - title_height)) * 0.5f);
      layout->coverup_rec     = (Rectangle){n->x, n->y + title_height, n->width, draw->style->node_radius};
      layout->title_x         = RN_TITLE_X_OPEN;
      layout->title_y         = (title_height - draw->style->font_size) * 0.5f;
      layout->title_height    = title_height;
      layout->pin_spacing     = pin_spacing;
   }

   layout->node_id  = n->id;
   layout->segments = 12;

} // >>>

static void rn_node_draw(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n) // <<<
{
   RN_NodeLayout * node_layout = rn_view_get_node_layout(draw->view, n->id);
   if(!node_layout) return;

   rn_node_draw_title(draw, data, n, node_layout);
   rn_node_draw_body (draw, data, n, node_layout);

} // >>>

static float rn_color_get_luminance(Color color) // <<<
{
   // how bright the eye sees it, from 0 to 1
   Vector4 c = ColorNormalize(color);
   float   r = (c.x <= 0.04045f) ? c.x / 12.92f : powf((c.x + 0.055f) / 1.055f, 2.4f);
   float   g = (c.y <= 0.04045f) ? c.y / 12.92f : powf((c.y + 0.055f) / 1.055f, 2.4f);
   float   b = (c.z <= 0.04045f) ? c.z / 12.92f : powf((c.z + 0.055f) / 1.055f, 2.4f);

   return (0.2126f * r) + (0.7152f * g) + (0.0722f * b);
} // >>>

static float rn_color_get_contrast(Color a, Color b) // <<<
{
   // from 1 (same) to 21 (black and white)
   float la = rn_color_get_luminance(a);
   float lb = rn_color_get_luminance(b);
   return (fmaxf(la, lb) + 0.05f) / (fminf(la, lb) + 0.05f);
} // >>>

static Color rn_style_get_title_fg(RN_Style *style, Color title_bg) // <<<
{
   bool is_light = rn_color_get_contrast(title_bg, style->node_title_fg_light) >= rn_color_get_contrast(title_bg, style->node_title_fg_dark);
   return is_light ? style->node_title_fg_light : style->node_title_fg_dark;
} // >>>

static Color rn_node_get_title_bg(RN_DrawContext *draw, RN_Node *n) // <<<
{
   // nodes don't need a type
   RN_NodeType *type = draw->pool ? rn_pool_get_type(draw->pool, rn_pool_get_type_id(draw->pool, n->type)) : NULL;

   return (type && (type->color != RN_COLOR_DEFAULT)) ? draw->style->node_title_colors[type->color] : draw->style->node_title_bg;
} // >>>

static void rn_node_draw_title(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n, RN_NodeLayout *layout) // <<<
{
   Color   title_bg = rn_node_get_title_bg(draw, n);
   Vector2 text_pos = { layout->node_rec.x + layout->title_x, layout->node_rec.y + layout->title_y };
   DrawRectangleRounded(layout->node_rec, layout->node_roundness, layout->segments, title_bg);
   rn_text_draw(draw, n->label, text_pos, rn_style_get_title_fg(draw->style, title_bg));
} // >>>

static void rn_node_draw_body(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n, RN_NodeLayout *layout) // <<<
{
   Color border_color     = draw->style->node_border;
   float border_thickness = draw->style->node_border_thickness;

   if(!n->is_closed)
   {
      DrawRectangleRounded(layout->body_rec, layout->body_roundness, layout->segments, draw->style->node_bg);
      DrawRectangleRec(layout->coverup_rec, draw->style->node_bg);
   }

   if (rn_graph_get_job(data, n->id))
   {
      border_color     = draw->style->node_running;
      border_thickness = draw->style->node_highlight_thickness;
   }
   else if (rn_view_is_node_selected(draw->view, n->id))
   {
      border_color     = draw->style->node_highlight;
      border_thickness = draw->style->node_highlight_thickness;
   }
   else if (n->id == data->error_node_id)
   {
      border_color     = draw->style->node_error;
      border_thickness = draw->style->node_highlight_thickness;
   }
   DrawRectangleRoundedLinesEx(layout->node_rec, layout->node_roundness, layout->segments, border_thickness, border_color);
} // >>>

static void rn_node_draw_messages(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   if (rn_graph_get_node(data, data->error_node_id))
   {
      rn_node_draw_message(draw, data->error_node_id, data->error_text, draw->style->node_error);
   }

   double seconds = GetTime() - data->run_start_time;
   for (int i = 0; (i < data->job_count) && (seconds > RN_RUNNING_DELAY); i++)
   {
      const char *text = (i == 0) ? TextFormat("Running %d s, Esc to cancel", (int)seconds) : "Waiting";
      rn_node_draw_message(draw, data->jobs[i].node_id, text, draw->style->node_running);
   }
} // >>>

static void rn_node_draw_message(RN_DrawContext *draw, RN_Id node_id, const char *text, Color color) // <<<
{
   RN_NodeLayout *layout = rn_view_get_node_layout(draw->view, node_id);
   if (!layout) return;

   // message below the node
   float     padding  = RN_PARAM_PADDING;
   Rectangle rec      = { layout->node_rec.x, layout->node_rec.y + layout->node_rec.height + padding, fmaxf(layout->node_rec.width, RN_ERROR_WIDTH), 0.0f };
   Rectangle text_rec = { rec.x + padding, rec.y + padding, rec.width - (padding * 2.0f), draw->style->font_size * 8.0f };
   rec.height         = rn_text_draw_wrapped(draw, text, text_rec, draw->style->pin_label, true) + (padding * 2.0f);

   DrawRectangleRec(rec, draw->style->node_bg);
   DrawRectangleLinesEx(rec, 1.0f, color);
   (void)rn_text_draw_wrapped(draw, text, text_rec, draw->style->pin_label, false);
} // >>>

static void rn_link_draw(RN_DrawContext *draw, RN_GraphData *data, RN_Link *link) // <<<
{
   if (link->id == draw->ui->link_floating)
   {
      return;
   }

   Vector2 a = rn_view_get_pin_pos(draw->view, link->from_pin);
   Vector2 b = rn_view_get_pin_pos(draw->view, link->to_pin  );

   DrawLineBezier(a, b, draw->style->link_thickness, draw->style->link_connected);
} // >>>

static bool rn_pin_is_type_compatible(RN_PinType a, RN_PinType b) // <<<
{
   if ((a == RN_PIN_ANY) || (b == RN_PIN_ANY))
   {
      return true;
   }

   return a == b;
} // >>>

static bool rn_pin_has_link(RN_GraphData *data, RN_Id pin_id) // <<<
{
   return rn_pin_get_link(data, pin_id) != RN_NO_ID;
} // >>>

static bool rn_pin_has_direction(RN_GraphData *data, RN_Id pin_id, RN_PinDirection dir) // <<<
{
   RN_Pin *p = rn_graph_get_pin(data, pin_id);
   return (p->direction == dir);
} // >>>

static RN_Id rn_pin_get_link(RN_GraphData *data, RN_Id pin_id) // <<<
{
   if (pin_id == RN_NO_ID) return RN_NO_ID;

   // returns the first link, that's the only one for inputs but outputs can have more
   for (int i = 0; i < data->link_count; i++)
   {
      if ((data->links[i].from_pin == pin_id) || (data->links[i].to_pin == pin_id))
      {
         return data->links[i].id;
      }
   }
   return RN_NO_ID;
} // >>>

static bool rn_node_contains_pos(RN_Node *n, Vector2 pos) // <<<
{
   return (pos.x >= n->x) && (pos.x <= (n->x + n->width)) && (pos.y >= n->y) && (pos.y <= (n->y + n->height));
} // >>>

static RN_Id rn_node_get_at_pos(RN_GraphData *data, Vector2 pos) // <<<
{
   RN_Node *n;

   // iterate back to front so later nodes are "on top"
   for (int i = data->node_count - 1; i >= 0; i--)
   {
      n = &data->nodes[i];

      if (rn_node_contains_pos(n, pos))
      {
         return n->id;
      }
   }
   return RN_NO_ID;
} // >>>

static RN_Id rn_pin_get_at_pos(RN_DrawContext *draw, RN_GraphData *data, Vector2 pos, float radius) // <<<
{
   float r2 = radius * radius;

   // iterate back to front so later nodes are "on top"
   for (int i = data->node_count - 1; i >= 0; i--)
   {
      RN_Node *n = &data->nodes[i];

      for (int j = 0; j < data->pin_count; j++)
      {
         RN_Pin *p = &data->pins[j];
         if (p->node_id != n->id) continue;

         Vector2 wpos = rn_view_get_pin_pos(draw->view, p->id);
         float   dx   = pos.x - wpos.x;
         float   dy   = pos.y - wpos.y;

         if (dx*dx + dy*dy <= r2)
         {
            return p->id;
         }
      }

      // the node covers everything below it
      if (rn_node_contains_pos(n, pos))
      {
         return RN_NO_ID;
      }
   }

   return RN_NO_ID;
} // >>>

static void rn_pin_calc_layout(RN_DrawContext *draw, RN_GraphData *data, RN_Pin *pin, RN_PinLayout *layout, int pin_idx) // <<<
{
   RN_NodeLayout *nl = rn_view_get_node_layout(draw->view, pin->node_id);
   RN_Node       *n  = rn_graph_get_node(data, pin->node_id);
   if (!nl || !n) return;

   if(n->is_closed)
   {
      // Vertical Math: Centering in the node + Top Padding + (Index * Row Height) + Half Row for centering
      float row_h  = (draw->style->pin_radius*2.0f) + nl->pin_spacing;
      float rows_h = (fmaxf(n->pin_in_count, n->pin_out_count) * row_h) + nl->pin_spacing;

      float y_offset = ((nl->node_rec.height - rows_h) * 0.5f) + nl->pin_spacing + (pin_idx * row_h) + draw->style->pin_radius;

      // Horizontal Math: Left side for inputs, right side for outputs
      float x = (pin->direction == RN_PIN_DIR_INPUT) ? (nl->node_rec.x) : (nl->node_rec.x + nl->node_rec.width);
      layout->world_pos = (Vector2){ x, nl->node_rec.y + y_offset };
   }
   else
   {
      // Vertical Math: Title + Top Padding + (Index * Row Height) + Half Row for centering
      float row_h = draw->style->font_size + nl->pin_spacing;

      float y_offset = nl->title_height + nl->pin_spacing + (pin_idx * row_h) + (draw->style->font_size * 0.5f);

      // Horizontal Math: Left side for inputs, right side for outputs
      float x = (pin->direction == RN_PIN_DIR_INPUT) ? (nl->node_rec.x) : (nl->node_rec.x + nl->node_rec.width);
      layout->world_pos = (Vector2){ x, nl->node_rec.y + y_offset };
   }

   layout->pin_id    = pin->id;
} // >>>

static Color rn_pin_get_color(RN_DrawContext *draw, RN_PinType type) // <<<
{
   switch (type)
   {
      case RN_PIN_ANY:    return draw->style->pin_any;
      case RN_PIN_IMAGE:  return draw->style->pin_image;
      case RN_PIN_AUDIO:  return draw->style->pin_audio;
      case RN_PIN_VIDEO:  return draw->style->pin_video;
      case RN_PIN_TEXT:   return draw->style->pin_text;
      case RN_PIN_NUMBER: return draw->style->pin_number;
      default:            break;
   }

   if (draw->pool && (type >= RN_PIN_CUSTOM) && rn_pool_has_pin_type(draw->pool, type))
   {
      RN_Color color = draw->pool->pin_types[type - RN_PIN_CUSTOM].color;
      if ((color > RN_COLOR_DEFAULT) && (color < RN_COLOR_COUNT))
      {
         return draw->style->pin_colors[color];
      }
   }
   return draw->style->pin_any;
} // >>>

static void rn_pin_draw(RN_DrawContext *draw, RN_Node *n, RN_Pin *p) // <<<
{
   RN_PinLayout *pin_layout = rn_view_get_pin_layout(draw->view, p->id);
   if (!pin_layout) return;

   DrawCircleV(pin_layout->world_pos, draw->style->pin_radius, rn_pin_get_color(draw, p->type));

   if (!n->is_closed)
   {
      rn_pin_draw_label(draw, p, pin_layout);
   }
} // >>>

static void rn_pin_draw_label(RN_DrawContext *draw, RN_Pin *p, RN_PinLayout *layout) // <<<
{
   if (!p->name) return;

   float   offset   = draw->style->pin_radius * 2.0f; // distance from pin center
   Vector2 text_pos = { layout->world_pos.x + offset, layout->world_pos.y - (draw->style->font_size * 0.5f) };

   // inputs are left aligned, outputs right aligned
   if (p->direction == RN_PIN_DIR_OUTPUT)
   {
      text_pos.x = layout->world_pos.x - offset - rn_text_measure(draw, p->name);
   }

   rn_text_draw(draw, p->name, text_pos, draw->style->pin_label);
} // >>>

static bool rn_param_is_whole(RN_Param *param) // <<<
{
   return fabsf(param->step - roundf(param->step)) < 0.0001f;
} // >>>

static int rn_param_count_decimals(RN_Param *param) // <<<
{
   // as many decimals as the step needs
   int   decimals = 0;
   float step     = param->step;
   while ((decimals < 4) && (fabsf(step - roundf(step)) > 0.001f))
   {
      step *= 10.0f;
      decimals++;
   }
   return decimals;
} // >>>

static const char * rn_param_format_number(RN_Param *param, float value) // <<<
{
   int decimals = rn_param_count_decimals(param);

   // one more if the value was changed in fine steps
   float scaled = value * powf(10.0f, decimals);
   if (!rn_param_is_whole(param) && (fabsf(scaled - roundf(scaled)) > 0.05f))
   {
      decimals++;
   }
   return TextFormat("%.*f", decimals, value);
} // >>>

static float rn_param_calc_drag(RN_Param *param, float start_value, float distance, bool is_fine) // <<<
{
   float steps = distance / RN_DRAG_STEP;

   if (!is_fine)
   {
      return start_value + (roundf(steps) * param->step);
   }

   // smaller increments, whole numbers stay whole and just change slower
   float fine_step = param->step * RN_DRAG_FINE;
   float increment = rn_param_is_whole(param) ? fmaxf(1.0f, roundf(fine_step)) : fine_step;
   return start_value + (roundf((steps * fine_step) / increment) * increment);
} // >>>

static float rn_param_calc_value_width(RN_DrawContext *draw, RN_Param *param) // <<<
{
   float min_width = draw->style->param_value_width;

   if (rn_param_is_display(param))
   {
      return param->display_width;
   }

   if (param->type == RN_PARAM_SELECT)
   {
      // widest item plus padding on both sides and space for the arrow
      float item_width = 0.0f;
      for (int i = 0; i < param->item_count; i++)
      {
         item_width = fmaxf(item_width, rn_text_measure(draw, param->items[i]));
      }
      return fmaxf(min_width, item_width + (RN_PARAM_PADDING * 3.0f) + RN_PARAM_ARROW_SIZE);
   }

   if (param->type == RN_PARAM_TEXT)
   {
      return min_width * 2.0f;
   }

   if (param->type != RN_PARAM_NUMBER)
   {
      return min_width;
   }

   // use the limits and not the value, otherwise the width changes while dragging
   float padding = draw->style->pin_radius * 2.0f;
   if (!rn_param_is_whole(param))
   {
      padding += rn_text_measure(draw, "0"); // space for the decimal of fine steps
   }
   float width   = fmaxf(rn_text_measure(draw, rn_param_format_number(param, param->min)),
                         rn_text_measure(draw, rn_param_format_number(param, param->max)));
   return Clamp(width + padding, min_width, min_width * 2.0f);
} // >>>

static void rn_param_calc_layout(RN_DrawContext *draw, RN_Param *param, RN_NodeLayout *node_layout, RN_ParamLayout *layout, int row) // <<<
{
   float row_h  = draw->style->font_size + node_layout->pin_spacing;
   float offset = draw->style->pin_radius * 2.0f; // same as pin labels
   float text_y = node_layout->node_rec.y + node_layout->title_height + node_layout->pin_spacing + (row * row_h);
   float width  = rn_param_calc_value_width(draw, param);
   float height = draw->style->font_size + (node_layout->pin_spacing * 0.6f);

   layout->param_id  = param->id;
   layout->label_pos = (Vector2){ node_layout->node_rec.x + offset, text_y };
   layout->value_rec = (Rectangle){ node_layout->node_rec.x + node_layout->node_rec.width - offset - width,
                                    text_y - ((height - draw->style->font_size) * 0.5f),
                                    width, height };

   if (rn_param_is_display(param))
   {
      // uses the complete width of the node
      layout->value_rec.x       = node_layout->node_rec.x + offset;
      layout->value_rec.width   = node_layout->node_rec.width - (offset * 2.0f);
      layout->value_rec.height += (param->display_rows - 1) * row_h;
   }
} // >>>

static RN_Id rn_param_get_at_pos(RN_DrawContext *draw, RN_GraphData *data, RN_Id node_id, Vector2 pos) // <<<
{
   RN_Node *n = rn_graph_get_node(data, node_id);
   if (!n || n->is_closed) return RN_NO_ID;

   for (int i = 0; i < data->param_count; i++)
   {
      RN_Param *param = &data->params[i];
      if (param->node_id != node_id) continue;

      // only displays with a text can be clicked, the others are part of the node
      if (rn_param_is_display(param) && ((param->type != RN_PARAM_DISPLAY_TEXT) || (param->value_text[0] == 0))) continue;

      RN_ParamLayout *layout = rn_view_get_param_layout(draw->view, param->id);
      if (layout && CheckCollisionPointRec(pos, layout->value_rec))
      {
         return data->params[i].id;
      }
   }
   return RN_NO_ID;
} // >>>

static bool rn_param_is_number(RN_GraphData *data, RN_Id param_id) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   return param && (param->type == RN_PARAM_NUMBER);
} // >>>

static RN_Id rn_param_get_next_edit(RN_GraphData *data, RN_Id param_id, int direction) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   if (!param) return RN_NO_ID;

   // next number or text of the same node, starts again at the other end
   int idx = param - data->params;
   for (int i = 1; i < data->param_count; i++)
   {
      RN_Param *next = &data->params[(idx + (i * direction) + (data->param_count * 2)) % data->param_count];
      if ((next->node_id == param->node_id) && ((next->type == RN_PARAM_NUMBER) || (next->type == RN_PARAM_TEXT)))
      {
         return next->id;
      }
   }
   return param_id;
} // >>>

static Rectangle rn_param_calc_item_rec(RN_DrawContext *draw, RN_Param *param, int item) // <<<
{
   RN_ParamLayout *layout = rn_view_get_param_layout(draw->view, param->id);
   if (!layout) return (Rectangle){0};

   Rectangle rec         = layout->value_rec;
   float     list_height = rec.height * param->item_count;
   float     list_y      = rec.y + rec.height;

   // open to the top if there is not enough space below but more space above
   float space_above = rec.y - rn_view_get_world_pos(draw->view, (Vector2){0.0f, 0.0f}).y;
   float space_below = rn_view_get_world_pos(draw->view, (Vector2){0.0f, GetScreenHeight()}).y - list_y;
   if ((space_below < list_height) && (space_above > space_below))
   {
      list_y = rec.y - list_height;
   }

   return (Rectangle){ rec.x, list_y + (item * rec.height), rec.width, rec.height };
} // >>>

static Rectangle rn_param_calc_bar(RN_Param *param, Rectangle value_rec) // <<<
{
   // keep the bar out of the rounded corners
   float radius = fminf(value_rec.width, value_rec.height) * RN_PARAM_ROUNDNESS * 0.5f;
   float left   = value_rec.x + radius;
   float width  = value_rec.width - (radius * 2.0f);
   float value  = param->value_number;

   Rectangle bar = { left, value_rec.y + value_rec.height - RN_PARAM_BAR_HEIGHT, 0.0f, RN_PARAM_BAR_HEIGHT };

   if ((param->min < 0.0f) && (param->max > 0.0f))
   {
      // zero is in the middle, negative values go to the left and positive to the right
      float half = width * 0.5f;
      bar.width  = half * ((value < 0.0f) ? (value / param->min) : (value / param->max));
      bar.x      = left + half - ((value < 0.0f) ? bar.width : 0.0f);
   }
   else if (param->max > param->min)
   {
      bar.width = width * ((value - param->min) / (param->max - param->min));
   }

   return bar;
} // >>>

static bool rn_param_is_display(RN_Param *param) // <<<
{
   return (param->type == RN_PARAM_DISPLAY_IMAGE) || (param->type == RN_PARAM_DISPLAY_TEXT);
} // >>>

static void rn_param_clear_display(RN_Param *param) // <<<
{
   if (param->value_text)      param->value_text[0] = 0;
   if (param->image.data)      UnloadImage(param->image);
   if (param->texture.id != 0) UnloadTexture(param->texture);
   free(param->display_message);

   param->image           = (Image){0};
   param->texture         = (Texture2D){0};
   param->display_message = NULL;
} // >>>

static void rn_param_free(RN_Param *param) // <<<
{
   free(param->value_text);
   free(param->default_text);
   free(param->display_message);
   if (param->image.data)       UnloadImage(param->image);
   if (param->texture.id != 0)  UnloadTexture(param->texture);
} // >>>

static void rn_param_draw_display(RN_DrawContext *draw, RN_Param *param, Rectangle rec) // <<<
{
   DrawRectangleRec(rec, draw->style->world_bg);

   if (param->image.data)
   {
      // there is a new image
      if (param->texture.id != 0) UnloadTexture(param->texture);
      param->texture = LoadTextureFromImage(param->image);
      SetTextureFilter(param->texture, TEXTURE_FILTER_BILINEAR);
      UnloadImage(param->image);
      param->image = (Image){0};
   }

   Rectangle text_rec = { rec.x + RN_PARAM_PADDING, rec.y + (RN_PARAM_PADDING * 0.5f), rec.width - (RN_PARAM_PADDING * 2.0f), rec.height - RN_PARAM_PADDING };

   if ((param->type == RN_PARAM_DISPLAY_IMAGE) && (param->texture.id != 0))
   {
      // as big as possible without changing the aspect ratio
      float     width  = param->texture.width;
      float     height = param->texture.height;
      float     scale  = fminf(rec.width / width, rec.height / height);
      Rectangle target = { rec.x + ((rec.width - (width * scale)) * 0.5f), rec.y + ((rec.height - (height * scale)) * 0.5f), width * scale, height * scale };
      DrawTexturePro(param->texture, (Rectangle){0.0f, 0.0f, width, height}, target, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
   }
   else if ((param->type == RN_PARAM_DISPLAY_TEXT) && (param->value_text[0] != 0))
   {
      (void)rn_text_draw_wrapped(draw, param->value_text, text_rec, draw->style->pin_label, false);
   }
   else
   {
      // still empty
      const char *text = param->display_message ? param->display_message : param->name;
      (void)rn_text_draw_wrapped(draw, text ? text : "", text_rec, Fade(draw->style->pin_label, param->display_message ? 0.6f : 0.4f), false);
   }

   DrawRectangleLinesEx(rec, 1.0f, draw->style->node_border);

   if ((draw->ui->param_copied == param->id) && (GetTime() - draw->ui->param_copied_time < RN_COPIED_TIME))
   {
      // label in the lower right corner
      float     width = rn_text_measure(draw, "Copied") + (RN_PARAM_PADDING * 2.0f);
      Rectangle label = { rec.x + rec.width - width, rec.y + rec.height - draw->style->font_size - RN_PARAM_PADDING, width, draw->style->font_size + RN_PARAM_PADDING };
      DrawRectangleRec(label, draw->style->param_value_on);
      DrawRectangleLinesEx(rec, 1.0f, draw->style->param_value_on);
      rn_text_draw(draw, "Copied", (Vector2){label.x + RN_PARAM_PADDING, label.y + (RN_PARAM_PADDING * 0.5f)}, draw->style->param_value_fg);
   }
} // >>>

static void rn_param_draw(RN_DrawContext *draw, RN_Param *param) // <<<
{
   RN_ParamLayout *layout = rn_view_get_param_layout(draw->view, param->id);
   if (!layout) return;

   if (rn_param_is_display(param))
   {
      rn_param_draw_display(draw, param, layout->value_rec);
      return;
   }

   const char *text  = NULL;
   Color       color = draw->style->param_value_bg;

   switch (param->type)
   {
      case RN_PARAM_BOOL:
         text = param->value_bool ? "On" : "Off";
         if (param->value_bool) color = draw->style->param_value_on;
         break;

      case RN_PARAM_NUMBER:
         text = rn_param_format_number(param, param->value_number);
         break;

      case RN_PARAM_SELECT:
         text = param->items[param->value_select];
         break;

      case RN_PARAM_TEXT:
         text = param->value_text;
         break;

      default:
         return;
   }

   Rectangle rec      = layout->value_rec;
   Vector2   text_pos = { rec.x + ((rec.width - rn_text_measure(draw, text)) * 0.5f), rec.y + ((rec.height - draw->style->font_size) * 0.5f) };

   if (param->name)
   {
      rn_text_draw(draw, param->name, layout->label_pos, draw->style->pin_label);
   }
   DrawRectangleRounded(rec, RN_PARAM_ROUNDNESS, 6, color);

   if ((draw->ui->state == RN_UI_EDIT) && (draw->ui->param_clicked == param->id))
   {
      rn_ui_draw_edit(draw, rec);
      return;
   }

   if (param->type == RN_PARAM_TEXT)
   {
      // left aligned, cut off with dots if it is too long
      float width  = rec.width - (RN_PARAM_PADDING * 2.0f);
      int   length = strlen(text);
      int   end    = length;
      text_pos.x   = rec.x + RN_PARAM_PADDING;
      if (rn_text_measure_range(draw, text, 0, length) > width)
      {
         float dots = rn_text_measure(draw, "...") + draw->style->font_spacing;
         while ((end > 0) && (rn_text_measure_range(draw, text, 0, end) + dots > width)) end = rn_text_get_prev_char(text, end);
         float x = text_pos.x + rn_text_measure_range(draw, text, 0, end) + draw->style->font_spacing;
         rn_text_draw(draw, "...", (Vector2){x, text_pos.y}, draw->style->param_value_fg);
      }
      rn_text_draw_range(draw, text, 0, end, text_pos, draw->style->param_value_fg);
      return;
   }

   if (param->type == RN_PARAM_NUMBER)
   {
      DrawRectangleRec(rn_param_calc_bar(param, rec), draw->style->param_value_on);
   }
   else if (param->type == RN_PARAM_SELECT)
   {
      // arrow on the right, text on the left like the items in the list
      float x    = rec.x + rec.width - RN_PARAM_PADDING - RN_PARAM_ARROW_SIZE;
      float y    = rec.y + ((rec.height - (RN_PARAM_ARROW_SIZE * 0.5f)) * 0.5f);
      text_pos.x = rec.x + RN_PARAM_PADDING;
      DrawTriangle((Vector2){x, y}, (Vector2){x + (RN_PARAM_ARROW_SIZE * 0.5f), y + (RN_PARAM_ARROW_SIZE * 0.5f)}, (Vector2){x + RN_PARAM_ARROW_SIZE, y}, draw->style->param_value_fg);
   }
   rn_text_draw(draw, text, text_pos, draw->style->param_value_fg);
} // >>>

static void rn_view_select_node(RN_GraphView *view, RN_Id id, bool is_multi) // <<<
{
   if (!is_multi)
   {
      rn_view_clear_selection(view);
   }

   // Check duplicates
   for (int i = 0; i < view->selection_count; i++)
   {
      if (view->selection[i] == id)
      {
         return;
      }
   }

   // Resize
   if (view->selection_count >= view->selection_capacity)
   {
      view->selection_capacity = (view->selection_capacity == 0) ? 4 : (view->selection_capacity * 2);
      view->selection = realloc(view->selection, view->selection_capacity * sizeof(RN_Id));
   }

   view->selection[view->selection_count++] = id;
} // >>>

static void rn_view_deselect_node(RN_GraphView *view, RN_Id id) // <<<
{
   for (int i = 0; i < view->selection_count; i++)
   {
      if (view->selection[i] == id)
      {
         // order doesn't matter, fill the gap with the last one
         view->selection[i] = view->selection[--view->selection_count];
         return;
      }
   }
} // >>>

static void rn_view_clear_selection(RN_GraphView *view) // <<<
{
   // We don't free the memory here to avoid constant malloc/free usage.
   // We can rely on rn_ui_free to clean up the actual pointer later.
   view->selection_count = 0;
} // >>>

static bool rn_view_is_node_selected(RN_GraphView *view, RN_Id id) // <<<
{
   if (view->selection_count > 0)
   {
      for (int i=0; i < view->selection_count; i++)
      {
         if (view->selection[i] == id)
         {
            return true;
         }
      }
   }
   return false;
} // >>>

static Vector2 rn_view_get_world_pos(RN_GraphView *view, Vector2 screen_pos) // <<<
{
   // Convert Screen (Mouse) coordinates to World (Graph) coordinates
   return Vector2Scale(Vector2Subtract(screen_pos, view->pan), 1.0f / view->zoom);
} // >>>

static void rn_graph_raise_node(RN_GraphData *data, RN_Id node_id) // <<<
{
   int node_idx = rn_graph_get_node_index(data, node_id);
   if (node_idx < 0)
   {
      return;
   }

   // the last node is drawn on top, the order of the others stays the same
   RN_Node n = data->nodes[node_idx];
   for (int i = node_idx; i + 1 < data->node_count; i++)
   {
      data->nodes[i] = data->nodes[i + 1];
   }
   data->nodes[data->node_count - 1] = n;
} // >>>

static void rn_graph_move_selected_nodes(RN_GraphData *data, RN_GraphView *view, Vector2 delta) // <<<
{
   for (int i = 0; i < view->selection_count; i++)
   {
      RN_Node *n = rn_graph_get_node(data, view->selection[i]);
      if (n)
      {
         n->x += delta.x;
         n->y += delta.y;
      }
   }
} // >>>

static void rn_graph_remove_selected_nodes(RN_GraphData *data, RN_GraphView *view) // <<<
{
   for (int i = 0; i < view->selection_count; i++)
   {
      rn_graph_remove_node(data, view->selection[i]);
   }
   rn_view_clear_selection(view);
} // >>>

static void rn_ui_update_idle(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   double now             = GetTime();
   Vector2 m_screen       = GetMousePosition();
   Vector2 m              = rn_view_get_world_pos(draw->view, m_screen);
   draw->ui->pin_hovered  = rn_pin_get_at_pos(draw, data, m, (draw->style->font_size * 0.5f));
   draw->ui->node_hovered = (draw->ui->pin_hovered == RN_NO_ID) ? rn_node_get_at_pos(data, m) : RN_NO_ID;
   draw->ui->param_hovered = rn_param_get_at_pos(draw, data, draw->ui->node_hovered, m);
   draw->ui->mouse_wheel  = GetMouseWheelMove();

   bool multi = rn_ui_is_modifier_down(KEY_LEFT_CONTROL);
   bool shift = rn_ui_is_modifier_down(KEY_LEFT_SHIFT);
   bool alt   = rn_ui_is_modifier_down(KEY_LEFT_ALT);

   bool number_hovered = rn_param_is_number(data, draw->ui->param_hovered);

   // ctrl selects nodes, also on top of a text display
   RN_Param *hovered = rn_graph_get_param(data, draw->ui->param_hovered);
   if (hovered && multi && rn_param_is_display(hovered))
   {
      draw->ui->param_hovered = RN_NO_ID;
   }

   if (IsMouseButtonPressed(MOUSE_MIDDLE_BUTTON) || (shift && !number_hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)))
   {
      // pan works everywhere, also on top of nodes and pins, only number params use shift for fine steps
      draw->ui->state          = RN_UI_PAN;
      draw->ui->mouse_prev_pos = m_screen;
   }
   else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
   {
      if (draw->ui->pin_hovered != RN_NO_ID)
      {
         if (rn_pin_has_link(data, draw->ui->pin_hovered) && rn_pin_has_direction(data, draw->ui->pin_hovered, RN_PIN_DIR_INPUT))
         {
            draw->ui->state = RN_UI_UNLINK;
         }
         else if (rn_pin_has_direction(data, draw->ui->pin_hovered, RN_PIN_DIR_OUTPUT))
         {
            draw->ui->state = RN_UI_LINK;
         }

         draw->ui->pin_clicked = draw->ui->pin_hovered;
      }
      else if (draw->ui->param_hovered != RN_NO_ID)
      {
         rn_graph_raise_node(data, draw->ui->node_hovered);

         RN_ParamType type  = rn_graph_get_param(data, draw->ui->param_hovered)->type;
         bool         reset = alt && (type != RN_PARAM_BOOL) && (type != RN_PARAM_DISPLAY_TEXT);

         draw->ui->node_last_clicked = RN_NO_ID;

         if (reset)
         {
            rn_param_reset(data, draw->ui->param_hovered);
         }
         else
         {
            draw->ui->is_drag_fine      = shift;
            draw->ui->param_clicked     = draw->ui->param_hovered;
            draw->ui->param_start_value = rn_param_get_number(data, draw->ui->param_hovered);
            draw->ui->mouse_press_pos   = m_screen;
            draw->ui->is_mouse_dragged  = false;
            draw->ui->item_hovered      = -1;
            draw->ui->state             = (type == RN_PARAM_SELECT) ? RN_UI_DROPDOWN : RN_UI_PARAM;
         }
      }
      else if (draw->ui->node_hovered != RN_NO_ID)
      {
         if (!multi && (draw->ui->node_last_clicked == draw->ui->node_hovered) && ((now - draw->ui->mouse_last_click_time) < 0.3 /* 300ms */))
         {
            // DOUBLE CLICK -> toggle node collapse
            draw->ui->node_clicked = draw->ui->node_hovered;
            draw->ui->state        = RN_UI_NODE;
         }
         else
         {
            // SINGLE CLICK -> select and move node
            // if the node is already selected we don't know yet if it's a click or a
            // group drag, so the selection is updated on release
            draw->ui->is_mouse_multi_press = multi;
            draw->ui->was_node_selected    = rn_view_is_node_selected(draw->view, draw->ui->node_hovered);
            if (!draw->ui->was_node_selected)
            {
               rn_view_select_node(draw->view, draw->ui->node_hovered, multi);
            }

            rn_graph_raise_node(data, draw->ui->node_hovered);

            draw->ui->mouse_press_pos       = m_screen;
            draw->ui->mouse_prev_pos        = m_screen;
            draw->ui->is_mouse_dragged      = false;
            draw->ui->node_clicked          = draw->ui->node_hovered;
            draw->ui->node_last_clicked     = multi ? RN_NO_ID : draw->ui->node_hovered;
            draw->ui->mouse_last_click_time = now;
            draw->ui->state                 = RN_UI_MOVE;
         }
      }
      else
      {
         if (!multi)
         {
            rn_view_clear_selection(draw->view);
         }
         draw->ui->is_mouse_multi_press = multi;
         draw->ui->mouse_press_pos      = m_screen;
         draw->ui->is_mouse_dragged     = false;
         draw->ui->node_last_clicked    = RN_NO_ID;
         draw->ui->state                = RN_UI_SELECT;
      }
   }
   else if (IsMouseButtonPressed(MOUSE_RIGHT_BUTTON))
   {
      if ((draw->ui->pin_hovered == RN_NO_ID) && (draw->ui->node_hovered == RN_NO_ID))
      {
         rn_ui_open_menu(draw, m_screen);
      }
   }
   else if (IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE))
   {
      rn_graph_remove_selected_nodes(data, draw->view);
   }
   else if (draw->ui->mouse_wheel != 0)
   {
      draw->ui->state = RN_UI_ZOOM;
   }
} // >>>

static void rn_ui_update_move(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   Vector2 m = GetMousePosition();

   if (!draw->ui->is_mouse_dragged && (Vector2Distance(m, draw->ui->mouse_press_pos) > RN_DRAG_THRESHOLD))
   {
      draw->ui->is_mouse_dragged  = true;
      draw->ui->node_last_clicked = RN_NO_ID; // a drag is not the first half of a double click
   }

   if (draw->ui->is_mouse_dragged)
   {
      // mouse_prev_pos is still the press position on the first drag frame, so the nodes catch up
      Vector2 delta = Vector2Subtract(m, draw->ui->mouse_prev_pos);

      // delta is in screen pixels, node positions are in world units
      rn_graph_move_selected_nodes(data, draw->view, Vector2Scale(delta, 1.0f / draw->view->zoom));

      draw->ui->mouse_prev_pos = m;
   }

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      if (!draw->ui->is_mouse_dragged && draw->ui->was_node_selected)
      {
         if (draw->ui->is_mouse_multi_press)
         {
            rn_view_deselect_node(draw->view, draw->ui->node_clicked);
         }
         else
         {
            rn_view_select_node(draw->view, draw->ui->node_clicked, false);
         }
      }

      draw->ui->node_clicked = RN_NO_ID;
      draw->ui->state        = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_link(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   Vector2 m = rn_view_get_world_pos(draw->view, GetMousePosition());
   float hit_radius = (draw->style->font_size * 0.5f);
   draw->ui->pin_hovered = rn_pin_get_at_pos(draw, data, m, hit_radius);

   // only snap to pins that accept the link
   if (!rn_graph_can_link(data, draw->ui->pin_clicked, draw->ui->pin_hovered))
   {
      draw->ui->pin_hovered = RN_NO_ID;
   }

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      RN_Id target_pin = rn_pin_get_at_pos(draw, data, m, hit_radius);

      if (target_pin != RN_NO_ID)
      {
         rn_graph_add_link(data, draw->ui->pin_clicked, target_pin);
      }

      draw->ui->pin_clicked = RN_NO_ID;
      draw->ui->state       = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_unlink(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   Vector2 m = rn_view_get_world_pos(draw->view, GetMousePosition());
   draw->ui->pin_hovered = rn_pin_get_at_pos(draw, data, m, (draw->style->font_size * 0.5f));

   if (draw->ui->link_floating == RN_NO_ID)
   {
      draw->ui->link_floating = rn_pin_get_link(data, draw->ui->pin_clicked);
   }

   RN_Link *link = rn_graph_get_link(data, draw->ui->link_floating);
   if (!link) // link was removed while dragging
   {
      draw->ui->pin_clicked   = RN_NO_ID;
      draw->ui->pin_fixed     = RN_NO_ID;
      draw->ui->link_floating = RN_NO_ID;
      draw->ui->state         = RN_UI_IDLE;
      return;
   }
   draw->ui->pin_fixed = link->from_pin;

   // only snap to pins that accept the link, or back to where it came from
   if ((draw->ui->pin_hovered != draw->ui->pin_clicked) && !rn_graph_can_link(data, draw->ui->pin_fixed, draw->ui->pin_hovered))
   {
      draw->ui->pin_hovered = RN_NO_ID;
   }

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      RN_Id release_target = rn_pin_get_at_pos(draw, data, m, (draw->style->font_size * 0.5f)); // releasing at background or in_pin
      RN_Id link_id        = draw->ui->link_floating;

      if (release_target == RN_NO_ID)
      {
         // only the background removes the link, on a node it stays where it was
         if (rn_node_get_at_pos(data, m) == RN_NO_ID)
         {
            rn_graph_remove_link(data, link_id);
         }
      }
      else
      {
         rn_graph_update_link(data, link_id, release_target);
      }

      draw->ui->pin_clicked   = RN_NO_ID;
      draw->ui->pin_fixed     = RN_NO_ID;
      draw->ui->link_floating = RN_NO_ID;
      draw->ui->state         = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_pan(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   Vector2 m     = GetMousePosition();
   Vector2 delta = Vector2Subtract(m, draw->ui->mouse_prev_pos);

   // Update the camera/pan
   draw->view->pan = Vector2Add(draw->view->pan, delta);

   draw->ui->mouse_prev_pos = m;

   if (!IsMouseButtonDown(MOUSE_LEFT_BUTTON) && !IsMouseButtonDown(MOUSE_MIDDLE_BUTTON))
   {
      draw->ui->state = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_select(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   if (Vector2Distance(GetMousePosition(), draw->ui->mouse_press_pos) > RN_DRAG_THRESHOLD)
   {
      draw->ui->is_mouse_dragged = true;
   }

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      if (draw->ui->is_mouse_dragged)
      {
         Rectangle select_rec = rn_ui_get_select_rec(draw);

         // selects all nodes that are touched, they don't have to be completely inside
         for (int i = 0; i < data->node_count; i++)
         {
            RN_Node *n = &data->nodes[i];
            if (CheckCollisionRecs(select_rec, (Rectangle){n->x, n->y, n->width, n->height}))
            {
               rn_view_select_node(draw->view, n->id, true);
            }
         }
      }

      draw->ui->state = RN_UI_IDLE;
   }
} // >>>

static Rectangle rn_ui_get_select_rec(RN_DrawContext *draw) // <<<
{
   Vector2 a = rn_view_get_world_pos(draw->view, draw->ui->mouse_press_pos);
   Vector2 b = rn_view_get_world_pos(draw->view, GetMousePosition());

   return (Rectangle){ fminf(a.x, b.x), fminf(a.y, b.y), fabsf(a.x - b.x), fabsf(a.y - b.y) };
} // >>>

static void rn_ui_update_zoom(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   // Get where the mouse is in the world BEFORE zoom
   Vector2 mouse_world = rn_view_get_world_pos(draw->view, GetMousePosition());

   // Apply zoom
   draw->view->zoom += draw->ui->mouse_wheel * 0.1f;
   draw->view->zoom  = Clamp(draw->view->zoom, RN_ZOOM_MIN, RN_ZOOM_MAX);

   // Adjust Pan so the point under mouse remains stationary
   // New Offset = MouseScreen - (MouseWorld * NewZoom)
   Vector2 mouse_screen = GetMousePosition();
   draw->view->pan      = Vector2Subtract(mouse_screen, Vector2Scale(mouse_world, draw->view->zoom));

   draw->ui->mouse_wheel = 0.0f;
   draw->ui->state       = RN_UI_IDLE;
} // >>>

static void rn_ui_update_node(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      RN_Node *n = rn_graph_get_node(data, draw->ui->node_clicked);
      if (n)
      {
         n->is_closed = !n->is_closed;
      }
      draw->ui->node_clicked = RN_NO_ID;
      draw->ui->state        = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_param(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   Vector2   m     = GetMousePosition();
   RN_Param *param = rn_graph_get_param(data, draw->ui->param_clicked);

   if (!param) // param was removed while dragging
   {
      draw->ui->param_clicked = RN_NO_ID;
      draw->ui->state         = RN_UI_IDLE;
      return;
   }

   if (!draw->ui->is_mouse_dragged && (Vector2Distance(m, draw->ui->mouse_press_pos) > RN_DRAG_THRESHOLD))
   {
      draw->ui->is_mouse_dragged = true;
      draw->ui->mouse_prev_pos   = m; // count from here, so the value doesn't jump

      if (rn_param_is_display(param))
      {
         // there is nothing to drag in a display, so move the node
         draw->ui->was_node_selected = rn_view_is_node_selected(draw->view, param->node_id);
         if (!draw->ui->was_node_selected)
         {
            rn_view_select_node(draw->view, param->node_id, false);
         }
         draw->ui->is_mouse_multi_press = false;
         draw->ui->mouse_prev_pos       = draw->ui->mouse_press_pos;
         draw->ui->node_clicked         = param->node_id;
         draw->ui->param_clicked        = RN_NO_ID;
         draw->ui->state                = RN_UI_MOVE;
         rn_ui_update_move(draw, data);
         return;
      }
   }

   if ((param->type == RN_PARAM_NUMBER) && draw->ui->is_mouse_dragged)
   {
      bool fine = rn_ui_is_modifier_down(KEY_LEFT_SHIFT);
      if (fine != draw->ui->is_drag_fine)
      {
         // continue from here with the other speed, so the value doesn't jump
         draw->ui->is_drag_fine      = fine;
         draw->ui->param_start_value = param->value_number;
         draw->ui->mouse_prev_pos    = m;
      }

      float distance = m.x - draw->ui->mouse_prev_pos.x;
      rn_param_set_number(data, param->id, rn_param_calc_drag(param, draw->ui->param_start_value, distance, fine));
   }

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      // like a button, releasing somewhere else does nothing
      RN_ParamLayout *layout = rn_view_get_param_layout(draw->view, param->id);
      if ((param->type == RN_PARAM_BOOL) && layout && CheckCollisionPointRec(rn_view_get_world_pos(draw->view, m), layout->value_rec))
      {
         rn_param_set_bool(data, param->id, !param->value_bool);
      }

      if (param->type == RN_PARAM_DISPLAY_TEXT)
      {
         SetClipboardText(param->value_text);
         draw->ui->param_copied      = param->id;
         draw->ui->param_copied_time = GetTime();
      }

      if (!draw->ui->is_mouse_dragged && ((param->type == RN_PARAM_NUMBER) || (param->type == RN_PARAM_TEXT)))
      {
         rn_ui_open_edit(draw, data, param->id);
         return;
      }

      draw->ui->param_clicked = RN_NO_ID;
      draw->ui->state         = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_dropdown(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   Vector2   m     = rn_view_get_world_pos(draw->view, GetMousePosition());
   RN_Param *param = rn_graph_get_param(data, draw->ui->param_clicked);
   bool      close = !param || IsKeyPressed(KEY_ESCAPE);

   draw->ui->item_hovered = -1;

   if (!close)
   {
      for (int i = 0; i < param->item_count; i++)
      {
         if (CheckCollisionPointRec(m, rn_param_calc_item_rec(draw, param, i)))
         {
            draw->ui->item_hovered = i;
         }
      }

      // every click closes the list, also one somewhere else
      if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
      {
         if (draw->ui->item_hovered >= 0)
         {
            rn_param_set_select(data, param->id, draw->ui->item_hovered);
         }
         close = true;
      }
   }

   if (close)
   {
      draw->ui->param_clicked = RN_NO_ID;
      draw->ui->item_hovered  = -1;
      draw->ui->state         = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_draw_dropdown(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   RN_Param *param = rn_graph_get_param(data, draw->ui->param_clicked);
   if (!param) return;

   // highlight the current item as long as the mouse is not on the list
   int item = (draw->ui->item_hovered >= 0) ? draw->ui->item_hovered : param->value_select;

   for (int i = 0; i < param->item_count; i++)
   {
      Rectangle rec      = rn_param_calc_item_rec(draw, param, i);
      Vector2   text_pos = { rec.x + RN_PARAM_PADDING, rec.y + ((rec.height - draw->style->font_size) * 0.5f) };

      DrawRectangleRec(rec, (i == item) ? draw->style->param_value_on : draw->style->param_value_bg);
      rn_text_draw(draw, param->items[i], text_pos, draw->style->param_value_fg);
   }

   Rectangle list_rec = rn_param_calc_item_rec(draw, param, 0);
   list_rec.height   *= param->item_count;
   DrawRectangleLinesEx(list_rec, 1.0f, draw->style->node_border);
} // >>>

static void rn_ui_open_edit(RN_DrawContext *draw, RN_GraphData *data, RN_Id param_id) // <<<
{
   RN_UIContext *ui    = draw->ui;
   RN_Param     *param = rn_graph_get_param(data, param_id);
   if (!param) return;

   ui->text_buffer[0]  = 0;
   ui->text_cursor     = 0;
   ui->text_anchor     = 0;
   ui->text_scroll     = 0;
   ui->is_text_dragged = false;
   ui->param_clicked   = param_id;
   ui->state           = RN_UI_EDIT;

   bool is_number = (param->type == RN_PARAM_NUMBER);
   rn_ui_insert_text(ui, is_number ? rn_param_format_number(param, param->value_number) : param->value_text, is_number);
   ui->text_anchor = 0; // everything is selected, so typing replaces it
} // >>>

static void rn_ui_close_edit(RN_DrawContext *draw, RN_GraphData *data, bool is_confirmed) // <<<
{
   RN_UIContext *ui    = draw->ui;
   RN_Param     *param = rn_graph_get_param(data, ui->param_clicked);

   if (param && is_confirmed)
   {
      if (param->type == RN_PARAM_TEXT)
      {
         rn_param_set_text(data, param->id, ui->text_buffer);
      }
      else if (strcmp(ui->text_buffer, rn_param_format_number(param, param->value_number)) != 0) // the shown number can be rounded
      {
         char  *end   = NULL;
         float  value = strtof(ui->text_buffer, &end);
         if ((end != ui->text_buffer) && (*end == 0)) // otherwise it is not a number, keep the old one
         {
            rn_param_set_number(data, param->id, rn_param_is_whole(param) ? roundf(value) : value);
         }
      }
   }

   ui->param_clicked = RN_NO_ID;
   ui->state         = RN_UI_IDLE;
} // >>>

static void rn_ui_remove_selected_text(RN_UIContext *ui) // <<<
{
   int start = (ui->text_cursor < ui->text_anchor) ? ui->text_cursor : ui->text_anchor;
   int end   = (ui->text_cursor < ui->text_anchor) ? ui->text_anchor : ui->text_cursor;

   memmove(ui->text_buffer + start, ui->text_buffer + end, strlen(ui->text_buffer + end) + 1);
   ui->text_cursor = start;
   ui->text_anchor = start;
} // >>>

static void rn_ui_insert_text(RN_UIContext *ui, const char *text, bool is_number) // <<<
{
   if (!text) return;

   rn_ui_remove_selected_text(ui);

   int length = strlen(ui->text_buffer);
   for (int i = 0; text[i] != 0;)
   {
      int  next = rn_text_get_next_char(text, i);
      int  size = next - i;
      char c    = text[i];

      if (is_number && (c == ',')) c = '.';

      bool is_valid = is_number ? ((size == 1) && strchr("0123456789.-+", c)) : (((unsigned char)c >= 32) && (c != 127));
      if (is_valid)
      {
         if (length + size >= RN_TEXT_MAX) break;

         memmove(ui->text_buffer + ui->text_cursor + size, ui->text_buffer + ui->text_cursor, length - ui->text_cursor + 1);
         memcpy(ui->text_buffer + ui->text_cursor, text + i, size);
         ui->text_buffer[ui->text_cursor] = c;
         ui->text_cursor += size;
         length          += size;
      }
      i = next;
   }
   ui->text_anchor = ui->text_cursor;
} // >>>

static void rn_ui_scroll_text(RN_DrawContext *draw, Rectangle value_rec) // <<<
{
   RN_UIContext *ui     = draw->ui;
   float         width  = value_rec.width - (RN_PARAM_PADDING * 2.0f);
   int           length = strlen(ui->text_buffer);

   if (ui->text_scroll > length) ui->text_scroll = length;

   // fill the free space on the right after removing text
   while ((ui->text_scroll > 0) && (rn_text_measure_range(draw, ui->text_buffer, rn_text_get_prev_char(ui->text_buffer, ui->text_scroll), length) <= width))
   {
      ui->text_scroll = rn_text_get_prev_char(ui->text_buffer, ui->text_scroll);
   }

   // keep the cursor visible
   if (ui->text_cursor < ui->text_scroll) ui->text_scroll = ui->text_cursor;
   while ((ui->text_scroll < ui->text_cursor) && (rn_text_measure_range(draw, ui->text_buffer, ui->text_scroll, ui->text_cursor) > width))
   {
      ui->text_scroll = rn_text_get_next_char(ui->text_buffer, ui->text_scroll);
   }
} // >>>

static int rn_ui_get_cursor_at_pos(RN_DrawContext *draw, Rectangle value_rec, Vector2 pos) // <<<
{
   const char *text = draw->ui->text_buffer;
   float       x    = pos.x - value_rec.x - RN_PARAM_PADDING;
   int         i    = draw->ui->text_scroll;

   // outside on the left, go one back so that the text scrolls while selecting
   if (x < 0.0f) return rn_text_get_prev_char(text, i);

   while (text[i] != 0)
   {
      int   next   = rn_text_get_next_char(text, i);
      float left   = rn_text_measure_range(draw, text, draw->ui->text_scroll, i);
      float right  = rn_text_measure_range(draw, text, draw->ui->text_scroll, next);
      if (x < (left + right) * 0.5f) break;
      i = next;
   }
   return i;
} // >>>

static void rn_ui_update_text(RN_DrawContext *draw, Rectangle rec, Vector2 m, bool is_number) // <<<
{
   RN_UIContext *ui      = draw->ui;
   char         *text    = ui->text_buffer;
   bool          shift   = rn_ui_is_modifier_down(KEY_LEFT_SHIFT);
   bool          command = rn_ui_is_modifier_down(KEY_LEFT_CONTROL) || rn_ui_is_modifier_down(KEY_LEFT_SUPER);

   // mouse <<<
   if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(m, rec))
   {
      ui->text_cursor     = rn_ui_get_cursor_at_pos(draw, rec, m);
      ui->text_anchor     = shift ? ui->text_anchor : ui->text_cursor;
      ui->is_text_dragged = true;
   }
   else if (ui->is_text_dragged)
   {
      ui->text_cursor = rn_ui_get_cursor_at_pos(draw, rec, m);
   }

   if (!IsMouseButtonDown(MOUSE_LEFT_BUTTON))
   {
      ui->is_text_dragged = false;
   }
   // >>>

   // characters <<<
   for (int codepoint = GetCharPressed(); codepoint > 0; codepoint = GetCharPressed())
   {
      int         size = 0;
      const char *utf8 = CodepointToUTF8(codepoint, &size);
      char        character[5] = {0};
      memcpy(character, utf8, size);
      rn_ui_insert_text(ui, character, is_number);
   }
   // >>>

   // remove <<<
   bool backspace = IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE);
   bool delete    = IsKeyPressed(KEY_DELETE)    || IsKeyPressedRepeat(KEY_DELETE);
   if (backspace || delete)
   {
      if (ui->text_cursor == ui->text_anchor)
      {
         ui->text_anchor = backspace ? rn_text_get_prev_char(text, ui->text_cursor) : rn_text_get_next_char(text, ui->text_cursor);
      }
      rn_ui_remove_selected_text(ui);
   }
   // >>>

   // cursor <<<
   bool left  = IsKeyPressed(KEY_LEFT)  || IsKeyPressedRepeat(KEY_LEFT);
   bool right = IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT);
   bool home  = IsKeyPressed(KEY_HOME)  || (left  && command);
   bool end   = IsKeyPressed(KEY_END)   || (right && command);
   if (left || right || home || end)
   {
      bool selected = (ui->text_cursor != ui->text_anchor);

      if      (home) ui->text_cursor = 0;
      else if (end)  ui->text_cursor = strlen(text);
      else if (selected && !shift)
      {
         // jump to the end of the selection
         bool cursor_is_left = (ui->text_cursor < ui->text_anchor);
         ui->text_cursor     = (left == cursor_is_left) ? ui->text_cursor : ui->text_anchor;
      }
      else ui->text_cursor = left ? rn_text_get_prev_char(text, ui->text_cursor) : rn_text_get_next_char(text, ui->text_cursor);

      if (!shift) ui->text_anchor = ui->text_cursor;
   }
   // >>>

   // clipboard <<<
   if (command && IsKeyPressed(KEY_A))
   {
      ui->text_anchor = 0;
      ui->text_cursor = strlen(text);
   }
   if (command && (IsKeyPressed(KEY_C) || IsKeyPressed(KEY_X)) && (ui->text_cursor != ui->text_anchor))
   {
      int  start = (ui->text_cursor < ui->text_anchor) ? ui->text_cursor : ui->text_anchor;
      int  size  = abs(ui->text_cursor - ui->text_anchor);
      char selected_text[RN_TEXT_MAX];
      memcpy(selected_text, text + start, size);
      selected_text[size] = 0;
      SetClipboardText(selected_text);

      if (IsKeyPressed(KEY_X)) rn_ui_remove_selected_text(ui);
   }
   if (command && IsKeyPressed(KEY_V))
   {
      rn_ui_insert_text(ui, GetClipboardText(), is_number);
   }
   // >>>

   rn_ui_scroll_text(draw, rec);
} // >>>

static void rn_ui_update_edit(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   Vector2         m      = rn_view_get_world_pos(draw->view, GetMousePosition());
   RN_Param       *param  = rn_graph_get_param(data, draw->ui->param_clicked);
   RN_ParamLayout *layout = rn_view_get_param_layout(draw->view, draw->ui->param_clicked);

   if (!param || !layout) // param was removed while typing
   {
      rn_ui_close_edit(draw, data, false);
      return;
   }

   bool pressed = IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && !CheckCollisionPointRec(m, layout->value_rec);
   if (pressed || IsMouseButtonPressed(MOUSE_MIDDLE_BUTTON) || IsMouseButtonPressed(MOUSE_RIGHT_BUTTON))
   {
      // a click somewhere else confirms and then does what it always does
      rn_ui_close_edit(draw, data, true);
      rn_ui_update_idle(draw, data);
      return;
   }

   rn_ui_update_text(draw, layout->value_rec, m, param->type == RN_PARAM_NUMBER);

   if (IsKeyPressed(KEY_ESCAPE))
   {
      rn_ui_close_edit(draw, data, false);
   }
   else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
   {
      rn_ui_close_edit(draw, data, true);
   }
   else if (IsKeyPressed(KEY_TAB))
   {
      bool  shift   = rn_ui_is_modifier_down(KEY_LEFT_SHIFT);
      RN_Id next_id = rn_param_get_next_edit(data, param->id, shift ? -1 : 1);
      rn_ui_close_edit(draw, data, true);
      rn_ui_open_edit(draw, data, next_id);
   }
} // >>>

static void rn_ui_draw_edit(RN_DrawContext *draw, Rectangle value_rec) // <<<
{
   RN_UIContext *ui    = draw->ui;
   const char   *text  = ui->text_buffer;
   float         width = value_rec.width - (RN_PARAM_PADDING * 2.0f);
   Vector2       pos   = { value_rec.x + RN_PARAM_PADDING, value_rec.y + ((value_rec.height - draw->style->font_size) * 0.5f) };

   // visible part of the text
   int start = ui->text_scroll;
   int end   = start;
   while ((text[end] != 0) && (rn_text_measure_range(draw, text, start, rn_text_get_next_char(text, end)) <= width)) end = rn_text_get_next_char(text, end);

   // selection
   int select_start = (ui->text_cursor < ui->text_anchor) ? ui->text_cursor : ui->text_anchor;
   int select_end   = (ui->text_cursor < ui->text_anchor) ? ui->text_anchor : ui->text_cursor;
   if (select_start < start) select_start = start;
   if (select_end   > end)   select_end   = end;
   if (select_start < select_end)
   {
      float x1 = pos.x + rn_text_measure_range(draw, text, start, select_start);
      float x2 = pos.x + rn_text_measure_range(draw, text, start, select_end);
      DrawRectangleRec((Rectangle){x1, pos.y - 1.0f, x2 - x1, draw->style->font_size + 2.0f}, draw->style->param_value_on);
   }

   rn_text_draw_range(draw, text, start, end, pos, draw->style->param_value_fg);

   // blinking cursor
   if (fmod(GetTime(), 1.0) < 0.5)
   {
      float x = pos.x + rn_text_measure_range(draw, text, start, ui->text_cursor);
      DrawRectangleRec((Rectangle){x, pos.y - 1.0f, 1.0f, draw->style->font_size + 2.0f}, draw->style->param_value_fg);
   }

   DrawRectangleRoundedLinesEx(value_rec, RN_PARAM_ROUNDNESS, 6, 1.0f, draw->style->node_highlight);
} // >>>

static void rn_ui_open_menu(RN_DrawContext *draw, Vector2 pos) // <<<
{
   RN_UIContext *ui = draw->ui;
   if (!draw->pool || (draw->pool->type_count == 0)) return;

   ui->text_buffer[0]  = 0;
   ui->text_cursor     = 0;
   ui->text_anchor     = 0;
   ui->text_scroll     = 0;
   ui->is_text_dragged = false;
   ui->mouse_press_pos = pos; // the new node is added here
   ui->mouse_prev_pos  = pos;
   ui->menu_scroll     = 0.0f;
   ui->state           = RN_UI_MENU;

   rn_ui_update_menu_rows(ui, draw->pool);
   rn_ui_move_menu_row(ui, -1, 1);

   ui->menu_width = RN_MENU_WIDTH;
   for (int i = 0; i < ui->menu_row_count; i++)
   {
      ui->menu_width = fmaxf(ui->menu_width, rn_text_measure(draw, ui->menu_rows[i].text) + (RN_MENU_PADDING * 5.0f));
   }

   // keep the complete menu inside of the window
   ui->menu_pos   = (Vector2){0};
   Rectangle rec  = rn_ui_calc_menu_rec(draw);
   ui->menu_pos.x = fmaxf(0.0f, fminf(pos.x, GetScreenWidth()  - rec.width));
   ui->menu_pos.y = fmaxf(0.0f, fminf(pos.y, GetScreenHeight() - rec.height));
} // >>>

static void rn_ui_update_menu_rows(RN_UIContext *ui, RN_Pool *pool) // <<<
{
   ui->menu_row_count = 0;

   // every type can have its own category, so there are never more rows than that
   if (ui->menu_row_capacity < pool->type_count * 2)
   {
      ui->menu_row_capacity = pool->type_count * 2;
      ui->menu_rows         = realloc(ui->menu_rows, sizeof(RN_MenuRow) * ui->menu_row_capacity);
   }

   for (int i = 0; i < pool->type_count; i++)
   {
      const char *category = pool->types[i].category;

      // categories are shown in the order they are used first
      bool is_done = false;
      for (int j = 0; j < i; j++)
      {
         if (strcmp(pool->types[j].category, category) == 0) is_done = true;
      }
      if (is_done) continue;

      bool has_title = false;
      for (int j = i; j < pool->type_count; j++)
      {
         RN_NodeType *type = &pool->types[j];
         if (strcmp(type->category, category) != 0) continue;
         if (!rn_text_contains(type->label, ui->text_buffer) && !rn_text_contains(type->name, ui->text_buffer)) continue;

         if (!has_title)
         {
            ui->menu_rows[ui->menu_row_count++] = (RN_MenuRow){ RN_NO_ID, category };
            has_title = true;
         }
         ui->menu_rows[ui->menu_row_count++] = (RN_MenuRow){ type->id, type->label };
      }
   }
} // >>>

static void rn_ui_move_menu_row(RN_UIContext *ui, int row, int direction) // <<<
{
   // next row that is not a title, stays where it was if there is none
   for (int i = row + direction; (i >= 0) && (i < ui->menu_row_count); i += direction)
   {
      if (ui->menu_rows[i].type_id != RN_NO_ID)
      {
         ui->menu_row_selected = i;

         // keep it visible, together with the title of the category
         int first = (ui->menu_rows[i - 1].type_id == RN_NO_ID) ? i - 1 : i; // row 0 is always a title
         if (ui->menu_scroll > first)                  ui->menu_scroll = first;
         if (ui->menu_scroll < i - RN_MENU_ROWS + 1)   ui->menu_scroll = i - RN_MENU_ROWS + 1;
         return;
      }
   }
   if (row < 0) ui->menu_row_selected = -1;
} // >>>

static Rectangle rn_ui_calc_menu_rec(RN_DrawContext *draw) // <<<
{
   RN_UIContext *ui = draw->ui;

   // search field and rows, at least one for the message that nothing was found
   int row_count = (ui->menu_row_count < RN_MENU_ROWS) ? ui->menu_row_count : RN_MENU_ROWS;
   if (row_count < 1) row_count = 1;

   float row_h = draw->style->font_size + RN_MENU_PADDING;
   return (Rectangle){ ui->menu_pos.x, ui->menu_pos.y, ui->menu_width, ((row_count + 1) * row_h) + (RN_MENU_PADDING * 3.0f) };
} // >>>

static Rectangle rn_ui_calc_menu_row_rec(RN_DrawContext *draw, int row) // <<<
{
   // row -1 is the search field, 0 the first visible row
   Rectangle rec   = rn_ui_calc_menu_rec(draw);
   float     row_h = draw->style->font_size + RN_MENU_PADDING;
   float     y     = rec.y + RN_MENU_PADDING + ((row + 1) * row_h) + ((row >= 0) ? RN_MENU_PADDING : 0.0f);
   return (Rectangle){ rec.x + RN_MENU_PADDING, y, rec.width - (RN_MENU_PADDING * 2.0f), row_h };
} // >>>

static void rn_ui_update_menu(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   RN_UIContext *ui = draw->ui;
   Vector2       m  = GetMousePosition();

   if (!draw->pool || IsKeyPressed(KEY_ESCAPE))
   {
      ui->state = RN_UI_IDLE;
      return;
   }

   // a click somewhere else closes the menu, a right click opens it there
   bool inside = CheckCollisionPointRec(m, rn_ui_calc_menu_rec(draw));
   if (!inside && (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) || IsMouseButtonPressed(MOUSE_RIGHT_BUTTON) || IsMouseButtonPressed(MOUSE_MIDDLE_BUTTON)))
   {
      ui->state = RN_UI_IDLE;
      if (!IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
      {
         rn_ui_update_idle(draw, data);
      }
      return;
   }

   // search
   char last_text[RN_TEXT_MAX];
   strcpy(last_text, ui->text_buffer);
   rn_ui_update_text(draw, rn_ui_calc_menu_row_rec(draw, -1), m, false);
   rn_ui_update_menu_rows(ui, draw->pool);
   if (strcmp(last_text, ui->text_buffer) != 0)
   {
      ui->menu_scroll = 0.0f;
      rn_ui_move_menu_row(ui, -1, 1);
   }

   // keyboard
   if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)) rn_ui_move_menu_row(ui, ui->menu_row_selected,  1);
   if (IsKeyPressed(KEY_UP)   || IsKeyPressedRepeat(KEY_UP))   rn_ui_move_menu_row(ui, ui->menu_row_selected, -1);

   // mouse, only if it was used, otherwise it would fight with the keyboard
   float wheel      = GetMouseWheelMove();
   float max_scroll = fmaxf(0.0f, ui->menu_row_count - RN_MENU_ROWS);
   ui->menu_scroll  = Clamp(ui->menu_scroll - wheel, 0.0f, max_scroll);

   bool pressed = IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
   bool clicked = false;
   if (pressed || (wheel != 0.0f) || (Vector2Distance(m, ui->mouse_prev_pos) > 0.0f))
   {
      for (int i = 0; (i < RN_MENU_ROWS) && (i + (int)ui->menu_scroll < ui->menu_row_count); i++)
      {
         int row = i + (int)ui->menu_scroll;
         if ((ui->menu_rows[row].type_id != RN_NO_ID) && CheckCollisionPointRec(m, rn_ui_calc_menu_row_rec(draw, i)))
         {
            ui->menu_row_selected = row;
            clicked               = pressed;
         }
      }
   }
   ui->mouse_prev_pos = m;

   // add node
   bool enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
   if ((enter || clicked) && (ui->menu_row_selected >= 0) && (ui->menu_row_selected < ui->menu_row_count))
   {
      RN_Id node_id = rn_graph_add_node_from_type(data, draw->pool, ui->menu_rows[ui->menu_row_selected].type_id);
      rn_node_set_pos(data, node_id, rn_view_get_world_pos(draw->view, ui->mouse_press_pos));
      rn_view_select_node(draw->view, node_id, false);
      ui->state = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_draw_menu(RN_DrawContext *draw) // <<<
{
   RN_UIContext *ui       = draw->ui;
   Rectangle     menu_rec = rn_ui_calc_menu_rec(draw);
   Rectangle     text_rec = rn_ui_calc_menu_row_rec(draw, -1);
   Color         fg       = draw->style->pin_label;
   Color         title_fg = Fade(fg, 0.6f);

   // we are inside of the camera, go back to screen coordinates
   Vector2 origin = rn_view_get_world_pos(draw->view, (Vector2){0.0f, 0.0f});
   rlPushMatrix();
   rlTranslatef(origin.x, origin.y, 0.0f);
   rlScalef(1.0f / draw->view->zoom, 1.0f / draw->view->zoom, 1.0f);

   DrawRectangleRec(menu_rec, draw->style->node_bg);
   DrawRectangleLinesEx(menu_rec, 1.0f, draw->style->node_border);

   DrawRectangleRounded(text_rec, RN_PARAM_ROUNDNESS, 6, draw->style->param_value_bg);
   rn_ui_draw_edit(draw, text_rec);
   if (ui->text_buffer[0] == 0)
   {
      rn_text_draw(draw, "Search", (Vector2){text_rec.x + RN_PARAM_PADDING, text_rec.y + (RN_MENU_PADDING * 0.5f)}, Fade(draw->style->param_value_fg, 0.5f));
   }

   for (int i = 0; (i < RN_MENU_ROWS) && (i + (int)ui->menu_scroll < ui->menu_row_count); i++)
   {
      int         row      = i + (int)ui->menu_scroll;
      RN_MenuRow *menu_row = &ui->menu_rows[row];
      Rectangle   rec      = rn_ui_calc_menu_row_rec(draw, i);
      Vector2     text_pos = { rec.x + RN_MENU_PADDING, rec.y + (RN_MENU_PADDING * 0.5f) };

      if (menu_row->type_id == RN_NO_ID)
      {
         rn_text_draw(draw, menu_row->text, text_pos, title_fg);
         continue;
      }

      bool is_selected = (row == ui->menu_row_selected);
      if (is_selected)
      {
         DrawRectangleRounded(rec, RN_PARAM_ROUNDNESS, 6, draw->style->param_value_on);
      }
      text_pos.x += RN_MENU_PADDING * 2.0f;
      rn_text_draw(draw, menu_row->text, text_pos, is_selected ? draw->style->param_value_fg : fg);
   }

   if (ui->menu_row_count == 0)
   {
      Rectangle rec = rn_ui_calc_menu_row_rec(draw, 0);
      rn_text_draw(draw, "Nothing found", (Vector2){rec.x + RN_MENU_PADDING, rec.y + (RN_MENU_PADDING * 0.5f)}, title_fg);
   }
   else if (ui->menu_row_count > RN_MENU_ROWS)
   {
      // scroll bar
      Rectangle first  = rn_ui_calc_menu_row_rec(draw, 0);
      float     height = first.height * RN_MENU_ROWS;
      float     scale  = height / ui->menu_row_count;
      DrawRectangleRec((Rectangle){menu_rec.x + menu_rec.width - 4.0f, first.y + ((int)ui->menu_scroll * scale), 2.0f, RN_MENU_ROWS * scale}, draw->style->node_border);
   }

   rlPopMatrix();
} // >>>

static bool rn_text_contains(const char *text, const char *part) // <<<
{
   // ignores upper and lower case
   for (;; text++)
   {
      int i = 0;
      while ((part[i] != 0) && (tolower((unsigned char)text[i]) == tolower((unsigned char)part[i]))) i++;

      if (part[i] == 0) return true;
      if (*text   == 0) return false;
   }
} // >>>

static int rn_text_get_next_char(const char *text, int pos) // <<<
{
   if (text[pos] == 0) return pos;

   // skip the remaining bytes of an UTF-8 character
   pos++;
   while ((text[pos] & 0xC0) == 0x80) pos++;
   return pos;
} // >>>

static int rn_text_get_prev_char(const char *text, int pos) // <<<
{
   if (pos <= 0) return 0;

   pos--;
   while ((pos > 0) && ((text[pos] & 0xC0) == 0x80)) pos--;
   return pos;
} // >>>

static bool rn_text_parse_number(const char *text, float *value) // <<<
{
   char  *end    = NULL;
   float  number = strtof(text, &end);
   if ((end == text) || (*end != 0) || !isfinite(number))
   {
      return false;
   }
   *value = number;
   return true;
} // >>>

static char * rn_text_copy(const char *text) // <<<
{
   if (!text) text = "";

   size_t  size = strlen(text) + 1;
   char   *copy = malloc(size);
   if (copy) memcpy(copy, text, size);
   return copy;
} // >>>

static float rn_text_measure_range(RN_DrawContext *draw, const char *text, int start, int end) // <<<
{
   // sum up the characters, includes the spacing after the last one
   float width = 0.0f;
   while (start < end)
   {
      int  next         = rn_text_get_next_char(text, start);
      char character[8] = {0};
      if (next - start < (int)sizeof(character))
      {
         memcpy(character, text + start, next - start);
         width += rn_text_measure(draw, character) + draw->style->font_spacing;
      }
      start = next;
   }
   return width;
} // >>>

static float rn_text_draw_wrapped(RN_DrawContext *draw, const char *text, Rectangle rec, Color color, bool is_measure_only) // <<<
{
   // returns the height of the text, lines that don't fit into the height are not drawn
   float line_h = draw->style->font_size * 1.25f;
   float height = 0.0f;
   int   start  = 0;

   while ((text[start] != 0) && (height + draw->style->font_size <= rec.height))
   {
      float width = 0.0f;
      int   end   = start;
      int   space = -1; // last position where the line can be broken

      while ((text[end] != 0) && (text[end] != '\n'))
      {
         int   next       = rn_text_get_next_char(text, end);
         float char_width = rn_text_measure_range(draw, text, end, next);
         if ((width + char_width > rec.width) && (end > start))
         {
            if (space > start) end = space;
            break;
         }
         if (text[end] == ' ') space = end;
         width += char_width;
         end    = next;
      }

      // the character at the end of the line is not needed anymore
      int  next_start = ((text[end] == '\n') || (text[end] == ' ')) ? end + 1 : end;
      bool is_cut     = (text[next_start] != 0) && (height + line_h + draw->style->font_size > rec.height);

      if (!is_measure_only)
      {
         if (is_cut)
         {
            // show that there is more
            float dots = rn_text_measure(draw, "...") + draw->style->font_spacing;
            while ((end > start) && (rn_text_measure_range(draw, text, start, end) + dots > rec.width)) end = rn_text_get_prev_char(text, end);
            rn_text_draw(draw, "...", (Vector2){rec.x + rn_text_measure_range(draw, text, start, end), rec.y + height}, color);
         }
         rn_text_draw_range(draw, text, start, end, (Vector2){rec.x, rec.y + height}, color);
      }
      height += line_h;
      start   = next_start;
   }
   return height;
} // >>>

static void rn_text_draw_range(RN_DrawContext *draw, const char *text, int start, int end, Vector2 pos, Color color) // <<<
{
   char range[RN_TEXT_MAX];
   int  size = end - start;
   if (size >= RN_TEXT_MAX) size = RN_TEXT_MAX - 1;

   memcpy(range, text + start, size);
   range[size] = 0;
   rn_text_draw(draw, range, pos, color);
} // >>>

static RN_NodeType * rn_pool_get_type(RN_Pool *pool, RN_Id type_id) // <<<
{
   for (int i = 0; i < pool->type_count; i++)
   {
      if (pool->types[i].id == type_id)
      {
         return &pool->types[i];
      }
   }
   return NULL;
} // >>>

static bool rn_pool_has_pin_type(RN_Pool *pool, RN_PinType type) // <<<
{
   return ((int)type >= RN_PIN_ANY) && ((int)type < RN_PIN_CUSTOM + pool->pin_type_count);
} // >>>

static RN_FreeValue rn_pool_get_free_value(RN_Pool *pool, RN_PinType type) // <<<
{
   if (!rn_pool_has_pin_type(pool, type)) return NULL;
   return (type < RN_PIN_CUSTOM) ? pool->free_values[type] : pool->pin_types[type - RN_PIN_CUSTOM].free_value;
} // >>>

static RN_TypeItem * rn_type_new_item(RN_NodeType *type) // <<<
{
   type->items = realloc(type->items, sizeof(RN_TypeItem) * (type->item_count + 1));

   RN_TypeItem *item = &type->items[type->item_count++];
   memset(item, 0, sizeof(*item));
   return item;
} // >>>

static RN_TypeItem * rn_type_new_param(RN_Pool *pool, RN_Id type_id, const char *name, RN_ParamType param_type) // <<<
{
   RN_NodeType *type = rn_pool_get_type(pool, type_id);
   if (!type || !name)
   {
      return NULL;
   }

   for (int i = 0; i < type->item_count; i++)
   {
      if (type->items[i].is_param && (strcmp(type->items[i].param.name, name) == 0))
      {
         return NULL;
      }
   }

   RN_TypeItem *item = rn_type_new_item(type);
   item->is_param    = true;
   item->param.name  = rn_text_copy(name);
   item->param.type  = param_type;
   return item;
} // >>>

static void rn_type_free_item(RN_TypeItem *item) // <<<
{
   // the names are const in nodes because they belong to someone else, here they belong to the type
   free((char *)item->pin.name);
   free((char *)item->param.name);
   free(item->param.value_text);
   for (int i = 0; i < item->param.item_count; i++)
   {
      free((char *)item->param.items[i]);
   }
   free(item->param.items);
} // >>>

static bool rn_run_is_end_node(RN_Run *run, RN_Node *n) // <<<
{
   RN_NodeType *type = rn_pool_get_type(run->pool, rn_pool_get_type_id(run->pool, n->type));
   return type && type->action && (n->pin_out_count == 0);
} // >>>

static void rn_run_init(RN_Run *run, RN_GraphData *data, RN_Pool *pool) // <<<
{
   memset(run, 0, sizeof(*run));
   run->data       = data;
   run->pool       = pool;
   run->outputs    = calloc(data->pin_count + 1, sizeof(void *));
   run->has_output = calloc(data->pin_count + 1, sizeof(bool));
} // >>>

static void rn_run_free(RN_Run *run) // <<<
{
   for (int i = 0; i < run->value_count; i++)
   {
      if (run->values[i].free_value) run->values[i].free_value(run->values[i].value);
   }
   free(run->values);
   free(run->outputs);
   free(run->has_output);
} // >>>

static bool rn_run_has_error(RN_Run *run) // <<<
{
   return (run->is_preview ? run->error_text[0] : run->data->error_text[0]) != 0;
} // >>>

static void rn_run_mark_sources(RN_Run *run, const RN_Id *order, bool *is_needed, int count) // <<<
{
   // go backwards to find all nodes that the needed ones depend on, is_needed has the same index as order
   RN_GraphData *data = run->data;

   for (int i = count - 1; i >= 0; i--)
   {
      if (!is_needed[i]) continue;

      for (int j = 0; j < data->link_count; j++)
      {
         if (rn_pin_get_node_id(data, data->links[j].to_pin) != order[i]) continue;

         RN_Id source_id = rn_pin_get_node_id(data, data->links[j].from_pin);
         for (int k = 0; k < i; k++)
         {
            if (order[k] == source_id) is_needed[k] = true;
         }
      }
   }
} // >>>

static bool rn_run_call_action(RN_Run *run, RN_Id node_id) // <<<
{
   RN_GraphData *data = run->data;
   RN_Node      *n    = rn_graph_get_node(data, node_id);

   run->node_id = node_id;
   run->type    = rn_pool_get_type(run->pool, rn_pool_get_type_id(run->pool, n->type));

   if (!run->type || !run->type->action)
   {
      return rn_run_set_error(run, "This node has no action");
   }

   if (!run->type->action(run))
   {
      return rn_run_set_error(run, "The action failed"); // only used if the action didn't set an error
   }

   // the next nodes would think that they are not linked
   for (int i = 0; i < data->pin_count; i++)
   {
      RN_Pin *p = &data->pins[i];
      if ((p->node_id == node_id) && (p->direction == RN_PIN_DIR_OUTPUT) && rn_pin_has_link(data, p->id) && !run->has_output[i])
      {
         return rn_run_set_error(run, TextFormat("The action didn't set the output \"%s\"", p->name));
      }
   }

   return !rn_run_has_error(run); // also fails if a wrong name was used
} // >>>

static RN_Id rn_run_get_param_id(RN_Run *run, const char *name, RN_ParamType type) // <<<
{
   RN_Id     param_id = rn_node_get_param_id(run->data, run->node_id, name);
   RN_Param *param    = rn_graph_get_param(run->data, param_id);
   if (!param || (param->type != type))
   {
      rn_run_set_error(run, TextFormat("The action uses a parameter \"%s\" that doesn't exist or has another type", name ? name : ""));
      return RN_NO_ID;
   }
   return param_id;
} // >>>

static RN_Job * rn_graph_get_job(RN_GraphData *data, RN_Id node_id) // <<<
{
   for (int i = 0; i < data->job_count; i++)
   {
      if (data->jobs[i].node_id == node_id)
      {
         return &data->jobs[i];
      }
   }
   return NULL;
} // >>>

static bool rn_graph_finish_job(RN_GraphData *data, int job_idx, RN_CommandResult result) // <<<
{
   // remove it from the list first, so that the node doesn't look busy anymore
   RN_Job job = data->jobs[job_idx];
   for (int i = job_idx; i + 1 < data->job_count; i++)
   {
      data->jobs[i] = data->jobs[i + 1];
   }
   data->job_count--;

   int            out_size = 0;
   int            err_size = 0;
   unsigned char *output   = rn_file_read(job.out, &out_size);
   unsigned char *error    = rn_file_read(job.err, &err_size);

   result.output = output ? output : (const unsigned char *)"";
   result.size   = out_size;
   if (!result.error)
   {
      result.error = error ? (const char *)error : "";
   }

   RN_Run run  = {0};
   run.data    = data;
   run.pool    = job.pool;
   run.node_id = job.node_id;
   RN_Node *n  = rn_graph_get_node(data, job.node_id);
   run.type    = n ? rn_pool_get_type(job.pool, rn_pool_get_type_id(job.pool, n->type)) : NULL;

   bool is_ok = job.done ? job.done(&run, &result, job.userdata) : result.is_ok;
   is_ok      = is_ok && !result.is_cancelled && (data->error_text[0] == 0); // done decides if a failed command is an error
   if (!is_ok)
   {
      rn_run_set_error(&run, "The command failed"); // only used if there is no error yet
   }

   free(output);
   free(error);
   if (job.out) fclose(job.out);
   if (job.err) fclose(job.err);
   for (int i = 0; job.args[i]; i++)
   {
      free(job.args[i]);
   }
   free(job.args);
   return is_ok;
} // >>>

static void rn_graph_cancel_job(RN_GraphData *data, int job_idx) // <<<
{
   // cancelling is not an error, keep the one that was there before
   RN_Id error_node_id = data->error_node_id;
   char  error_text[RN_ERROR_MAX];
   strcpy(error_text, data->error_text);

   if (data->jobs[job_idx].is_started)
   {
      rn_job_kill(&data->jobs[job_idx]);
   }
   (void)rn_graph_finish_job(data, job_idx, (RN_CommandResult){ .is_cancelled = true });

   data->error_node_id = error_node_id;
   strcpy(data->error_text, error_text);
} // >>>

static unsigned char * rn_file_read(FILE *file, int *size) // <<<
{
   *size = 0;
   if (!file) return NULL;

   fseek(file, 0, SEEK_END);
   long length = ftell(file);
   rewind(file);

   unsigned char *content = (length >= 0) ? malloc(length + 1) : NULL;
   if (!content) return NULL;

   *size          = (int)fread(content, 1, length, file);
   content[*size] = 0;
   return content;
} // >>>

static void rn_file_write_text(FILE *file, const char *text) // <<<
{
   fputc('"', file);
   for (const char *c = text ? text : ""; *c != 0; c++)
   {
      switch (*c)
      {
         case '"':  fputs("\\\"", file); break;
         case '\\': fputs("\\\\", file); break;
         case '\n': fputs("\\n",  file); break;
         case '\r': fputs("\\r",  file); break;
         default:   fputc(*c, file);     break;
      }
   }
   fputc('"', file);
} // >>>

static void rn_file_write_number(FILE *file, float value) // <<<
{
   // as short as possible without losing precision
   char text[64];
   for (int digits = 6; digits <= 9; digits++)
   {
      snprintf(text, sizeof(text), "%.*g", digits, value);
      if (strtof(text, NULL) == value) break;
   }
   fputs(text, file);
} // >>>

static bool rn_file_get_next_line(RN_FileLine *line) // <<<
{
   // splits the next line that is not empty into words, returns false at the end of the file
   line->word_count = 0;
   line->is_valid   = true;

   while ((line->word_count == 0) && line->is_valid && (*line->pos != 0))
   {
      char *read = line->pos;
      char *end  = read + strcspn(read, "\n");
      line->pos  = (*end != 0) ? end + 1 : end;
      *end       = 0;
      line->number++;

      while (line->is_valid)
      {
         read += strspn(read, " \t\r");
         if (*read == 0) break;

         if (line->word_count == RN_FILE_WORDS)
         {
            line->is_valid = false;
            break;
         }

         // the word is written back without quotes and backslashes, it can only get shorter
         bool  is_quoted = (*read == '"');
         char *write     = read;
         line->words    [line->word_count] = write;
         line->is_quoted[line->word_count] = is_quoted;
         line->word_count++;

         if (is_quoted)
         {
            read++;
            while ((*read != 0) && (*read != '"'))
            {
               if ((*read == '\\') && (read[1] != 0))
               {
                  read++;
                  *write++ = (*read == 'n') ? '\n' : (*read == 'r') ? '\r' : *read;
                  read++;
               }
               else *write++ = *read++;
            }
            line->is_valid = (*read == '"') && ((read[1] == 0) || strchr(" \t\r", read[1]));
            if (*read == '"') read++;
         }
         else
         {
            read += strcspn(read, " \t\r");
            write = read;
         }

         bool is_end = (*read == 0);
         *write      = 0;
         if (is_end) break;
         if (!is_quoted) read++; // was a space, now it is the end of the word
      }
   }
   return (line->word_count > 0) || !line->is_valid;
} // >>>

static void rn_file_set_message(RN_FileLine *line, char *message, const char *text, bool is_error) // <<<
{
   TraceLog(LOG_WARNING, "RAYNODE: Line %d: %s", line->number, text);

   // an error is more important than the things that were ignored before, otherwise keep the first one
   if (message && (is_error || (message[0] == 0)))
   {
      snprintf(message, RN_ERROR_MAX, "Line %d: %s", line->number, text);
   }
} // >>>

static RN_Id rn_file_get_node_id(RN_FileGraph *graph, const char *number) // <<<
{
   for (int i = 0; i < graph->data->node_count; i++)
   {
      if (graph->node_numbers[i] == atoi(number))
      {
         return graph->data->nodes[i].id;
      }
   }
   return RN_NO_ID;
} // >>>

static bool rn_file_load_param(RN_FileLine *line, RN_GraphData *data, RN_Id param_id) // <<<
{
   // returns false if the value doesn't fit, then the param keeps its default
   RN_Param   *param     = rn_graph_get_param(data, param_id);
   const char *value     = line->words[2];
   bool        is_quoted = line->is_quoted[2];
   float       number    = 0.0f;

   if (!param) return false;

   switch (param->type)
   {
      case RN_PARAM_BOOL:
         if (is_quoted || ((strcmp(value, "on") != 0) && (strcmp(value, "off") != 0))) return false;
         rn_param_set_bool(data, param_id, strcmp(value, "on") == 0);
         return true;

      case RN_PARAM_NUMBER:
         if (is_quoted || !rn_text_parse_number(value, &number)) return false;
         rn_param_set_number(data, param_id, number);
         return true;

      case RN_PARAM_SELECT:
         for (int i = 0; is_quoted && (i < param->item_count); i++)
         {
            if (strcmp(param->items[i], value) == 0)
            {
               rn_param_set_select(data, param_id, i);
               return true;
            }
         }
         return false;

      case RN_PARAM_TEXT:
         if (!is_quoted) return false;
         rn_param_set_text(data, param_id, value);
         return true;

      default:
         return false;
   }
} // >>>

static bool rn_file_load_line(RN_FileLine *line, RN_FileGraph *graph, char *message) // <<<
{
   // returns false if the file can't be loaded, things that don't exist anymore are only ignored
   RN_GraphData  *data  = graph->data;
   char         **words = line->words;
   int            count = line->is_valid ? line->word_count : 0;
   float          x = 0.0f, y = 0.0f, zoom = 1.0f;

   if ((count == 4) && (strcmp(words[0], "view") == 0) && rn_text_parse_number(words[1], &x) && rn_text_parse_number(words[2], &y) && rn_text_parse_number(words[3], &zoom))
   {
      graph->pan  = (Vector2){x, y};
      graph->zoom = Clamp(zoom, RN_ZOOM_MIN, RN_ZOOM_MAX);
      return true;
   }

   if (((count == 5) || ((count == 6) && (strcmp(words[5], "closed") == 0))) && (strcmp(words[0], "node") == 0) && (atoi(words[1]) > 0) && rn_text_parse_number(words[3], &x) && rn_text_parse_number(words[4], &y))
   {
      if (rn_file_get_node_id(graph, words[1]) != RN_NO_ID)
      {
         rn_file_set_message(line, message, TextFormat("Node %s exists twice", words[1]), true);
         return false;
      }

      RN_Id node_id = rn_graph_add_node_from_type(data, graph->pool, rn_pool_get_type_id(graph->pool, words[2]));
      if (node_id == RN_NO_ID)
      {
         // without the node it would be lost when the graph is saved again
         rn_file_set_message(line, message, TextFormat("Unknown node type \"%s\"", words[2]), true);
         return false;
      }

      graph->node_numbers = realloc(graph->node_numbers, sizeof(int) * data->node_count);
      graph->node_numbers[data->node_count - 1] = atoi(words[1]);

      rn_node_set_pos(data, node_id, (Vector2){x, y});
      rn_graph_get_node(data, node_id)->is_closed = (count == 6);
      return true;
   }

   if ((count == 3) && (strcmp(words[0], "param") == 0) && (data->node_count > 0))
   {
      RN_Node *n        = &data->nodes[data->node_count - 1];
      RN_Id    param_id = rn_node_get_param_id(data, n->id, words[1]);

      if (param_id == RN_NO_ID)
      {
         rn_file_set_message(line, message, TextFormat("%s has no \"%s\", ignored", n->label, words[1]), false);
      }
      else if (!rn_file_load_param(line, data, param_id))
      {
         rn_file_set_message(line, message, TextFormat("\"%s\" doesn't fit to %s of %s, ignored", words[2], words[1], n->label), false);
      }
      return true;
   }

   if ((count == 5) && (strcmp(words[0], "link") == 0))
   {
      RN_Id from_node_id = rn_file_get_node_id(graph, words[1]);
      RN_Id to_node_id   = rn_file_get_node_id(graph, words[3]);

      if ((from_node_id == RN_NO_ID) || (to_node_id == RN_NO_ID))
      {
         rn_file_set_message(line, message, "The link needs a node that doesn't exist", true);
         return false;
      }

      RN_Id from_pin_id = rn_node_get_pin_id(data, from_node_id, words[2], RN_PIN_DIR_OUTPUT);
      RN_Id to_pin_id   = rn_node_get_pin_id(data, to_node_id,   words[4], RN_PIN_DIR_INPUT);
      if (rn_graph_add_link(data, from_pin_id, to_pin_id) == RN_NO_ID)
      {
         rn_file_set_message(line, message, TextFormat("Link from \"%s\" to \"%s\" is not possible, ignored", words[2], words[4]), false);
      }
      return true;
   }

   rn_file_set_message(line, message, "Can't be read", true);
   return false;
} // >>>

#if defined(_WIN32)
// TODO: CreateProcess, has to be in its own file because windows.h doesn't work together with raylib.h
static bool rn_job_start(RN_Job *job) // <<<
{
   (void)job;
   return false;
} // >>>

static bool rn_job_is_finished(RN_Job *job, bool *is_ok) // <<<
{
   (void)job;
   *is_ok = false;
   return true;
} // >>>

static void rn_job_kill(RN_Job *job) // <<<
{
   (void)job;
} // >>>
#else
static bool rn_job_start(RN_Job *job) // <<<
{
   job->out = tmpfile();
   job->err = tmpfile();
   if (!job->out || !job->err)
   {
      return false;
   }

   // no stdin, some programs would wait for the user
   posix_spawn_file_actions_t actions;
   posix_spawn_file_actions_init(&actions);
   posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
   posix_spawn_file_actions_adddup2(&actions, fileno(job->out), 1);
   posix_spawn_file_actions_adddup2(&actions, fileno(job->err), 2);

   pid_t pid       = 0;
   job->is_started = (posix_spawnp(&pid, job->args[0], &actions, NULL, job->args, environ) == 0);
   job->process_id = pid;

   posix_spawn_file_actions_destroy(&actions);
   return job->is_started;
} // >>>

static bool rn_job_is_finished(RN_Job *job, bool *is_ok) // <<<
{
   int   status = 0;
   pid_t pid    = waitpid(job->process_id, &status, WNOHANG);

   if ((pid == 0) || ((pid < 0) && (errno == EINTR)))
   {
      return false;
   }
   *is_ok = (pid == job->process_id) && WIFEXITED(status) && (WEXITSTATUS(status) == 0);
   return true;
} // >>>

static void rn_job_kill(RN_Job *job) // <<<
{
   kill(job->process_id, SIGKILL);
   while ((waitpid(job->process_id, NULL, 0) < 0) && (errno == EINTR));
} // >>>
#endif
// >>>

// public functions <<<
RN_Pool * rn_pool_new(void) // <<<
{
   RN_Pool *pool = malloc(sizeof *pool);
   if (!pool)
   {
      return NULL;
   }
   memset(pool, 0, sizeof *pool);
   return pool;
} // >>>

void rn_pool_free(RN_Pool *pool) // <<<
{
   if (!pool)
   {
      return;
   }

   for (int i = 0; i < pool->type_count; i++)
   {
      RN_NodeType *type = &pool->types[i];
      for (int j = 0; j < type->item_count; j++)
      {
         rn_type_free_item(&type->items[j]);
      }
      free(type->items);
      free(type->name);
      free(type->label);
      free(type->category);
   }
   for (int i = 0; i < pool->pin_type_count; i++)
   {
      free(pool->pin_types[i].name);
   }
   free(pool->types);
   free(pool->pin_types);
   free(pool);
} // >>>

RN_PinType rn_pool_add_pin_type(RN_Pool *pool, const char *name, RN_Color color) // <<<
{
   if (!name)
   {
      return RN_PIN_UNKNOWN;
   }

   RN_PinType type = rn_pool_get_pin_type(pool, name);
   if (type != RN_PIN_UNKNOWN)
   {
      return type;
   }

   pool->pin_types = realloc(pool->pin_types, sizeof(RN_CustomPinType) * (pool->pin_type_count + 1));
   pool->pin_types[pool->pin_type_count] = (RN_CustomPinType){ rn_text_copy(name), color, NULL };
   return RN_PIN_CUSTOM + pool->pin_type_count++;
} // >>>

RN_PinType rn_pool_get_pin_type(RN_Pool *pool, const char *name) // <<<
{
   static const char *names[RN_PIN_CUSTOM] =
   {
      [RN_PIN_ANY]    = "any",
      [RN_PIN_IMAGE]  = "image",
      [RN_PIN_AUDIO]  = "audio",
      [RN_PIN_VIDEO]  = "video",
      [RN_PIN_TEXT]   = "text",
      [RN_PIN_NUMBER] = "number"
   };

   if (!name)
   {
      return RN_PIN_UNKNOWN;
   }

   for (int i = 0; i < RN_PIN_CUSTOM; i++)
   {
      if (strcmp(names[i], name) == 0) return i;
   }
   for (int i = 0; i < pool->pin_type_count; i++)
   {
      if (strcmp(pool->pin_types[i].name, name) == 0) return RN_PIN_CUSTOM + i;
   }
   return RN_PIN_UNKNOWN;
} // >>>

RN_Id rn_pool_add_type(RN_Pool *pool, const char *name, const char *label, const char *category) // <<<
{
   if (!name || (rn_pool_get_type_id(pool, name) != RN_NO_ID))
   {
      return RN_NO_ID;
   }

   pool->types = realloc(pool->types, sizeof(RN_NodeType) * (pool->type_count + 1));

   RN_NodeType *type = &pool->types[pool->type_count++];

   memset(type, 0, sizeof(*type));
   type->id       = pool->type_count; // types are never removed
   type->name     = rn_text_copy(name);
   type->label    = rn_text_copy(label ? label : name);
   type->category = rn_text_copy(category ? category : "Other");

   return type->id;
} // >>>

RN_Id rn_pool_get_type_id(RN_Pool *pool, const char *name) // <<<
{
   if (!name)
   {
      return RN_NO_ID;
   }

   for (int i = 0; i < pool->type_count; i++)
   {
      if (strcmp(pool->types[i].name, name) == 0)
      {
         return pool->types[i].id;
      }
   }
   return RN_NO_ID;
} // >>>

bool rn_type_add_pin(RN_Pool *pool, RN_Id type_id, const char *name, RN_PinDirection dir, RN_PinType pin_type) // <<<
{
   RN_NodeType *type = rn_pool_get_type(pool, type_id);
   if (!type || !name || !rn_pool_has_pin_type(pool, pin_type))
   {
      return false;
   }

   for (int i = 0; i < type->item_count; i++)
   {
      RN_TypeItem *item = &type->items[i];
      if (!item->is_param && (item->pin.direction == dir) && (strcmp(item->pin.name, name) == 0))
      {
         return false;
      }
   }

   RN_TypeItem *item   = rn_type_new_item(type);
   item->pin.name      = rn_text_copy(name);
   item->pin.direction = dir;
   item->pin.type      = pin_type;
   return true;
} // >>>

bool rn_type_add_param_bool(RN_Pool *pool, RN_Id type_id, const char *name, bool value) // <<<
{
   RN_TypeItem *item = rn_type_new_param(pool, type_id, name, RN_PARAM_BOOL);
   if (!item)
   {
      return false;
   }

   item->param.value_bool = value;
   return true;
} // >>>

bool rn_type_add_param_number(RN_Pool *pool, RN_Id type_id, const char *name, float value, float min, float max, float step) // <<<
{
   RN_TypeItem *item = rn_type_new_param(pool, type_id, name, RN_PARAM_NUMBER);
   if (!item)
   {
      return false;
   }

   item->param.value_number = value;
   item->param.min          = min;
   item->param.max          = max;
   item->param.step         = step;
   return true;
} // >>>

bool rn_type_add_param_select(RN_Pool *pool, RN_Id type_id, const char *name, const char **items, int item_count, int value) // <<<
{
   if (!items || (item_count <= 0))
   {
      return false;
   }

   RN_TypeItem *item = rn_type_new_param(pool, type_id, name, RN_PARAM_SELECT);
   if (!item)
   {
      return false;
   }

   item->param.value_select = value;
   item->param.items        = malloc(sizeof(char *) * item_count);
   item->param.item_count   = item_count;
   for (int i = 0; i < item_count; i++)
   {
      item->param.items[i] = rn_text_copy(items[i]);
   }
   return true;
} // >>>

bool rn_type_add_param_text(RN_Pool *pool, RN_Id type_id, const char *name, const char *value) // <<<
{
   RN_TypeItem *item = rn_type_new_param(pool, type_id, name, RN_PARAM_TEXT);
   if (!item)
   {
      return false;
   }

   item->param.value_text = rn_text_copy(value);
   return true;
} // >>>

bool rn_type_add_display_image(RN_Pool *pool, RN_Id type_id, const char *name, float width, int row_count) // <<<
{
   RN_TypeItem *item = rn_type_new_param(pool, type_id, name, RN_PARAM_DISPLAY_IMAGE);
   if (!item)
   {
      return false;
   }

   item->param.display_width = width;
   item->param.display_rows  = row_count;
   return true;
} // >>>

bool rn_type_add_display_text(RN_Pool *pool, RN_Id type_id, const char *name, float width, int row_count) // <<<
{
   RN_TypeItem *item = rn_type_new_param(pool, type_id, name, RN_PARAM_DISPLAY_TEXT);
   if (!item)
   {
      return false;
   }

   item->param.display_width = width;
   item->param.display_rows  = row_count;
   return true;
} // >>>

bool rn_type_set_color(RN_Pool *pool, RN_Id type_id, RN_Color color) // <<<
{
   RN_NodeType *type = rn_pool_get_type(pool, type_id);
   if (!type || (color < RN_COLOR_DEFAULT) || (color >= RN_COLOR_COUNT))
   {
      return false;
   }

   type->color = color;
   return true;
} // >>>

bool rn_type_set_action(RN_Pool *pool, RN_Id type_id, RN_Action action, void *userdata) // <<<
{
   RN_NodeType *type = rn_pool_get_type(pool, type_id);
   if (!type)
   {
      return false;
   }

   type->action   = action;
   type->userdata = userdata;
   return true;
} // >>>

bool rn_type_set_preview(RN_Pool *pool, RN_Id type_id, const char *display_name, RN_Action preview) // <<<
{
   RN_NodeType *type = rn_pool_get_type(pool, type_id);
   for (int i = 0; type && display_name && (i < type->item_count); i++)
   {
      RN_TypeItem *item = &type->items[i];
      if (item->is_param && rn_param_is_display(&item->param) && (strcmp(item->param.name, display_name) == 0))
      {
         type->preview      = preview;
         type->preview_name = item->param.name;
         return true;
      }
   }
   return false;
} // >>>

void rn_pool_set_free_value(RN_Pool *pool, RN_PinType type, RN_FreeValue free_value) // <<<
{
   if (!rn_pool_has_pin_type(pool, type)) return;

   if (type < RN_PIN_CUSTOM) pool->free_values[type] = free_value;
   else                      pool->pin_types[type - RN_PIN_CUSTOM].free_value = free_value;
} // >>>

bool rn_graph_run(RN_GraphData *data, RN_Pool *pool, RN_GraphView *view) // <<<
{
   if (rn_graph_is_running(data))
   {
      return false;
   }

   data->error_node_id  = RN_NO_ID;
   data->error_text[0]  = 0;
   data->run_start_time = GetTime();

   RN_Run run;
   rn_run_init(&run, data, pool);

   RN_Id *order     = calloc(data->node_count + 1, sizeof(RN_Id));
   bool  *is_needed = calloc(data->node_count + 1, sizeof(bool)); // same index as order
   int    count     = rn_graph_get_run_order(data, order);
   bool   has_end   = false;
   bool   is_ok     = true;

   bool only_selected = false;
   for (int i = 0; view && (i < view->selection_count); i++)
   {
      RN_Node *n = rn_graph_get_node(data, view->selection[i]);
      if (n && rn_run_is_end_node(&run, n)) only_selected = true;
   }

   for (int i = 0; i < count; i++)
   {
      if (rn_run_is_end_node(&run, rn_graph_get_node(data, order[i])) && (!only_selected || rn_view_is_node_selected(view, order[i])))
      {
         is_needed[i] = true;
         has_end      = true;
      }
   }
   rn_run_mark_sources(&run, order, is_needed, count);

   if (!has_end)
   {
      is_ok = rn_run_set_error(&run, "There is no node that can be run");
   }

   for (int i = 0; (i < count) && is_ok; i++)
   {
      if (is_needed[i])
      {
         is_ok = rn_run_call_action(&run, order[i]);
      }
   }

   rn_run_free(&run);
   free(order);
   free(is_needed);

   if (!is_ok)
   {
      rn_graph_cancel_run(data); // nothing was started yet
      return false;
   }

   rn_graph_update_run(data);
   return data->error_text[0] == 0;
} // >>>

void rn_graph_update_previews(RN_GraphData *data, RN_Pool *pool) // <<<
{
   if (!pool || (data->preview_change_count == data->change_count))
   {
      return;
   }
   data->preview_change_count = data->change_count;

   RN_Run run;
   rn_run_init(&run, data, pool);
   run.is_preview = true;

   // all with the same index, an error is passed on to the nodes that depend on the one that failed
   RN_Id  *order                        = calloc(data->node_count + 1, sizeof(RN_Id));
   bool   *is_needed                    = calloc(data->node_count + 1, sizeof(bool));
   RN_Id  *error_node_ids               = calloc(data->node_count + 1, sizeof(RN_Id));
   char  (*error_texts)[RN_ERROR_MAX]   = calloc(data->node_count + 1, RN_ERROR_MAX);
   int     count                        = rn_graph_get_run_order(data, order);

   for (int i = 0; i < count; i++)
   {
      RN_NodeType *type = rn_pool_get_type(pool, rn_pool_get_type_id(pool, rn_graph_get_node(data, order[i])->type));
      is_needed[i]      = type && type->preview;
   }
   rn_run_mark_sources(&run, order, is_needed, count);

   for (int i = 0; i < count; i++)
   {
      if (!is_needed[i]) continue;

      RN_Node *n = rn_graph_get_node(data, order[i]);

      for (int j = 0; (j < data->link_count) && (error_texts[i][0] == 0); j++)
      {
         if (rn_pin_get_node_id(data, data->links[j].to_pin) != n->id) continue;

         RN_Id source_id = rn_pin_get_node_id(data, data->links[j].from_pin);
         for (int k = 0; k < i; k++)
         {
            if ((order[k] == source_id) && (error_texts[k][0] != 0))
            {
               error_node_ids[i] = error_node_ids[k];
               strcpy(error_texts[i], error_texts[k]);
            }
         }
      }

      run.node_id       = n->id;
      run.type          = rn_pool_get_type(pool, rn_pool_get_type_id(pool, n->type));
      run.error_text[0] = 0;

      // actions of end nodes are never called here, they do the real work
      bool is_ok = (error_texts[i][0] == 0);
      if (is_ok && (n->pin_out_count > 0))
      {
         is_ok = rn_run_call_action(&run, n->id);
      }

      RN_Param *param = (run.type && run.type->preview) ? rn_graph_get_param(data, rn_node_get_param_id(data, n->id, run.type->preview_name)) : NULL;
      if (param)
      {
         rn_param_clear_display(param);
         if (is_ok && !run.type->preview(&run))
         {
            rn_run_set_error(&run, "The preview failed"); // only used if the preview didn't set an error
         }
      }

      if (run.error_text[0] != 0)
      {
         error_node_ids[i] = n->id;
         strcpy(error_texts[i], run.error_text);
      }

      if (param && (error_texts[i][0] != 0))
      {
         // name the node if it is another one
         RN_Node *error_node    = rn_graph_get_node(data, error_node_ids[i]);
         bool     show_label    = (error_node != n) && error_node->label;
         rn_param_clear_display(param);
         param->display_message = rn_text_copy(TextFormat("%s%s%s", show_label ? error_node->label : "", show_label ? ": " : "", error_texts[i]));
      }
   }

   rn_run_free(&run);
   free(order);
   free(is_needed);
   free(error_node_ids);
   free(error_texts);
} // >>>

bool rn_graph_is_running(RN_GraphData *data) // <<<
{
   return data->job_count > 0;
} // >>>

void rn_graph_cancel_run(RN_GraphData *data) // <<<
{
   while (data->job_count > 0)
   {
      rn_graph_cancel_job(data, data->job_count - 1);
   }
} // >>>

void rn_graph_update_run(RN_GraphData *data) // <<<
{
   // one command after the other
   while (data->job_count > 0)
   {
      RN_Job           *job    = &data->jobs[0];
      RN_CommandResult  result = {0};

      if (!job->is_started)
      {
         if (rn_job_start(job))
         {
            return;
         }
         result.error = TextFormat("Can't start \"%s\", is it installed?", job->args[0]);
      }
      else if (!rn_job_is_finished(job, &result.is_ok))
      {
         return;
      }

      // TextFormat uses a few buffers again and again, so make a copy
      char error[RN_ERROR_MAX];
      if (result.error)
      {
         snprintf(error, sizeof(error), "%s", result.error);
         result.error = error;
      }

      if (!rn_graph_finish_job(data, 0, result))
      {
         rn_graph_cancel_run(data);
      }
   }
} // >>>

bool rn_run_start_command(RN_Run *run, const char **args, int arg_count, RN_CommandDone done, void *userdata) // <<<
{
   RN_GraphData *data = run->data;
   RN_Node      *n    = rn_graph_get_node(data, run->node_id);

   // run->outputs is only there while the actions are called
   if (!run->outputs || run->is_preview || !n || (n->pin_out_count > 0) || !args || (arg_count <= 0))
   {
      // set the error first, done could set another one
      rn_run_set_error(run, run->is_preview ? "A preview can't start a command" : "Only actions of nodes without outputs can start a command");
      if (done)
      {
         (void)done(run, &(RN_CommandResult){ .is_cancelled = true, .output = (const unsigned char *)"", .error = "" }, userdata);
      }
      return false;
   }

   data->jobs = realloc(data->jobs, sizeof(RN_Job) * (data->job_count + 1));

   RN_Job *job = &data->jobs[data->job_count++];
   memset(job, 0, sizeof(*job));
   job->node_id  = run->node_id;
   job->pool     = run->pool;
   job->done     = done;
   job->userdata = userdata;
   job->args     = calloc(arg_count + 1, sizeof(char *));
   for (int i = 0; i < arg_count; i++)
   {
      job->args[i] = rn_text_copy(args[i]);
   }
   return true;
} // >>>

const char * rn_graph_get_error(RN_GraphData *data, RN_Id *node_id) // <<<
{
   if (node_id)
   {
      *node_id = data->error_node_id;
   }
   return data->error_text;
} // >>>

void * rn_run_get_input(RN_Run *run, const char *name) // <<<
{
   if (!run->outputs)
   {
      rn_run_set_error(run, "Inputs are not available after a command");
      return NULL;
   }

   RN_Id pin_id = rn_node_get_pin_id(run->data, run->node_id, name, RN_PIN_DIR_INPUT);
   if (pin_id == RN_NO_ID)
   {
      rn_run_set_error(run, TextFormat("The action uses an input \"%s\" that doesn't exist", name ? name : ""));
      return NULL;
   }

   RN_Pin *source = rn_graph_get_pin(run->data, rn_pin_get_source_id(run->data, pin_id));
   return source ? run->outputs[source - run->data->pins] : NULL;
} // >>>

bool rn_run_set_output(RN_Run *run, const char *name, void *value) // <<<
{
   RN_Pin *p = rn_graph_get_pin(run->data, rn_node_get_pin_id(run->data, run->node_id, name, RN_PIN_DIR_OUTPUT));
   if (!p)
   {
      // only a pin knows how to free the value, so use another output if all of them agree
      RN_FreeValue free_value = NULL;
      bool         is_unique  = true;
      for (int i = 0; i < run->data->pin_count; i++)
      {
         RN_Pin *other = &run->data->pins[i];
         if ((other->node_id != run->node_id) || (other->direction != RN_PIN_DIR_OUTPUT)) continue;

         RN_FreeValue other_free_value = rn_pool_get_free_value(run->pool, other->type);
         if (free_value && (other_free_value != free_value)) is_unique = false;
         free_value = other_free_value;
      }

      // it can also be a value that is already known, e.g. an input
      for (int i = 0; i < run->value_count; i++)
      {
         if (run->values[i].value == value) is_unique = false;
      }
      if (value && free_value && is_unique) free_value(value);

      return rn_run_set_error(run, TextFormat("The action uses an output \"%s\" that doesn't exist", name ? name : ""));
   }

   RN_FreeValue free_value = rn_pool_get_free_value(run->pool, p->type);
   if (!run->outputs)
   {
      if (value && free_value) free_value(value);
      return rn_run_set_error(run, "Outputs can't be set after a command");
   }

   bool is_known = (value == NULL);
   for (int i = 0; i < run->value_count; i++)
   {
      if (run->values[i].value == value) is_known = true;
   }
   if (!is_known)
   {
      run->values = realloc(run->values, sizeof(RN_RunValue) * (run->value_count + 1));
      run->values[run->value_count++] = (RN_RunValue){ value, free_value };
   }

   int pin_idx = p - run->data->pins;
   run->outputs[pin_idx]    = value;
   run->has_output[pin_idx] = true;
   return true;
} // >>>

bool rn_run_get_bool(RN_Run *run, const char *name) // <<<
{
   return rn_param_get_bool(run->data, rn_run_get_param_id(run, name, RN_PARAM_BOOL));
} // >>>

float rn_run_get_number(RN_Run *run, const char *name) // <<<
{
   return rn_param_get_number(run->data, rn_run_get_param_id(run, name, RN_PARAM_NUMBER));
} // >>>

int rn_run_get_select(RN_Run *run, const char *name) // <<<
{
   int value = rn_param_get_select(run->data, rn_run_get_param_id(run, name, RN_PARAM_SELECT));
   return (value < 0) ? 0 : value; // always a valid index, the run fails anyway
} // >>>

const char * rn_run_get_text(RN_Run *run, const char *name) // <<<
{
   const char *text = rn_param_get_text(run->data, rn_run_get_param_id(run, name, RN_PARAM_TEXT));
   return text ? text : "";
} // >>>

bool rn_run_set_image(RN_Run *run, const char *name, Image image) // <<<
{
   RN_Id param_id = rn_run_get_param_id(run, name, RN_PARAM_DISPLAY_IMAGE);
   rn_param_set_image(run->data, param_id, image); // also frees the image if there is no such param
   return param_id != RN_NO_ID;
} // >>>

bool rn_run_set_text(RN_Run *run, const char *name, const char *text) // <<<
{
   RN_Id param_id = rn_run_get_param_id(run, name, RN_PARAM_DISPLAY_TEXT);
   rn_param_set_text(run->data, param_id, text);
   return param_id != RN_NO_ID;
} // >>>

void * rn_run_get_userdata(RN_Run *run) // <<<
{
   return run->type->userdata;
} // >>>

RN_Id rn_run_get_node_id(RN_Run *run) // <<<
{
   return run->node_id;
} // >>>

bool rn_run_set_error(RN_Run *run, const char *text) // <<<
{
   RN_GraphData *data = run->data;

   if (run->is_preview)
   {
      if (run->error_text[0] == 0)
      {
         snprintf(run->error_text, RN_ERROR_MAX, "%s", text ? text : "Unknown error");
      }
      return false;
   }

   // keep the first error, it is the reason for the others
   if (data->error_text[0] == 0)
   {
      RN_Node *n = rn_graph_get_node(data, run->node_id);
      data->error_node_id = run->node_id;
      snprintf(data->error_text, RN_ERROR_MAX, "%s%s%s", (n && n->label) ? n->label : "", (n && n->label) ? ": " : "", text ? text : "Unknown error");
   }
   return false;
} // >>>

RN_Id rn_graph_add_node_from_type(RN_GraphData *data, RN_Pool *pool, RN_Id type_id) // <<<
{
   RN_NodeType *type = rn_pool_get_type(pool, type_id);
   if (!type)
   {
      return RN_NO_ID;
   }

   RN_Id node_id = rn_graph_add_node(data, type->name, type->label);

   for (int i = 0; i < type->item_count; i++)
   {
      RN_TypeItem *item  = &type->items[i];
      RN_Param    *param = &item->param;

      if (!item->is_param)
      {
         (void)rn_node_add_pin(data, node_id, item->pin.name, item->pin.direction, item->pin.type);
         continue;
      }

      switch (param->type)
      {
         case RN_PARAM_BOOL:   (void)rn_node_add_param_bool  (data, node_id, param->name, param->value_bool); break;
         case RN_PARAM_NUMBER: (void)rn_node_add_param_number(data, node_id, param->name, param->value_number, param->min, param->max, param->step); break;
         case RN_PARAM_SELECT: (void)rn_node_add_param_select(data, node_id, param->name, param->items, param->item_count, param->value_select); break;
         case RN_PARAM_TEXT:   (void)rn_node_add_param_text  (data, node_id, param->name, param->value_text); break;
         case RN_PARAM_DISPLAY_IMAGE: (void)rn_node_add_display_image(data, node_id, param->name, param->display_width, param->display_rows); break;
         case RN_PARAM_DISPLAY_TEXT:  (void)rn_node_add_display_text (data, node_id, param->name, param->display_width, param->display_rows); break;
      }
   }

   return node_id;
} // >>>

RN_GraphData * rn_graph_new(void) // <<<
{
   RN_GraphData *data = malloc(sizeof *data);
   if (!data)
   {
      return NULL;
   }
   memset(data, 0, sizeof *data);
   data->next_id = 1;
   return data;
} // >>>

void rn_graph_free(RN_GraphData *data) // <<<
{
   rn_graph_cancel_run(data);
   free(data->jobs);
   free(data->nodes);
   free(data->pins);
   for (int i = 0; i < data->param_count; i++)
   {
      rn_param_free(&data->params[i]);
   }
   free(data->params);
   free(data->links);
   free(data);
} // >>>

bool rn_graph_save(RN_GraphData *data, RN_GraphView *view, const char *file) // <<<
{
   if (!file || (file[0] == 0))
   {
      return false;
   }

   // the file gets its real name when it is complete, so the old one is not lost if something goes wrong
   size_t  size = strlen(file) + sizeof(".part");
   char   *part = malloc(size);
   if (!part)
   {
      return false;
   }
   snprintf(part, size, "%s.part", file);

   FILE *out = fopen(part, "wb");
   if (!out)
   {
      free(part);
      return false;
   }

   fprintf(out, "raynode %d\n", RN_FILE_VERSION);
   if (view)
   {
      fputs("view ", out);
      rn_file_write_number(out, view->pan.x);
      fputc(' ', out);
      rn_file_write_number(out, view->pan.y);
      fputc(' ', out);
      rn_file_write_number(out, view->zoom);
      fputc('\n', out);
   }

   // nodes are numbered in drawing order
   for (int i = 0; i < data->node_count; i++)
   {
      RN_Node *n = &data->nodes[i];

      fprintf(out, "\nnode %d ", i + 1);
      rn_file_write_text(out, n->type);
      fputc(' ', out);
      rn_file_write_number(out, n->x);
      fputc(' ', out);
      rn_file_write_number(out, n->y);
      fputs(n->is_closed ? " closed\n" : "\n", out);

      for (int j = 0; j < data->param_count; j++)
      {
         RN_Param *param = &data->params[j];
         if ((param->node_id != n->id) || rn_param_is_display(param)) continue;

         fputs("   param ", out);
         rn_file_write_text(out, param->name);
         fputc(' ', out);
         switch (param->type)
         {
            case RN_PARAM_BOOL:   fputs(param->value_bool ? "on" : "off", out); break;
            case RN_PARAM_NUMBER: rn_file_write_number(out, param->value_number); break;
            case RN_PARAM_SELECT: rn_file_write_text(out, (param->item_count > 0) ? param->items[param->value_select] : ""); break;
            default:              rn_file_write_text(out, param->value_text); break;
         }
         fputc('\n', out);
      }
   }

   if (data->link_count > 0) fputc('\n', out);
   for (int i = 0; i < data->link_count; i++)
   {
      RN_Pin *from = rn_graph_get_pin(data, data->links[i].from_pin);
      RN_Pin *to   = rn_graph_get_pin(data, data->links[i].to_pin);
      if (!from || !to) continue;

      fprintf(out, "link %d ", rn_graph_get_node_index(data, from->node_id) + 1);
      rn_file_write_text(out, from->name);
      fprintf(out, " %d ", rn_graph_get_node_index(data, to->node_id) + 1);
      rn_file_write_text(out, to->name);
      fputc('\n', out);
   }

   bool is_ok = !ferror(out);
   is_ok      = (fclose(out) == 0) && is_ok;
#if defined(_WIN32)
   if (is_ok) remove(file); // rename doesn't replace files there
#endif
   is_ok      = is_ok && (rename(part, file) == 0);
   if (!is_ok) remove(part);
   free(part);
   return is_ok;
} // >>>

RN_GraphData * rn_graph_load(RN_Pool *pool, RN_GraphView *view, const char *file, char *message) // <<<
{
   if (message) message[0] = 0;

   FILE *in   = (pool && file && !DirectoryExists(file)) ? fopen(file, "rb") : NULL;
   int   size = 0;
   char *text = (char *)rn_file_read(in, &size);
   if (in) fclose(in);
   if (!text)
   {
      if (message) snprintf(message, RN_ERROR_MAX, "Can't open the file");
      return NULL;
   }

   RN_FileLine  line  = { .pos = text };
   RN_FileGraph graph = { .data = rn_graph_new(), .pool = pool, .zoom = 1.0f };
   bool         is_ok = (graph.data != NULL);

   // the first line tells what it is
   if (is_ok && ((strlen(text) != (size_t)size) || !rn_file_get_next_line(&line) || !line.is_valid || (line.word_count != 2) || (strcmp(line.words[0], "raynode") != 0) || (atoi(line.words[1]) <= 0)))
   {
      if (message) snprintf(message, RN_ERROR_MAX, "This is not a raynode file");
      is_ok = false;
   }
   else if (is_ok && (atoi(line.words[1]) > RN_FILE_VERSION))
   {
      if (message) snprintf(message, RN_ERROR_MAX, "The file was made by a newer version of raynode");
      is_ok = false;
   }

   while (is_ok && rn_file_get_next_line(&line))
   {
      is_ok = rn_file_load_line(&line, &graph, message);
   }

   free(graph.node_numbers);
   free(text);

   if (!is_ok)
   {
      if (graph.data) rn_graph_free(graph.data);
      return NULL;
   }

   if (view)
   {
      view->pan  = graph.pan;
      view->zoom = graph.zoom;
      rn_view_clear_selection(view);
   }
   return graph.data;
} // >>>

RN_UIContext * rn_ui_new(void) // <<<
{
   RN_UIContext *ui = malloc(sizeof *ui);
   if (!ui)
   {
      return NULL;
   }
   memset(ui, 0, sizeof *ui);
   return ui;
} // >>>

void rn_ui_free(RN_UIContext *ui) // <<<
{
   if (!ui)
   {
      return;
   }
   free(ui->menu_rows);
   free(ui);
} // >>>

void rn_ui_confirm_edit(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   if (draw->ui->state == RN_UI_EDIT)
   {
      rn_ui_close_edit(draw, data, true);
   }
} // >>>

bool rn_ui_is_modifier_down(int key) // <<<
{
   // raylib misses the release of a key if the system takes over the keyboard, for example with Cmd+Shift+5 on macOS,
   // then the key seems to be held until it is pressed again, so macOS is asked directly
   // in the tests IsKeyDown is a macro, they don't ask the system
#if defined(__APPLE__) && !defined(IsKeyDown)
   if (!IsWindowFocused()) return false;

   CGEventFlags flags = CGEventSourceFlagsState(kCGEventSourceStateCombinedSessionState);
   switch (key)
   {
      case KEY_LEFT_SHIFT:   return (flags & kCGEventFlagMaskShift)     != 0;
      case KEY_LEFT_CONTROL: return (flags & kCGEventFlagMaskControl)   != 0;
      case KEY_LEFT_ALT:     return (flags & kCGEventFlagMaskAlternate) != 0;
      case KEY_LEFT_SUPER:   return (flags & kCGEventFlagMaskCommand)   != 0;
      default:               return false;
   }
#else
   switch (key)
   {
      case KEY_LEFT_SHIFT:   return IsKeyDown(KEY_LEFT_SHIFT)   || IsKeyDown(KEY_RIGHT_SHIFT);
      case KEY_LEFT_CONTROL: return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
      case KEY_LEFT_ALT:     return IsKeyDown(KEY_LEFT_ALT)     || IsKeyDown(KEY_RIGHT_ALT);
      case KEY_LEFT_SUPER:   return IsKeyDown(KEY_LEFT_SUPER)   || IsKeyDown(KEY_RIGHT_SUPER);
      default:               return false;
   }
#endif
} // >>>

void rn_ui_reset(RN_UIContext *ui) // <<<
{
   // only the memory for the menu is kept
   RN_MenuRow *menu_rows         = ui->menu_rows;
   int         menu_row_capacity = ui->menu_row_capacity;

   memset(ui, 0, sizeof *ui);
   ui->menu_rows         = menu_rows;
   ui->menu_row_capacity = menu_row_capacity;
} // >>>

RN_GraphView * rn_view_new(void) // <<<
{
   RN_GraphView *gv = malloc(sizeof *gv);
   if (!gv)
   {
      return NULL;
   }
   memset(gv, 0, sizeof *gv);
   gv->zoom = 1.0f;
   return gv;
} // >>>

void rn_view_free(RN_GraphView *view) // <<<
{
   if (!view) return;
   
   if (view->selection)    free(view->selection);
   if (view->node_layouts) free(view->node_layouts);
   if (view->pin_layouts)  free(view->pin_layouts);
   if (view->param_layouts) free(view->param_layouts);
   
   free(view);
} // >>>

RN_Style * rn_style_new(RN_Theme theme) // <<<
{
   RN_Style *st = malloc(sizeof *st);
   if (!st)
   {
      return NULL;
   }

   memset(st, 0, sizeof *st);

   switch(theme)
   {
      case RN_THEME_DARK_DARK:
         {
            // geometry
            st->node_min_width           = 140.0f;
            st->node_radius              = 10.0f;
            st->node_border_thickness    = 1.5f;
            st->node_highlight_thickness = 2.0f;
            st->pin_radius               = 5.0f;
            st->pin_spacing_open         = 10.0f;
            st->pin_spacing_closed       = 4.0f;
            st->pin_label_spacing        = 20.0f;
            st->param_value_width        = 60.0f;
            st->link_thickness           = 2.0f;

            // colors
            st->world_bg                 = RN_GRAY1;
            st->node_bg                  = RN_GRAY2;
            st->node_border              = RN_GRAY4;
            st->node_highlight           = RN_HONEY;
            st->node_error               = RN_CHERRY;
            st->node_running             = RN_AZURE;
            st->node_title_bg            = RN_ROYAL;
            st->node_title_fg_light      = RN_GRAY8;
            st->node_title_fg_dark       = RN_GRAY1;
            st->pin_label                = RN_GRAY8;
            st->pin_any                  = RN_GRAY7;
            st->pin_image                = RN_HONEY;
            st->pin_audio                = RN_EMERALD;
            st->pin_video                = RN_VIOLET;
            st->pin_text                 = RN_AZURE;
            st->pin_number               = RN_PUMPKIN;
            st->param_value_bg           = RN_GRAY4;
            st->param_value_fg           = RN_GRAY9;
            st->param_value_on           = RN_PETROL;
            st->link_connected           = RN_GRAY8;
            st->link_connecting          = RN_HONEY;

            // colors with a name
            st->node_title_colors[RN_COLOR_GRAY]     = RN_GRAY4;
            st->node_title_colors[RN_COLOR_RED]      = RN_ROYAL;
            st->node_title_colors[RN_COLOR_ORANGE]   = RN_RUST;
            st->node_title_colors[RN_COLOR_YELLOW]   = RN_MUSTARD;
            st->node_title_colors[RN_COLOR_GREEN]    = RN_MOSS;
            st->node_title_colors[RN_COLOR_TEAL]     = RN_LAKE;
            st->node_title_colors[RN_COLOR_BLUE]     = RN_DENIM;
            st->node_title_colors[RN_COLOR_PURPLE]   = RN_OBSIDIAN;
            st->node_title_colors[RN_COLOR_PINK]     = RN_BORDEAUX;

            st->pin_colors[RN_COLOR_GRAY]            = RN_GRAY6;
            st->pin_colors[RN_COLOR_RED]             = RN_CHERRY;
            st->pin_colors[RN_COLOR_ORANGE]          = RN_PUMPKIN;
            st->pin_colors[RN_COLOR_YELLOW]          = RN_HONEY;
            st->pin_colors[RN_COLOR_GREEN]           = RN_GRASS;
            st->pin_colors[RN_COLOR_TEAL]            = RN_SEA;
            st->pin_colors[RN_COLOR_BLUE]            = RN_AZURE;
            st->pin_colors[RN_COLOR_PURPLE]          = RN_VIOLET;
            st->pin_colors[RN_COLOR_PINK]            = RN_PINK;

            // typography
            st->font_size                = 14;
            st->font_spacing             = 1;

            break;
         }

      case RN_THEME_LIGHT_DARK:
         {
            // geometry
            st->node_min_width           = 140.0f;
            st->node_radius              = 10.0f;
            st->node_border_thickness    = 1.5f;
            st->node_highlight_thickness = 2.0f;
            st->pin_radius               = 5.0f;
            st->pin_spacing_open         = 10.0f;
            st->pin_spacing_closed       = 4.0f;
            st->pin_label_spacing        = 20.0f;
            st->param_value_width        = 60.0f;
            st->link_thickness           = 2.0f;

            // colors
            st->world_bg                 = RN_GRAY9;
            st->node_bg                  = RN_GRAY3;
            st->node_border              = RN_BLACK;
            st->node_highlight           = RN_HONEY;
            st->node_error               = RN_CHERRY;
            st->node_running             = RN_AZURE;
            st->node_title_bg            = MAROON;
            st->node_title_fg_light      = RN_GRAY8;
            st->node_title_fg_dark       = RN_GRAY1;
            st->pin_label                = RN_GRAY8;
            st->pin_any                  = RN_GRAY7;
            st->pin_image                = RN_HONEY;
            st->pin_audio                = RN_EMERALD;
            st->pin_video                = RN_VIOLET;
            st->pin_text                 = RN_AZURE;
            st->pin_number               = RN_PUMPKIN;
            st->param_value_bg           = RN_GRAY4;
            st->param_value_fg           = RN_GRAY9;
            st->param_value_on           = RN_PETROL;
            st->link_connected           = RN_GRAY3;
            st->link_connecting          = RN_HONEY;

            // colors with a name
            st->node_title_colors[RN_COLOR_GRAY]     = RN_GRAY4;
            st->node_title_colors[RN_COLOR_RED]      = RN_ROYAL;
            st->node_title_colors[RN_COLOR_ORANGE]   = RN_RUST;
            st->node_title_colors[RN_COLOR_YELLOW]   = RN_MUSTARD;
            st->node_title_colors[RN_COLOR_GREEN]    = RN_MOSS;
            st->node_title_colors[RN_COLOR_TEAL]     = RN_LAKE;
            st->node_title_colors[RN_COLOR_BLUE]     = RN_DENIM;
            st->node_title_colors[RN_COLOR_PURPLE]   = RN_OBSIDIAN;
            st->node_title_colors[RN_COLOR_PINK]     = RN_BORDEAUX;

            st->pin_colors[RN_COLOR_GRAY]            = RN_GRAY6;
            st->pin_colors[RN_COLOR_RED]             = RN_CHERRY;
            st->pin_colors[RN_COLOR_ORANGE]          = RN_PUMPKIN;
            st->pin_colors[RN_COLOR_YELLOW]          = RN_HONEY;
            st->pin_colors[RN_COLOR_GREEN]           = RN_GRASS;
            st->pin_colors[RN_COLOR_TEAL]            = RN_SEA;
            st->pin_colors[RN_COLOR_BLUE]            = RN_AZURE;
            st->pin_colors[RN_COLOR_PURPLE]          = RN_VIOLET;
            st->pin_colors[RN_COLOR_PINK]            = RN_PINK;

            // typography
            st->font_size                = 14;
            st->font_spacing             = 1;

            break;
         }

      case RN_THEME_DARK_LIGHT:
         {
            // geometry
            st->node_min_width           = 140.0f;
            st->node_radius              = 10.0f;
            st->node_border_thickness    = 1.5f;
            st->node_highlight_thickness = 2.0f;
            st->pin_radius               = 5.0f;
            st->pin_spacing_open         = 10.0f;
            st->pin_spacing_closed       = 4.0f;
            st->pin_label_spacing        = 20.0f;
            st->param_value_width        = 60.0f;
            st->link_thickness           = 2.0f;

            // colors
            st->world_bg                 = RN_GRAY2;
            st->node_bg                  = RN_GRAY8;
            st->node_border              = RN_BLACK;
            st->node_highlight           = RN_HONEY;
            st->node_error               = RN_CHERRY;
            st->node_running             = RN_AZURE;
            st->node_title_bg            = MAROON;
            st->node_title_fg_light      = RN_GRAY8;
            st->node_title_fg_dark       = RN_GRAY1;
            st->pin_label                = RN_GRAY2;
            st->pin_any                  = RN_GRAY7;
            st->pin_image                = RN_HONEY;
            st->pin_audio                = RN_EMERALD;
            st->pin_video                = RN_VIOLET;
            st->pin_text                 = RN_AZURE;
            st->pin_number               = RN_PUMPKIN;
            st->param_value_bg           = RN_GRAY9;
            st->param_value_fg           = RN_GRAY2;
            st->param_value_on           = RN_STEEL;
            st->link_connected           = RN_GRAY8;
            st->link_connecting          = RN_HONEY;

            // colors with a name
            st->node_title_colors[RN_COLOR_GRAY]     = RN_GRAY7;
            st->node_title_colors[RN_COLOR_RED]      = RN_ROSE;
            st->node_title_colors[RN_COLOR_ORANGE]   = RN_PEACH;
            st->node_title_colors[RN_COLOR_YELLOW]   = RN_BUTTER;
            st->node_title_colors[RN_COLOR_GREEN]    = RN_MINT;
            st->node_title_colors[RN_COLOR_TEAL]     = RN_TIFFANY;
            st->node_title_colors[RN_COLOR_BLUE]     = RN_SKY;
            st->node_title_colors[RN_COLOR_PURPLE]   = RN_LAVENDER;
            st->node_title_colors[RN_COLOR_PINK]     = RN_PETALS;

            st->pin_colors[RN_COLOR_GRAY]            = RN_GRAY5;
            st->pin_colors[RN_COLOR_RED]             = RN_ROYAL;
            st->pin_colors[RN_COLOR_ORANGE]          = RN_RUST;
            st->pin_colors[RN_COLOR_YELLOW]          = RN_MUSTARD;
            st->pin_colors[RN_COLOR_GREEN]           = RN_MOSS;
            st->pin_colors[RN_COLOR_TEAL]            = RN_LAKE;
            st->pin_colors[RN_COLOR_BLUE]            = RN_PETROL;
            st->pin_colors[RN_COLOR_PURPLE]          = RN_OBSIDIAN;
            st->pin_colors[RN_COLOR_PINK]            = RN_BORDEAUX;

            // typography
            st->font_size                = 14;
            st->font_spacing             = 1;

            break;
         }

      case RN_THEME_LIGHT_LIGHT:
         {
            // geometry
            st->node_min_width           = 140.0f;
            st->node_radius              = 10.0f;
            st->node_border_thickness    = 1.5f;
            st->node_highlight_thickness = 2.0f;
            st->pin_radius               = 5.0f;
            st->pin_spacing_open         = 10.0f;
            st->pin_spacing_closed       = 4.0f;
            st->pin_label_spacing        = 20.0f;
            st->param_value_width        = 60.0f;
            st->link_thickness           = 2.0f;

            // colors
            st->world_bg                 = RN_GRAY9;
            st->node_bg                  = RN_GRAY8;
            st->node_border              = RN_BLACK;
            st->node_highlight           = RN_HONEY;
            st->node_error               = RN_CHERRY;
            st->node_running             = RN_AZURE;
            st->node_title_bg            = MAROON;
            st->node_title_fg_light      = RN_GRAY8;
            st->node_title_fg_dark       = RN_GRAY1;
            st->pin_label                = RN_GRAY2;
            st->pin_any                  = RN_GRAY7;
            st->pin_image                = RN_HONEY;
            st->pin_audio                = RN_EMERALD;
            st->pin_video                = RN_VIOLET;
            st->pin_text                 = RN_AZURE;
            st->pin_number               = RN_PUMPKIN;
            st->param_value_bg           = RN_GRAY9;
            st->param_value_fg           = RN_GRAY2;
            st->param_value_on           = RN_STEEL;
            st->link_connected           = RN_GRAY7;
            st->link_connecting          = RN_HONEY;

            // colors with a name
            st->node_title_colors[RN_COLOR_GRAY]     = RN_GRAY7;
            st->node_title_colors[RN_COLOR_RED]      = RN_ROSE;
            st->node_title_colors[RN_COLOR_ORANGE]   = RN_PEACH;
            st->node_title_colors[RN_COLOR_YELLOW]   = RN_BUTTER;
            st->node_title_colors[RN_COLOR_GREEN]    = RN_MINT;
            st->node_title_colors[RN_COLOR_TEAL]     = RN_TIFFANY;
            st->node_title_colors[RN_COLOR_BLUE]     = RN_SKY;
            st->node_title_colors[RN_COLOR_PURPLE]   = RN_LAVENDER;
            st->node_title_colors[RN_COLOR_PINK]     = RN_PETALS;

            st->pin_colors[RN_COLOR_GRAY]            = RN_GRAY5;
            st->pin_colors[RN_COLOR_RED]             = RN_ROYAL;
            st->pin_colors[RN_COLOR_ORANGE]          = RN_RUST;
            st->pin_colors[RN_COLOR_YELLOW]          = RN_MUSTARD;
            st->pin_colors[RN_COLOR_GREEN]           = RN_MOSS;
            st->pin_colors[RN_COLOR_TEAL]            = RN_LAKE;
            st->pin_colors[RN_COLOR_BLUE]            = RN_PETROL;
            st->pin_colors[RN_COLOR_PURPLE]          = RN_OBSIDIAN;
            st->pin_colors[RN_COLOR_PINK]            = RN_BORDEAUX;

            // typography
            st->font_size                = 14;
            st->font_spacing             = 1;

            break;
         }
   }

   // ASCII and the european characters (Latin-1 and Latin Extended-A), the font data contains only these
   int codepoints[0x180 - 0x20];
   int codepoint_count = 0;
   for (int i = 0x20; i < 0x180; i++)
   {
      if ((i >= 0x7F) && (i < 0xA0)) continue; // control characters
      codepoints[codepoint_count++] = i;
   }

   st->font = LoadFontFromMemory(".ttf", rn_font_data, sizeof(rn_font_data), 32, codepoints, codepoint_count);
   if (st->font.texture.id == 0)
   {
      TraceLog(LOG_ERROR, "Failed to load font");
   }
   // the font is drawn smaller than it is loaded, without filtering strokes get lost
   SetTextureFilter(st->font.texture, TEXTURE_FILTER_BILINEAR);
   
   return st;
} // >>>

void rn_style_free(RN_Style *style) // <<<
{
   if (!style)
   {
      return;
   }
   UnloadFont(style->font);
   free(style);
} // >>>

RN_Id rn_graph_add_node(RN_GraphData *data, const char *type, const char *label) // <<<
{
   data->nodes = realloc(data->nodes, sizeof(RN_Node) * (data->node_count + 1));

   RN_Node *n = &data->nodes[data->node_count++];

   memset(n, 0, sizeof(*n));
   n->id     = rn_graph_get_new_id(data);
   data->change_count++;
   n->type   = type;
   n->label  = label;

   // sensible defaults
   n->x      = 100;
   n->y      = 100;
   n->width  = 160;
   n->height = 100;

   return n->id;
} // >>>

RN_Id rn_node_add_pin(RN_GraphData *data, RN_Id node_id, const char *name, RN_PinDirection dir, RN_PinType type) // <<<
{
   RN_Node *n = rn_graph_get_node(data, node_id);
   if (!n)
   {
      return RN_NO_ID;
   }

   data->pins = realloc(data->pins, sizeof(RN_Pin) * (data->pin_count + 1));

   RN_Pin *p  = &data->pins[data->pin_count++];

   memset(p, 0, sizeof(*p));
   p->id        = rn_graph_get_new_id(data);
   data->change_count++;
   p->name      = name;
   p->direction = dir;
   p->type      = type;
   p->node_id   = n->id;

   if (dir == RN_PIN_DIR_INPUT)
   {
      n->pin_in_count++;
   }
   else
   {
      n->pin_out_count++;
   }

   return p->id;
} // >>>

RN_Id rn_node_add_param_bool(RN_GraphData *data, RN_Id node_id, const char *name, bool value) // <<<
{
   RN_Param *param = rn_graph_new_param(data, node_id, name, RN_PARAM_BOOL);
   if (!param)
   {
      return RN_NO_ID;
   }

   param->value_bool   = value;
   param->default_bool = value;
   return param->id;
} // >>>

RN_Id rn_node_add_param_number(RN_GraphData *data, RN_Id node_id, const char *name, float value, float min, float max, float step) // <<<
{
   RN_Param *param = rn_graph_new_param(data, node_id, name, RN_PARAM_NUMBER);
   if (!param)
   {
      return RN_NO_ID;
   }

   param->min            = min;
   param->max            = max;
   param->step           = (step > 0.0f) ? step : 1.0f;
   param->value_number   = Clamp(value, min, max);
   param->default_number = param->value_number;
   return param->id;
} // >>>

RN_Id rn_node_add_param_select(RN_GraphData *data, RN_Id node_id, const char *name, const char **items, int item_count, int value) // <<<
{
   if (!items || (item_count <= 0))
   {
      return RN_NO_ID;
   }

   RN_Param *param = rn_graph_new_param(data, node_id, name, RN_PARAM_SELECT);
   if (!param)
   {
      return RN_NO_ID;
   }

   param->items          = items;
   param->item_count     = item_count;
   param->value_select   = ((value >= 0) && (value < item_count)) ? value : 0;
   param->default_select = param->value_select;
   return param->id;
} // >>>

RN_Id rn_node_add_param_text(RN_GraphData *data, RN_Id node_id, const char *name, const char *value) // <<<
{
   RN_Param *param = rn_graph_new_param(data, node_id, name, RN_PARAM_TEXT);
   if (!param)
   {
      return RN_NO_ID;
   }

   param->value_text   = rn_text_copy(value);
   param->default_text = rn_text_copy(value);
   return param->id;
} // >>>

RN_Id rn_node_add_display_image(RN_GraphData *data, RN_Id node_id, const char *name, float width, int row_count) // <<<
{
   RN_Param *param = rn_graph_new_param(data, node_id, name, RN_PARAM_DISPLAY_IMAGE);
   if (!param)
   {
      return RN_NO_ID;
   }

   param->display_width = width;
   param->display_rows  = (row_count > 0) ? row_count : 1;
   return param->id;
} // >>>

RN_Id rn_node_add_display_text(RN_GraphData *data, RN_Id node_id, const char *name, float width, int row_count) // <<<
{
   RN_Param *param = rn_graph_new_param(data, node_id, name, RN_PARAM_DISPLAY_TEXT);
   if (!param)
   {
      return RN_NO_ID;
   }

   param->value_text    = rn_text_copy("");
   param->default_text  = rn_text_copy("");
   param->display_width = width;
   param->display_rows  = (row_count > 0) ? row_count : 1;
   return param->id;
} // >>>

bool rn_param_get_bool(RN_GraphData *data, RN_Id param_id) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   return param && (param->type == RN_PARAM_BOOL) && param->value_bool;
} // >>>

void rn_param_set_bool(RN_GraphData *data, RN_Id param_id, bool value) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   if (param && (param->type == RN_PARAM_BOOL) && (param->value_bool != value))
   {
      param->value_bool = value;
      data->change_count++;
   }
} // >>>

float rn_param_get_number(RN_GraphData *data, RN_Id param_id) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   return (param && (param->type == RN_PARAM_NUMBER)) ? param->value_number : 0.0f;
} // >>>

void rn_param_set_number(RN_GraphData *data, RN_Id param_id, float value) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   if (param && (param->type == RN_PARAM_NUMBER) && (param->value_number != Clamp(value, param->min, param->max)))
   {
      param->value_number = Clamp(value, param->min, param->max);
      data->change_count++;
   }
} // >>>

int rn_param_get_select(RN_GraphData *data, RN_Id param_id) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   return (param && (param->type == RN_PARAM_SELECT)) ? param->value_select : -1;
} // >>>

void rn_param_set_select(RN_GraphData *data, RN_Id param_id, int value) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   if (param && (param->type == RN_PARAM_SELECT) && (value >= 0) && (value < param->item_count) && (param->value_select != value))
   {
      param->value_select = value;
      data->change_count++;
   }
} // >>>

const char * rn_param_get_text(RN_GraphData *data, RN_Id param_id) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   return (param && ((param->type == RN_PARAM_TEXT) || (param->type == RN_PARAM_DISPLAY_TEXT))) ? param->value_text : NULL;
} // >>>

void rn_param_set_text(RN_GraphData *data, RN_Id param_id, const char *value) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   if (!param || ((param->type != RN_PARAM_TEXT) && (param->type != RN_PARAM_DISPLAY_TEXT)))
   {
      return;
   }

   char *copy = rn_text_copy(value);
   if (copy)
   {
      // a display only shows a result, that is not a change
      if ((param->type == RN_PARAM_TEXT) && (strcmp(param->value_text, copy) != 0)) data->change_count++;

      free(param->value_text);
      param->value_text = copy;
   }
} // >>>

void rn_param_set_image(RN_GraphData *data, RN_Id param_id, Image image) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   if (!param || (param->type != RN_PARAM_DISPLAY_IMAGE))
   {
      UnloadImage(image);
      return;
   }

   // the texture is made when it is drawn
   if (param->image.data) UnloadImage(param->image);
   param->image = image;
} // >>>

void rn_param_reset(RN_GraphData *data, RN_Id param_id) // <<<
{
   RN_Param *param = rn_graph_get_param(data, param_id);
   if (!param)
   {
      return;
   }

   param->value_bool   = param->default_bool;
   param->value_number = param->default_number;
   param->value_select = param->default_select;
   data->change_count++;
   rn_param_set_text(data, param_id, param->default_text);
} // >>>

RN_Id rn_graph_add_link(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id) // <<<
{
   if (!rn_graph_can_link(data, from_pin_id, to_pin_id))
   {
      return RN_NO_ID;
   }

   return rn_graph_link_pins(data, from_pin_id, to_pin_id);
} // >>>

void rn_graph_remove_node(RN_GraphData *data, RN_Id node_id) // <<<
{
   int node_idx = rn_graph_get_node_index(data, node_id);
   if (node_idx < 0)
   {
      return;
   }

   // commands of this node, the others continue
   for (int i = data->job_count - 1; i >= 0; i--)
   {
      if (data->jobs[i].node_id == node_id) rn_graph_cancel_job(data, i);
   }

   // remove links first, we need the pins to find them
   for (int i = data->link_count - 1; i >= 0; i--)
   {
      RN_Pin *from = rn_graph_get_pin(data, data->links[i].from_pin);
      RN_Pin *to   = rn_graph_get_pin(data, data->links[i].to_pin);

      if ((from && from->node_id == node_id) || (to && to->node_id == node_id))
      {
         rn_graph_remove_link(data, data->links[i].id);
      }
   }

   // remove pins by moving the remaining ones to the front
   int pin_count = 0;
   for (int i = 0; i < data->pin_count; i++)
   {
      if (data->pins[i].node_id != node_id)
      {
         data->pins[pin_count++] = data->pins[i];
      }
   }
   data->pin_count = pin_count;

   // same for the params
   int param_count = 0;
   for (int i = 0; i < data->param_count; i++)
   {
      if (data->params[i].node_id != node_id)
      {
         data->params[param_count++] = data->params[i];
      }
      else
      {
         rn_param_free(&data->params[i]);
      }
   }
   data->param_count = param_count;

   // remove node by shifting array left, this keeps the drawing order
   for (int i = node_idx; i + 1 < data->node_count; i++)
   {
      data->nodes[i] = data->nodes[i + 1];
   }
   data->node_count--;
   data->change_count++;
} // >>>

void rn_graph_remove_link(RN_GraphData *data, RN_Id link_id) // <<<
{
   for (int i = 0; i < data->link_count; i++)
   {
      if (data->links[i].id == link_id)
      {
         // remove link by shifting array left
         for (int j = i; j + 1 < data->link_count; j++)
         {
            data->links[j] = data->links[j + 1];
         }
         data->link_count--;
         data->change_count++;
         return;
      }
   }
} // >>>

void rn_graph_draw(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   for (int i = 0; i < data->link_count; i++)
   {
      rn_link_draw(draw, data, &data->links[i]);
   }

   for (int i = 0; i < data->node_count; i++)
   {
      RN_Node *n = &data->nodes[i];
      rn_node_draw(draw, data, n);

      // draw pins together with their node, otherwise they shine through nodes on top
      for (int j = 0; j < data->pin_count; j++)
      {
         if (data->pins[j].node_id == n->id)
         {
            rn_pin_draw(draw, n, &data->pins[j]);
         }
      }

      for (int j = 0; (j < data->param_count) && !n->is_closed; j++)
      {
         if (data->params[j].node_id == n->id)
         {
            rn_param_draw(draw, &data->params[j]);
         }
      }
   }

   rn_node_draw_messages(draw, data);
} // >>>

void rn_view_draw(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   // TODO: do I still need it?
} // >>>

void rn_ui_draw(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   if (draw->ui->state == RN_UI_MENU)
   {
      rn_ui_draw_menu(draw);
   }
   else if (draw->ui->state == RN_UI_DROPDOWN)
   {
      rn_ui_draw_dropdown(draw, data);
   }

   // Draw the selection box
   if (draw->ui->state == RN_UI_SELECT && draw->ui->is_mouse_dragged)
   {
      Rectangle select_rec = rn_ui_get_select_rec(draw);
      DrawRectangleRec(select_rec, Fade(draw->style->node_highlight, 0.1f));
      DrawRectangleLinesEx(select_rec, 1.0f / draw->view->zoom, draw->style->node_highlight); // always 1 pixel
   }

   // Draw the connection line while dragging
   if (draw->ui->state == RN_UI_LINK && draw->ui->pin_clicked != RN_NO_ID)
   {
      Vector2 start = rn_view_get_pin_pos(draw->view, draw->ui->pin_clicked);
      Vector2 end   = rn_view_get_world_pos(draw->view, GetMousePosition());

      if(draw->ui->pin_hovered != RN_NO_ID)
      {
         end = rn_view_get_pin_pos(draw->view, draw->ui->pin_hovered);
      }

      DrawLineBezier(start, end, draw->style->link_thickness, draw->style->link_connecting);
   }
   else if (draw->ui->state == RN_UI_UNLINK && draw->ui->pin_fixed != RN_NO_ID)
   {
      Vector2 start = rn_view_get_pin_pos(draw->view, draw->ui->pin_fixed);
      Vector2 end   = rn_view_get_world_pos(draw->view, GetMousePosition());

      if(draw->ui->pin_hovered != RN_NO_ID)
      {
         end = rn_view_get_pin_pos(draw->view, draw->ui->pin_hovered);
      }

      DrawLineBezier(start, end, draw->style->link_thickness, draw->style->link_connecting);
   }
} // >>>

RN_Id rn_node_get_pin_id(RN_GraphData *data, RN_Id node_id, const char *name, RN_PinDirection dir) // <<<
{
   for (int i = 0; i < data->pin_count; i++)
   {
      RN_Pin *p = &data->pins[i];
      if ((p->node_id == node_id) && (p->direction == dir) && p->name && name && (strcmp(p->name, name) == 0))
      {
         return p->id;
      }
   }
   return RN_NO_ID;
} // >>>

RN_Id rn_node_get_param_id(RN_GraphData *data, RN_Id node_id, const char *name) // <<<
{
   for (int i = 0; i < data->param_count; i++)
   {
      RN_Param *param = &data->params[i];
      if ((param->node_id == node_id) && param->name && name && (strcmp(param->name, name) == 0))
      {
         return param->id;
      }
   }
   return RN_NO_ID;
} // >>>

RN_Id rn_pin_get_node_id(RN_GraphData *data, RN_Id pin_id) // <<<
{
   RN_Pin *p = rn_graph_get_pin(data, pin_id);
   return p ? p->node_id : RN_NO_ID;
} // >>>

RN_Id rn_pin_get_source_id(RN_GraphData *data, RN_Id pin_id) // <<<
{
   for (int i = 0; i < data->link_count; i++)
   {
      if (data->links[i].to_pin == pin_id)
      {
         return data->links[i].from_pin;
      }
   }
   return RN_NO_ID;
} // >>>

int rn_graph_get_run_order(RN_GraphData *data, RN_Id *node_ids) // <<<
{
   int *sources       = calloc(data->link_count + 1, sizeof(int)); // node index for each link
   int *targets       = calloc(data->link_count + 1, sizeof(int));
   int *missing_count = calloc(data->node_count + 1, sizeof(int)); // links from nodes that are not in the list yet, -1 if the node is done
   int  count         = 0;

   for (int i = 0; i < data->link_count; i++)
   {
      sources[i] = rn_graph_get_node_index(data, rn_pin_get_node_id(data, data->links[i].from_pin));
      targets[i] = rn_graph_get_node_index(data, rn_pin_get_node_id(data, data->links[i].to_pin));
      missing_count[targets[i]]++;
   }

   while (count < data->node_count)
   {
      // take the oldest node that is ready, the array order changes when nodes are clicked
      int next = -1;
      for (int i = 0; i < data->node_count; i++)
      {
         if ((missing_count[i] == 0) && ((next < 0) || (data->nodes[i].id < data->nodes[next].id)))
         {
            next = i;
         }
      }
      if (next < 0) break; // only possible with a loop

      node_ids[count++]   = data->nodes[next].id;
      missing_count[next] = -1;
      for (int i = 0; i < data->link_count; i++)
      {
         if (sources[i] == next) missing_count[targets[i]]--;
      }
   }

   free(sources);
   free(targets);
   free(missing_count);
   return count;
} // >>>

void rn_node_set_pos(RN_GraphData *data, RN_Id node_id, Vector2 pos) // <<<
{
   RN_Node *n = rn_graph_get_node(data, node_id);

   if (!n)
   {
      return;
   }

   n->x = pos.x;
   n->y = pos.y;
} // >>>

void rn_node_get_pos(RN_GraphData *data, RN_Id node_id, Vector2 *pos) // <<<
{
   RN_Node *n = rn_graph_get_node(data, node_id);

   if (!n)
   {
      return;
   }

   if (pos)
   {
      pos->x = n->x;
      pos->y = n->y;
   }
} // >>>

void rn_view_update(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   // nodes <<<
   draw->view->node_layout_count = data->node_count;
   if (draw->view->node_layout_capacity < data->node_count)
   {
      draw->view->node_layouts = realloc( draw->view->node_layouts, sizeof(RN_NodeLayout) * data->node_count);
      draw->view->node_layout_capacity = data->node_count;
   }

   for (int i = 0; i < data->node_count; i++)
   {
      rn_node_calc_layout(draw, data, &(data->nodes[i]), &(draw->view->node_layouts[i]));
   }
   // >>>

   // pins <<<
   draw->view->pin_layout_count = data->pin_count;
   if (draw->view->pin_layout_capacity < data->pin_count)
   {
      draw->view->pin_layouts = realloc(draw->view->pin_layouts, sizeof(RN_PinLayout) * data->pin_count);
      draw->view->pin_layout_capacity = data->pin_count;
   }
   // >>>

   // params <<<
   draw->view->param_layout_count = data->param_count;
   if (draw->view->param_layout_capacity < data->param_count)
   {
      draw->view->param_layouts = realloc(draw->view->param_layouts, sizeof(RN_ParamLayout) * data->param_count);
      draw->view->param_layout_capacity = data->param_count;
   }
   // >>>

   // pin and param positions <<<
   for (int i = 0; i < data->node_count; i++)
   {
      RN_Node         *n  = &data->nodes[i];
      RN_ItemIterator  it = {0};

      while (rn_node_get_next_item(data, n, &it))
      {
         if (it.pin)
         {
            rn_pin_calc_layout(draw, data, it.pin, &draw->view->pin_layouts[it.pin - data->pins], n->is_closed ? it.pin_order : it.row);
         }
         else
         {
            rn_param_calc_layout(draw, it.param, &draw->view->node_layouts[i], &draw->view->param_layouts[it.param - data->params], it.row);
         }
      }
   }
   // >>>

} // >>>

void rn_ui_update(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
    // in the other states Escape closes something
    if ((draw->ui->state == RN_UI_IDLE) && IsKeyPressed(KEY_ESCAPE))
    {
       rn_graph_cancel_run(data);
    }
    rn_graph_update_run(data);

    switch (draw->ui->state)
    {
       case RN_UI_IDLE:    rn_ui_update_idle  (draw, data); break;
       case RN_UI_MOVE:    rn_ui_update_move  (draw, data); break;
       case RN_UI_LINK:    rn_ui_update_link  (draw, data); break;
       case RN_UI_UNLINK:  rn_ui_update_unlink(draw, data); break;
       case RN_UI_ZOOM:    rn_ui_update_zoom  (draw, data); break;
       case RN_UI_PAN:     rn_ui_update_pan   (draw, data); break;
       case RN_UI_SELECT:  rn_ui_update_select(draw, data); break;
       case RN_UI_NODE:    rn_ui_update_node  (draw, data); break;
       case RN_UI_PARAM:   rn_ui_update_param (draw, data); break;
       case RN_UI_DROPDOWN: rn_ui_update_dropdown(draw, data); break;
       case RN_UI_EDIT:    rn_ui_update_edit  (draw, data); break;
       case RN_UI_MENU:    rn_ui_update_menu  (draw, data); break;
    }

    rn_graph_update_previews(data, draw->pool);
} // >>>
// >>>

// vim: fdm=marker fmr=<<<,>>>
