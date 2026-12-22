#ifndef RAYNODE_H
#define RAYNODE_H

#include "raylib.h"

// version <<<
// before 1.0.0 every new minor version can break programs
#define RN_VERSION_MAJOR 0
#define RN_VERSION_MINOR 1
#define RN_VERSION_PATCH 0
#define RN_VERSION       "0.1.0"
// >>>

// defines <<<
#define RN_NO_ID 0
#define RN_DRAG_THRESHOLD 4.0f // screen pixels, below that it is a click
#define RN_DRAG_STEP      2.0f // screen pixels to change a number parameter by one step
#define RN_ERROR_MAX      256  // bytes, max length of an error message including the end
#define RN_TEXT_MAX       1024 // bytes, max length of an edited text including the end
#define RN_DRAG_FINE      0.1f // speed factor while shift is down
// >>>

// colors <<<
#define RN_BLACK     (Color){  0,   0,   0, 255} // #000000
#define RN_GRAY1     (Color){ 25,  25,  25, 255} // #191919
#define RN_GRAY2     (Color){ 52,  52,  52, 255} // #343434
#define RN_GRAY3     (Color){ 78,  78,  78, 255} // #4E4E4E
#define RN_GRAY4     (Color){103, 103, 103, 255} // #676767
#define RN_GRAY5     (Color){128, 128, 128, 255} // #808080
#define RN_GRAY6     (Color){154, 154, 154, 255} // #9A9A9A
#define RN_GRAY7     (Color){179, 179, 179, 255} // #B3B3B3
#define RN_GRAY8     (Color){204, 204, 204, 255} // #CCCCCC
#define RN_GRAY9     (Color){230, 230, 230, 255} // #E6E6E6
#define RN_WHITE     (Color){255, 255, 255, 255} // #FFFFFF

#define RN_NIGHT     (Color){ 14,  42, 123, 255} // #0E2A7B
#define RN_DENIM     (Color){ 34,  84, 124, 255} // #22547C
#define RN_LAKE      (Color){ 55, 126, 126, 255} // #377E7E
#define RN_TEAL      (Color){ 55, 126,  89, 255} // #377E59
#define RN_MOSS      (Color){ 55, 126,  55, 255} // #377E37
#define RN_FERN      (Color){103, 127,  36, 255} // #677F24
#define RN_LICHEN    (Color){127, 123,  37, 255} // #7F7B25
#define RN_MUD       (Color){123,  97,  29, 255} // #7B611D
#define RN_CHESTNUT  (Color){118,  57,  18, 255} // #763912
#define RN_MAROON    (Color){116,  20,  14, 255} // #74140E
#define RN_WINE      (Color){116,  20,  63, 255} // #74143F
#define RN_PLUM      (Color){116,  20, 123, 255} // #74147B
#define RN_INDIGO    (Color){ 77,  10, 123, 255} // #4D0A7B

#define RN_NAVY      (Color){ 24,  63, 185, 255} // #183FB9 
#define RN_PETROL    (Color){ 55, 125, 185, 255} // #377DB9 
#define RN_SEA       (Color){ 86, 189, 189, 255} // #56BDBD 
#define RN_EMERALD   (Color){ 86, 189, 134, 255} // #56BD86 
#define RN_GRASS      (Color){ 85, 188,  82, 255} // #55BC52 
#define RN_PEAR      (Color){154, 190,  58, 255} // #9ABE3A 
#define RN_OLIVE     (Color){190, 184,  59, 255} // #BEB83B 
#define RN_MUSTARD   (Color){183, 146,  48, 255} // #B79230 
#define RN_RUST      (Color){178,  85,  32, 255} // #B25520 
#define RN_ROYAL     (Color){174,  35,  24, 255} // #AE2318 
#define RN_BORDEAUX  (Color){175,  36,  95, 255} // #AF245F
#define RN_PURPLE    (Color){173,  35, 184, 255} // #AD23B8 
#define RN_OBSIDIAN  (Color){116,  20, 185, 255} // #7414B9

