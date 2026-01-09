#ifndef RAYNODE_H
#define RAYNODE_H

#include "raylib.h"

// defines <<<
#define RN_NO_ID 0
// >>>

// enums <<<
typedef enum
{
   RN_PIN_INPUT,
   RN_PIN_OUTPUT
} RN_PinDirection;

typedef enum
{
   RN_PIN_ANY,     // for generic pipelines
   RN_PIN_IMAGE,
   RN_PIN_AUDIO,
   RN_PIN_VIDEO,
   RN_PIN_TEXT,
   RN_PIN_NUMBER
} RN_PinType;

typedef enum
{
   RN_OK = 0,
   RN_LINK_ERR_NO_PIN,
   RN_LINK_ERR_DIRECTION,
   RN_LINK_ERR_TYPE,
   RN_LINK_ERR_ALREADY_CONNECTED
} RN_Error;

typedef enum
{
    RN_UI_IDLE,
    RN_UI_MOVE,
    RN_UI_LINK,
    RN_UI_UNLINK,
    RN_UI_ZOOM,
    RN_UI_PAN
} RN_UIState;

typedef enum
{
   RN_THEME_DARK,
   RN_THEME_LIGHT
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
   int              link_id;     // RN_NO_ID if unconnected (or allow multi later)
   float            x, y;        // pin position local to node
} RN_Pin;

typedef struct
{
   RN_Id       id;
   const char *type;     // "Blur", "FFmpegFilter", etc.
   const char *label;    // user-visible
   float       x, y;     // canvas position
   float       width, height;
   RN_Pin     *pins;
   int         pin_count;
   void       *userdata; // Lua / backend-specific payload
} RN_Node;

typedef struct
{
   RN_Id id;
   RN_Id from_pin;  // output pin
   RN_Id to_pin;    // input pin
} RN_Link;

typedef struct
{
   RN_Node *nodes;
   int      node_count;

   RN_Pin  *pins;
   int      pin_count;

   RN_Link *links;
   int      link_count;

   RN_Id next_id;
} RN_GraphData;

typedef struct
{
   RN_UIState state;

   Vector2    mouse_prev_pos;
   float      mouse_wheel;

   RN_Id      node_hovered;

   RN_Id      pin_hovered;
   RN_Id      pin_clicked;
   RN_Id      pin_fixed;

   RN_Id      link_floating;

} RN_UIContext;

typedef struct
{
   RN_Id    *selection;
   int       selection_count;
   int       selection_capacity;

   Vector2   pan;
   float     zoom;
} RN_GraphView;

typedef struct
{
    // geometry
    float node_radius;
    float node_border_thickness;
    float node_highlight_thickness;
    float pin_radius;
    float link_thickness;

    // colors
    Color world_bg;
    Color node_bg;
    Color node_border;
    Color node_highlight;
    Color node_title_bg;
    Color node_title_fg;
    Color pin_in;
    Color pin_out;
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
} RN_DrawContext;

/* typedef struct */
/* { */
/*     RN_GraphData *graph; */
/*     RN_GraphView *view;  */
/*     RN_UIContext *ui;    */
/* } RN_GraphEditor; */
// >>>

// prototypes <<<
extern RN_UIContext * rn_ui_new(void);
extern void           rn_ui_free(RN_UIContext *ui);
extern void           rn_ui_update(RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data);

extern RN_GraphView * rn_view_new(void);
extern void           rn_view_free(RN_GraphView *view);

extern RN_GraphData * rn_graph_new(void);
extern void           rn_graph_free(RN_GraphData *data);

extern RN_Style     * rn_style_new(RN_Theme theme);
extern void           rn_style_free(RN_Style *style);

extern RN_Id  rn_graph_add_node(RN_GraphData *data, const char *type, const char *label);
extern RN_Id  rn_graph_add_link(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id);

extern void   rn_graph_draw(RN_DrawContext *draw, RN_GraphData *data);
extern void   rn_view_draw(RN_DrawContext *draw, RN_GraphData *data);
extern void   rn_ui_draw(RN_DrawContext *draw, RN_GraphData *data);

extern RN_Id  rn_node_add_pin(RN_GraphData *data, RN_Id node_id, const char *name, RN_PinDirection dir, RN_PinType type);
extern void   rn_node_set_pos(RN_GraphData *data, RN_Id n, Vector2 pos);
extern void   rn_node_get_pos(RN_GraphData *data, RN_Id n, Vector2 *pos);
// >>>

#endif // RAYNODE_H

// vim: fdm=marker fmr=<<<,>>>