#define RN_OCEAN     (Color){ 33,  81, 238, 255} // #105CFB
#define RN_AZURE     (Color){ 75, 165, 243, 255} // #4BA5F3
#define RN_AQUA      (Color){105, 225, 245, 255} // #69E1F5
#define RN_TURQUOISE (Color){112, 243, 205, 255} // #70F3CD
#define RN_SLIME     (Color){113, 243,  83, 255} // #71F353
#define RN_LIME      (Color){198, 245,  78, 255} // #C6F54E
#define RN_LEMON     (Color){249, 243,  80, 255} // #F9F350
#define RN_HONEY     (Color){248, 214,  72, 255} // #F8D648
#define RN_PUMPKIN   (Color){237, 114,  46, 255} // #ED722E
#define RN_CHERRY    (Color){223,  48,  34, 255} // #DF3022
#define RN_PINK      (Color){231,  50, 126, 255} // #E7327E
#define RN_FUCHSIA   (Color){226,  49, 240, 255} // #E231F0
#define RN_VIOLET    (Color){156,  31, 244, 255} // #9C1FF4

#define RN_STEEL     (Color){172, 195, 250, 255} // #ACC3FA 
#define RN_SKY       (Color){177, 223, 251, 255} // #B1DFFB 
#define RN_BABY      (Color){178, 236, 244, 255} // #B2ECF4 
#define RN_TIFFANY   (Color){180, 245, 233, 255} // #B4F5E9 
#define RN_MINT      (Color){180, 245, 181, 255} // #B4F5B5 
#define RN_APPLE     (Color){231, 248, 170, 255} // #E7F8AA 
#define RN_BUTTER    (Color){253, 251, 174, 255} // #FDFBAE 
#define RN_OAT       (Color){248, 230, 171, 255} // #F8E6AB 
#define RN_PEACH     (Color){244, 202, 168, 255} // #F4CAA8 
#define RN_ROSE      (Color){239, 167, 166, 255} // #EFA7A6 
#define RN_PETALS    (Color){238, 167, 205, 255} // #EEA7CD 
#define RN_ORCHID    (Color){234, 164, 242, 255} // #EAA4F2 
#define RN_LAVENDER  (Color){212, 165, 244, 255} // #D4A5F4 

#define RN_ICE       (Color){223, 229, 245, 255} // #DFE5F5 
#define RN_CLOUD     (Color){226, 240, 248, 255} // #E2F0F8 
#define RN_WATER     (Color){227, 244, 246, 255} // #E3F4F6 
#define RN_DEW       (Color){229, 247, 244, 255} // #E5F7F4 
#define RN_PISTACHIO (Color){228, 247, 229, 255} // #E4F7E5 
#define RN_CELERY    (Color){245, 250, 227, 255} // #F5FAE3 
#define RN_VANILLA   (Color){255, 254, 232, 255} // #FFFEE8 
#define RN_CREAM     (Color){252, 247, 229, 255} // #FCF7E5 
#define RN_SHELL     (Color){251, 239, 229, 255} // #FBEFE5 
#define RN_BLUSH     (Color){247, 228, 228, 255} // #F7E4E4 
#define RN_BELLIS    (Color){243, 223, 234, 255} // #F3DFEA 
#define RN_LILAC     (Color){243, 222, 245, 255} // #F3DEF5 
#define RN_WISTERIA  (Color){237, 224, 246, 255} // #EDE0F6 
// >>>

// enums <<<
typedef enum
{
   RN_PIN_DIR_INPUT,
   RN_PIN_DIR_OUTPUT
} RN_PinDirection;

typedef enum
{
   RN_PIN_UNKNOWN = -1,
   RN_PIN_ANY,     // for generic pipelines
   RN_PIN_IMAGE,
   RN_PIN_AUDIO,
   RN_PIN_VIDEO,
   RN_PIN_TEXT,
   RN_PIN_NUMBER,
   RN_PIN_CUSTOM   // first type added with rn_pool_add_pin_type
} RN_PinType;

typedef enum
{
   RN_COLOR_DEFAULT, // color of the theme for everything that has no own color
   RN_COLOR_GRAY,
   RN_COLOR_RED,
   RN_COLOR_ORANGE,
   RN_COLOR_YELLOW,
   RN_COLOR_GREEN,
   RN_COLOR_TEAL,
   RN_COLOR_BLUE,
   RN_COLOR_PURPLE,
   RN_COLOR_PINK,
   RN_COLOR_COUNT
} RN_Color; // only a name, the theme decides how it looks, see RN_Style

typedef enum
{
   RN_PARAM_BOOL,
   RN_PARAM_NUMBER,
   RN_PARAM_SELECT,
   RN_PARAM_TEXT,
   RN_PARAM_DISPLAY_IMAGE, // displays are read only, they show the result of an action
   RN_PARAM_DISPLAY_TEXT
} RN_ParamType;

typedef enum
{
   RN_LINK_OK = 0,
   RN_LINK_ERR_NO_PIN,
   RN_LINK_ERR_DIRECTION,
   RN_LINK_ERR_TYPE,
   RN_LINK_ERR_ALREADY_CONNECTED
} RN_LinkError;

typedef enum
{
    RN_UI_IDLE,
    RN_UI_MOVE,
    RN_UI_LINK,
    RN_UI_UNLINK,
    RN_UI_ZOOM,
    RN_UI_PAN,
    RN_UI_SELECT,
    RN_UI_NODE,
    RN_UI_PARAM,
    RN_UI_DROPDOWN,
    RN_UI_EDIT,
    RN_UI_MENU
} RN_UIState;

typedef enum
{
   RN_THEME_DARK_DARK,
   RN_THEME_LIGHT_DARK,
   RN_THEME_DARK_LIGHT,
   RN_THEME_LIGHT_LIGHT
} RN_Theme;
// >>>

// typedefs <<<
typedef int RN_Id;
// >>>

// structs <<<

/*
   • RN_GraphData   → core graph data
   • RN_GraphView   → selection + camera
   • RN_UIContext   → interaction FSM
*/

typedef struct
{
   RN_Id            id;
   const char      *name;
   RN_PinDirection  direction;
   RN_PinType       type;
   int              node_id;     // owner
} RN_Pin;

typedef struct
{
   RN_Id         id;
   const char   *name;
   RN_ParamType  type;
   int           node_id;      // owner
   bool          value_bool;   // RN_PARAM_BOOL
   bool          default_bool;
   float         value_number; // RN_PARAM_NUMBER
   float         default_number;
   float         min, max;
   float         step;         // if it is a whole number the value stays whole, also when dragging with shift
   int           value_select; // RN_PARAM_SELECT, index of the item
   int           default_select;
   const char  **items;        // not copied, has to stay valid like the names
   int           item_count;
   char         *value_text;   // RN_PARAM_TEXT and RN_PARAM_DISPLAY_TEXT, owned by the param
   char         *default_text;
   float         display_width; // RN_PARAM_DISPLAY_*, min width
   int           display_rows;  // height in rows
   Image         image;         // RN_PARAM_DISPLAY_IMAGE, only until it is drawn and turned into a texture
   Texture2D     texture;
   char         *display_message; // why a preview is empty, NULL shows the name
} RN_Param;

typedef struct
{
   RN_Id       id;
   const char *type;     // "Blur", "FFmpegFilter", etc.
   const char *label;    // user-visible
   float       x, y;     // world position
   float       width, height;
   bool        is_closed; // collapsed to title only
   void       *userdata; // Lua / backend-specific payload
   int         pin_in_count;
   int         pin_out_count;
} RN_Node;

typedef struct
{
   RN_Id id;
   RN_Id from_pin;  // output pin
   RN_Id to_pin;    // input pin
} RN_Link;

/*
   • RN_Pool     → all node types and pin types that are available, can be used for many graphs
   • RN_NodeType → description of a node, a template for its pins and params
*/

typedef struct
{
   bool     is_param;
   RN_Pin   pin;      // only name, direction and type are used
   RN_Param param;    // only name, type and the default values are used
} RN_TypeItem;

typedef struct RN_Run RN_Run; // passed to the action of a node, gives access to its inputs, params and outputs

typedef bool (*RN_Action)(RN_Run *run);      // returns false if it failed, see rn_run_set_error
typedef void (*RN_FreeValue)(void *value);

typedef struct
{
   char         *name;
   RN_Color      color;
   RN_FreeValue  free_value;
} RN_CustomPinType;

typedef struct
{
   bool                 is_ok;        // the command was started and returned 0
   bool                 is_cancelled; // by the user, because of an error in another node or because the node was removed
   const unsigned char *output;       // stdout, there is always a 0 at the end so that it can be used as text
   int                  size;         // without the 0
   const char          *error;        // stderr
} RN_CommandResult;

typedef bool (*RN_CommandDone)(RN_Run *run, const RN_CommandResult *result, void *userdata); // returns false if it failed, see rn_run_set_error, has to check is_ok because some programs use it for normal results

typedef struct RN_Job RN_Job; // command that is running or waiting

typedef struct
{
   RN_Id        id;
   char        *name;       // unique in the pool
   char        *label;      // user-visible
   char        *category;   // group in the menu
   RN_Color     color;      // of the header
   RN_TypeItem *items;      // pins and params in the order they are shown
   int          item_count;
   RN_Action    action;     // what the node does, can be NULL
   RN_Action    preview;    // fills a display while the graph is edited, can be NULL
   const char  *preview_name; // of the display
   void        *userdata;   // for the action and the preview
} RN_NodeType;

typedef struct
{
   RN_NodeType      *types;
   int               type_count;

   RN_CustomPinType *pin_types;
   int               pin_type_count;

   RN_FreeValue      free_values[RN_PIN_CUSTOM]; // for the values that actions set as outputs, can be NULL, custom types have their own
} RN_Pool;

typedef struct
{
   RN_Node *nodes;
   int      node_count;

   RN_Pin  *pins;
   int      pin_count;

   RN_Param *params;
   int       param_count;

   RN_Link *links;
   int      link_count;

   RN_Id next_id;

   int change_count;         // changes of nodes, values and links, but not of positions
   int preview_change_count; // change_count of the last previews

   // commands of the current run, the first one is running
   RN_Job *jobs;
   int     job_count;
   double  run_start_time;

   // why the last run failed
   RN_Id error_node_id;
   char  error_text[RN_ERROR_MAX];
} RN_GraphData;

typedef struct
{
   RN_Id       type_id; // RN_NO_ID if it is the title of a category
   const char *text;
} RN_MenuRow;

typedef struct
{
   RN_UIState state;

   Vector2    mouse_prev_pos;
   float      mouse_wheel;
   double     mouse_last_click_time;
   Vector2    mouse_press_pos;
   bool       is_mouse_dragged;      // moved further than RN_DRAG_THRESHOLD since press

   bool       is_mouse_multi_press;  // ctrl was down on press

   RN_Id      node_hovered;
   RN_Id      node_clicked;
   RN_Id      node_last_clicked;
   bool       was_node_selected;     // clicked node was already selected on press

   RN_Id      pin_hovered;
   RN_Id      pin_clicked;
   RN_Id      pin_fixed;

   RN_Id      link_floating;

   RN_Id      param_hovered;
   RN_Id      param_clicked;
   float      param_start_value;     // number at the beginning of the drag
   bool       is_drag_fine;          // shift was down in the last frame
   int        item_hovered;          // item of the open dropdown, -1 if none
   RN_Id      param_copied;          // text display that was copied with a click
   double     param_copied_time;

   // menu to add nodes, in screen coordinates so that the size doesn't depend on the zoom
   Vector2     menu_pos;
   float       menu_width;
   RN_MenuRow *menu_rows;            // rows that match the search text
   int         menu_row_count;
   int         menu_row_capacity;
   int         menu_row_selected;    // -1 if none
   float       menu_scroll;          // first visible row

   // text field that is edited, all positions are in bytes
   char       text_buffer[RN_TEXT_MAX];
   int        text_cursor;
   int        text_anchor;           // other end of the selection, same as cursor if nothing is selected
   int        text_scroll;           // first visible character
   bool       is_text_dragged;       // selecting with the mouse


} RN_UIContext;

typedef struct
{
   RN_Id     node_id;
   Rectangle node_rec;
   float     node_roundness;
   Rectangle body_rec;
   float     body_roundness;
   Rectangle coverup_rec;
   int       segments;
   float     title_x;
   float     title_y;
   float     title_height;
   float     pin_spacing;
} RN_NodeLayout;

typedef struct
{
   RN_Id   pin_id;
   Vector2 world_pos;
} RN_PinLayout;

typedef struct
{
   RN_Id     param_id;
   Vector2   label_pos;
   Rectangle value_rec;
} RN_ParamLayout;

typedef struct
{
   RN_Id         *selection;
   int            selection_count;
   int            selection_capacity;

   RN_NodeLayout *node_layouts;
   int            node_layout_count;
   int            node_layout_capacity;

   RN_PinLayout  *pin_layouts;
   int            pin_layout_count;
   int            pin_layout_capacity;

   RN_ParamLayout *param_layouts;
   int             param_layout_count;
   int             param_layout_capacity;

   Vector2        pan;
   float          zoom;

} RN_GraphView;

typedef struct
{
    // geometry
    float node_min_width;
    float node_radius;
    float node_border_thickness;
    float node_highlight_thickness;
    float pin_radius;
    float pin_spacing_open;
    float pin_spacing_closed;
    float pin_label_spacing; // min gap between input and output label
    float param_value_width; // min width of the control on the right side
    float link_thickness;

    // colors
    Color world_bg;
    Color node_bg;
    Color node_border;
    Color node_highlight;
    Color node_error;
    Color node_running;
    Color node_title_bg;       // for RN_COLOR_DEFAULT
    Color node_title_fg_light; // the one that is easier to read on the header is used
    Color node_title_fg_dark;
    Color node_title_colors[RN_COLOR_COUNT]; // header for each RN_Color, RN_COLOR_DEFAULT is not used
    Color pin_label;
    Color pin_any;
    Color pin_image;
    Color pin_audio;
    Color pin_video;
    Color pin_text;
    Color pin_number;
    Color pin_colors[RN_COLOR_COUNT]; // custom pin types for each RN_Color, RN_COLOR_DEFAULT is not used, it is the same as pin_any
    Color param_value_bg;
    Color param_value_fg;
    Color param_value_on;
    Color link_connected;
    Color link_connecting;

    // typography
    Font  font;
    int   font_size;
    int   font_spacing;

} RN_Style;

typedef struct
{
    RN_Style     *style;
    RN_GraphView *view;
    RN_UIContext *ui;
    RN_Pool      *pool; // types for the menu and colors of custom pin types, can be NULL
} RN_DrawContext;
// >>>

// prototypes <<<
extern RN_UIContext * rn_ui_new(void);
extern void           rn_ui_free(RN_UIContext *ui);
extern void           rn_ui_update(RN_DrawContext *draw, RN_GraphData *data); // Escape closes dropdowns and text fields or cancels a run, use SetExitKey(KEY_NULL) so that raylib doesn't quit

extern void           rn_ui_confirm_edit(RN_DrawContext *draw, RN_GraphData *data); // takes over the text that is typed at the moment, call it before saving or running
extern void           rn_ui_reset(RN_UIContext *ui);                             // has to be called if another graph is used
extern bool           rn_ui_is_modifier_down(int key);                            // KEY_LEFT_SHIFT, KEY_LEFT_CONTROL, KEY_LEFT_ALT or KEY_LEFT_SUPER, stands for the left and the right key

extern RN_GraphView * rn_view_new(void);
extern void           rn_view_free(RN_GraphView *view);
extern void           rn_view_update(RN_DrawContext *draw, RN_GraphData *data);

extern RN_GraphData * rn_graph_new(void);
extern void           rn_graph_free(RN_GraphData *data);

// text file with the nodes, their values and links, and with pan and zoom of the view, view can be NULL
// only nodes made from a type can be loaded again, results in displays are not saved
extern bool           rn_graph_save(RN_GraphData *data, RN_GraphView *view, const char *file);

// returns a new graph or NULL if it failed, then the view is not changed
// message needs RN_ERROR_MAX bytes or can be NULL, it tells why it failed, or what was ignored if there is a graph, otherwise it is empty
// to replace a graph call rn_ui_reset and free the old one, do it before rn_view_update
extern RN_GraphData * rn_graph_load(RN_Pool *pool, RN_GraphView *view, const char *file, char *message);

extern RN_Style     * rn_style_new(RN_Theme theme);
extern void           rn_style_free(RN_Style *style);

// all strings are copied, the pool has to stay valid as long as there are nodes made from it
extern RN_Pool      * rn_pool_new(void);
extern void           rn_pool_free(RN_Pool *pool);
extern RN_PinType     rn_pool_add_pin_type(RN_Pool *pool, const char *name, RN_Color color); // returns the existing type if the name is already used
extern RN_PinType     rn_pool_get_pin_type(RN_Pool *pool, const char *name);              // also finds "any", "image", "audio", "video", "text", "number"
extern RN_Id          rn_pool_add_type(RN_Pool *pool, const char *name, const char *label, const char *category); // RN_NO_ID if the name is already used
extern RN_Id          rn_pool_get_type_id(RN_Pool *pool, const char *name);

// names have to be unique in a type, only an input and an output can have the same name, returns false if it was not added
extern bool   rn_type_add_pin(RN_Pool *pool, RN_Id type_id, const char *name, RN_PinDirection dir, RN_PinType type);
extern bool   rn_type_add_param_bool(RN_Pool *pool, RN_Id type_id, const char *name, bool value);
extern bool   rn_type_add_param_number(RN_Pool *pool, RN_Id type_id, const char *name, float value, float min, float max, float step);
extern bool   rn_type_add_param_select(RN_Pool *pool, RN_Id type_id, const char *name, const char **items, int item_count, int value);
extern bool   rn_type_add_param_text(RN_Pool *pool, RN_Id type_id, const char *name, const char *value);

extern bool   rn_type_add_display_image(RN_Pool *pool, RN_Id type_id, const char *name, float width, int row_count);
extern bool   rn_type_add_display_text(RN_Pool *pool, RN_Id type_id, const char *name, float width, int row_count);
extern bool   rn_type_set_color(RN_Pool *pool, RN_Id type_id, RN_Color color); // header of the node, the text color is chosen automatically
extern bool   rn_type_set_action(RN_Pool *pool, RN_Id type_id, RN_Action action, void *userdata);

// shows something in a display while the graph is edited, e.g. what the action would do, without running it
// the preview can read inputs and params like an action but can't start commands, an error is shown in gray in the display
// to get the inputs the actions of the nodes before it are called after every change, so nodes with outputs have to be fast
extern bool   rn_type_set_preview(RN_Pool *pool, RN_Id type_id, const char *display_name, RN_Action preview);
extern void   rn_pool_set_free_value(RN_Pool *pool, RN_PinType type, RN_FreeValue free_value); // all outputs with the same pin type need the same kind of value

// runs the end nodes (nodes with an action but without outputs) and everything they depend on
// if there are selected end nodes in the view only those are used, view can be NULL
// returns false if it failed or if the last run is not finished, commands continue in the background
extern bool         rn_graph_run(RN_GraphData *data, RN_Pool *pool, RN_GraphView *view);
extern bool         rn_graph_is_running(RN_GraphData *data);
extern void         rn_graph_cancel_run(RN_GraphData *data);
extern void         rn_graph_update_run(RN_GraphData *data); // called by rn_ui_update, only needed without GUI
extern void         rn_graph_update_previews(RN_GraphData *data, RN_Pool *pool); // called by rn_ui_update, does nothing if the graph didn't change
extern const char * rn_graph_get_error(RN_GraphData *data, RN_Id *node_id); // why the last run failed, node_id can be NULL

// only for actions, the graph must not be changed while it is running
// an output can be linked to many inputs, so never change the value of an input, create a new one
// outputs are freed after the run with the function from rn_pool_set_free_value
extern void       * rn_run_get_input(RN_Run *run, const char *name); // NULL if it is not linked
extern bool         rn_run_set_output(RN_Run *run, const char *name, void *value);
extern bool         rn_run_get_bool(RN_Run *run, const char *name);
extern float        rn_run_get_number(RN_Run *run, const char *name);
extern int          rn_run_get_select(RN_Run *run, const char *name);
extern const char * rn_run_get_text(RN_Run *run, const char *name);
extern bool         rn_run_set_image(RN_Run *run, const char *name, Image image);      // shows it in a display, the image is freed by raynode
extern bool         rn_run_set_text(RN_Run *run, const char *name, const char *text);  // shows it in a display

// starts a program in the background, only for end nodes, no shell is used so the arguments don't need quotes
// done is always called exactly once, even if the command is cancelled or can't be started, so it can free the userdata
// inputs are not available in done
extern bool         rn_run_start_command(RN_Run *run, const char **args, int arg_count, RN_CommandDone done, void *userdata);

extern void       * rn_run_get_userdata(RN_Run *run);
extern RN_Id        rn_run_get_node_id(RN_Run *run);
extern bool         rn_run_set_error(RN_Run *run, const char *text); // always returns false, so that an action can return it

extern RN_Id  rn_graph_add_node_from_type(RN_GraphData *data, RN_Pool *pool, RN_Id type_id);
extern RN_Id  rn_graph_add_node(RN_GraphData *data, const char *type, const char *label);
extern RN_Id  rn_graph_add_link(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id); // RN_NO_ID if the pins don't fit or if it would be a loop
extern int    rn_graph_get_run_order(RN_GraphData *data, RN_Id *node_ids); // every node comes after the nodes it depends on, needs space for node_count ids, returns the number of ids
extern void   rn_graph_remove_node(RN_GraphData *data, RN_Id node_id); // also removes its pins and links, userdata is not freed
extern void   rn_graph_remove_link(RN_GraphData *data, RN_Id link_id);

extern void   rn_graph_draw(RN_DrawContext *draw, RN_GraphData *data);
extern void   rn_view_draw(RN_DrawContext *draw, RN_GraphData *data);
extern void   rn_ui_draw(RN_DrawContext *draw, RN_GraphData *data);

extern RN_Id  rn_node_add_pin(RN_GraphData *data, RN_Id node_id, const char *name, RN_PinDirection dir, RN_PinType type);

// pins and parameters are shown in the order they are added to the node
extern RN_Id  rn_node_add_param_bool(RN_GraphData *data, RN_Id node_id, const char *name, bool value);
extern RN_Id  rn_node_add_param_number(RN_GraphData *data, RN_Id node_id, const char *name, float value, float min, float max, float step);
extern RN_Id  rn_node_add_param_select(RN_GraphData *data, RN_Id node_id, const char *name, const char **items, int item_count, int value);
extern RN_Id  rn_node_add_param_text(RN_GraphData *data, RN_Id node_id, const char *name, const char *value);
extern RN_Id  rn_node_add_display_image(RN_GraphData *data, RN_Id node_id, const char *name, float width, int row_count);
extern RN_Id  rn_node_add_display_text(RN_GraphData *data, RN_Id node_id, const char *name, float width, int row_count);
extern bool   rn_param_get_bool(RN_GraphData *data, RN_Id param_id);
extern void   rn_param_set_bool(RN_GraphData *data, RN_Id param_id, bool value);
extern float  rn_param_get_number(RN_GraphData *data, RN_Id param_id);
extern void   rn_param_set_number(RN_GraphData *data, RN_Id param_id, float value);
extern int    rn_param_get_select(RN_GraphData *data, RN_Id param_id); // index of the item, -1 if it is not a select param
extern void   rn_param_set_select(RN_GraphData *data, RN_Id param_id, int value);
extern const char * rn_param_get_text(RN_GraphData *data, RN_Id param_id); // valid until the text changes
extern void   rn_param_set_text(RN_GraphData *data, RN_Id param_id, const char *value);
extern void   rn_param_set_image(RN_GraphData *data, RN_Id param_id, Image image); // the image is freed by raynode
extern void   rn_param_reset(RN_GraphData *data, RN_Id param_id); // back to the value it was added with

extern RN_Id  rn_node_get_pin_id(RN_GraphData *data, RN_Id node_id, const char *name, RN_PinDirection dir);
extern RN_Id  rn_node_get_param_id(RN_GraphData *data, RN_Id node_id, const char *name);
extern RN_Id  rn_pin_get_node_id(RN_GraphData *data, RN_Id pin_id);
extern RN_Id  rn_pin_get_source_id(RN_GraphData *data, RN_Id pin_id); // output pin that is linked to an input pin, RN_NO_ID if there is none
extern void   rn_node_set_pos(RN_GraphData *data, RN_Id n, Vector2 pos);
extern void   rn_node_get_pos(RN_GraphData *data, RN_Id n, Vector2 *pos);
// >>>

#endif // RAYNODE_H

// vim: fdm=marker fmr=<<<,>>>
