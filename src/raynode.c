#include "raynode.h"
#include "raylib.h"
#include "raymath.h"

/* #include <stdio.h> */
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// private function prototypes <<<
static inline RN_Id rn_next_id(RN_Graph *g);

static void         rn_view_select_node(RN_GraphView *view, RN_Id id, bool multi);
static void         rn_view_clear_selection(RN_GraphView *view);

static void         rn_ui_update_idle(RN_UIContext *ui, RN_GraphView *view, RN_Graph *g);
static void         rn_ui_update_move(RN_UIContext *ui, RN_GraphView *view, RN_Graph *g);
static void         rn_ui_update_link(RN_UIContext *ui, RN_GraphView *view, RN_Graph *g);
static void         rn_ui_update_pan (RN_UIContext *ui, RN_GraphView *view, RN_Graph *g);

static RN_Node *    rn_graph_get_node(RN_Graph *g, RN_Id node_id);
static RN_Pin  *    rn_graph_get_pin (RN_Graph *g, RN_Id pin_id );
static RN_Link *    rn_graph_get_link(RN_Graph *g, RN_Id link_id);
static RN_Id        rn_graph_link_pins(RN_Graph *g, RN_Id from_pin, RN_Id to_pin);
static bool         rn_graph_can_link(RN_Graph *g, RN_Id from_pin_id, RN_Id to_pin_id);
static void         rn_graph_move_selected_nodes(RN_Graph *g, RN_GraphView *view, Vector2 delta);

static int          rn_node_count_pins(RN_Graph *g, RN_Node *n, RN_PinDirection dir);
static void         rn_node_draw(RN_Graph *g, RN_Node *n);
static void         rn_node_draw_pins(RN_Graph *g, RN_Node *n);
static RN_Id        rn_node_at_pos(RN_Graph *g, Vector2 pos);

static Vector2      rn_pin_calc_world_pos(RN_Graph *g, RN_Pin *p);
static bool         rn_pin_is_type_compatible(RN_PinType a, RN_PinType b);
static RN_Id        rn_pin_at_pos(RN_Graph *g, Vector2 pos, float radius);

static void         rn_link_draw(RN_Graph *g, RN_Link *l);
// >>>

// private functions <<<
static inline RN_Id rn_next_id(RN_Graph *g) // <<<
{
   return g->next_id++;
} // >>>

static int rn_node_count_pins(RN_Graph *g, RN_Node *n, RN_PinDirection dir) // <<<
{
   int count = 0;
   for (int i = 0; i < g->pin_count; i++)
   {
      RN_Pin *p = &g->pins[i];
      if (p->node_id == n->id && p->direction == dir)
      {
         count++;
      }
   }
   return count;
} // >>>

static RN_Id rn_graph_link_pins(RN_Graph *g, RN_Id from_pin, RN_Id to_pin) // <<<
{
   g->links = realloc(g->links, sizeof(RN_Link) * (g->link_count + 1));

   RN_Link *l = &g->links[g->link_count++];

   memset(l, 0, sizeof(*l));
   l->id       = rn_next_id(g);
   l->from_pin = from_pin;
   l->to_pin   = to_pin;

   // update pin state
   for (int i = 0; i < g->pin_count; i++)
   {
      if (g->pins[i].id == from_pin || g->pins[i].id == to_pin)
      {
         g->pins[i].link_id = l->id;
      }
   }

   return l->id;
} // >>>

static bool rn_graph_can_link(RN_Graph *g, RN_Id from_pin_id, RN_Id to_pin_id) // <<<
{
   RN_Pin *from = rn_graph_get_pin(g, from_pin_id);
   RN_Pin *to   = rn_graph_get_pin(g, to_pin_id);

   if (!from || !to)
   {
      return false;
   }

   if (from->direction != RN_PIN_OUTPUT)
   {
      return false;
   }

   if (to->direction != RN_PIN_INPUT)
   {
      return false;
   }

   if (!rn_pin_is_type_compatible(from->type, to->type))
   {
      return false;
   }

   if (to->link_id != RN_NO_ID) // TODO: remove later this check when we can connect to multpile nodes
   {
      return false;
   }

   return true;
} // >>>

static Vector2 rn_pin_calc_world_pos(RN_Graph *g, RN_Pin *p) // <<<
{
   RN_Node *n = rn_graph_get_node(g, p->node_id);

   int index = 0;
   int total = 0;

   // determine vertical index
   for (int i = 0; i < g->pin_count; i++)
   {
      RN_Pin *q = &g->pins[i];
      if (q->node_id == n->id && q->direction == p->direction)
      {
         if (q->id == p->id)
         {
            break;
         }
         index++;
      }
   }

   total = rn_node_count_pins(g, n, p->direction);

   float spacing = n->height / (total + 1);
   float y = n->y + spacing * (index + 1);
   float x = (p->direction == RN_PIN_INPUT) ? (n->x) : (n->x + n->width);

   return (Vector2){ x, y };
} // >>>

static RN_Node *rn_graph_get_node(RN_Graph *g, RN_Id node_id) // <<<
{
   for (int i = 0; i < g->node_count; i++)
   {
      if (g->nodes[i].id == node_id)
      {
         return &g->nodes[i];
      }
   }
   return NULL;
} // >>>

static RN_Pin *rn_graph_get_pin(RN_Graph *g, RN_Id pin_id) // <<<
{
   for (int i = 0; i < g->pin_count; i++)
   {
      if (g->pins[i].id == pin_id)
      {
         return &g->pins[i];
      }
   }
   return NULL;
} // >>>

static RN_Link *rn_graph_get_link(RN_Graph *g, RN_Id link_id) // <<<
{
   for (int i = 0; i < g->link_count; i++)
   {
      if (g->links[i].id == link_id)
      {
         return &g->links[i];
      }
   }
   return NULL;
} // >>>

static void rn_node_draw(RN_Graph *g, RN_Node *n) // <<<
{
   Rectangle node_rec = { n->x, n->y, n->width, n->height };
   float roundness = 0.1; // make part of style config
   int   segments  = 6   ; // make part of style config

   DrawRectangleRounded     (node_rec, roundness, segments, LIGHTGRAY);
   DrawRectangleRoundedLines(node_rec, roundness, segments, RAYWHITE );

   DrawText(n->label, n->x + 8, n->y + 6, 14, DARKGRAY);
} // >>>

static void rn_node_draw_pins(RN_Graph *g, RN_Node *n) // <<<
{
   Vector2 pos;
   Color   c;

   for (int i = 0; i < g->pin_count; i++)
   {
      RN_Pin *p = &g->pins[i];
      if (p->node_id != n->id)
      {
         continue;
      }

      pos = rn_pin_calc_world_pos(g, p);

      c = (p->direction == RN_PIN_INPUT) ? SKYBLUE : ORANGE;

      DrawCircleV(pos, 5, c);
   }
} // >>>

static void rn_link_draw(RN_Graph *g, RN_Link *l) // <<<
{
   RN_Pin *from = rn_graph_get_pin(g, l->from_pin);
   RN_Pin *to   = rn_graph_get_pin(g, l->to_pin);

   if (!from || !to)
   {
      return;
   }

   Vector2 a = rn_pin_calc_world_pos(g, from);
   Vector2 b = rn_pin_calc_world_pos(g, to);

   DrawLineBezier(a, b, 2.0f, RAYWHITE);
} // >>>

static bool rn_pin_is_type_compatible(RN_PinType a, RN_PinType b) // <<<
{
   if ((a == RN_PIN_ANY) || (b == RN_PIN_ANY))
   {
      return true;
   }

   return a == b;
} // >>>

static RN_Id rn_node_at_pos(RN_Graph *g, Vector2 pos) // <<<
{
   RN_Node *n;

   // iterate back to front so later nodes are "on top"
   for (int i = g->node_count - 1; i >= 0; i--)
   {
      n = &g->nodes[i];

      if ((pos.x >= n->x) && (pos.x <= (n->x + n->width)) && (pos.y >= n->y) && (pos.y <= (n->y + n->height)))
      {
         return n->id;
      }
   }
   return RN_NO_ID;
} // >>>

static RN_Id rn_pin_at_pos(RN_Graph *g, Vector2 pos, float radius) // <<<
{
   Vector2 wpos;
   RN_Pin *p;
   float   dx;
   float   dy;
   float   r2 = radius * radius;

   for (int i = 0; i < g->pin_count; i++)
   {
      p   = &g->pins[i];
      wpos= rn_pin_calc_world_pos(g, p);
      dx  = pos.x - wpos.x;
      dy  = pos.y - wpos.y;

      if (dx*dx + dy*dy <= r2)
      {
         return p->id;
      }
   }

   return RN_NO_ID;
} // >>>

static void rn_view_select_node(RN_GraphView *view, RN_Id id, bool multi) // <<<
{
   if (!multi)
   {
      view->selection_count = 0; // Clear selection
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

static void rn_view_clear_selection(RN_GraphView *view) // <<<
{
   // We don't free the memory here to avoid constant malloc/free usage.
   // We can rely on rn_ui_free to clean up the actual pointer later.
   view->selection_count = 0;
} // >>>

static void rn_graph_move_selected_nodes(RN_Graph *g, RN_GraphView *view, Vector2 delta) // <<<
{
   for (int i = 0; i < view->selection_count; i++)
   {
      RN_Node *n = rn_graph_get_node(g, view->selection[i]);
      if (n)
      {
         n->x += delta.x;
         n->y += delta.y;
      }
   }
} // >>>

static void rn_ui_update_idle(RN_UIContext *ui, RN_GraphView *view, RN_Graph *g) // <<<
{
   Vector2 m = GetMousePosition();

   ui->hot_pin  = rn_pin_at_pos(g, m, 6.0f);
   ui->hot_node = (ui->hot_pin == RN_NO_ID) ? rn_node_at_pos(g, m) : RN_NO_ID;

   if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
   {
      if (ui->hot_pin != RN_NO_ID)
      {
         ui->state      = RN_UI_LINK;
         ui->active_pin = ui->hot_pin;
      }
      else if (ui->hot_node != RN_NO_ID)
      {
         rn_view_select_node(view, ui->hot_node, false);
         ui->state       = RN_UI_MOVE;
         ui->mouse_start = m;
         ui->mouse_prev  = m;
      }
      else
      {
         rn_view_clear_selection(view);
         ui->state      = RN_UI_PAN;
         ui->mouse_prev = m;
      }
   }
} // >>>

static void rn_ui_update_move(RN_UIContext *ui, RN_GraphView *view, RN_Graph *g) // <<<
{
   Vector2 m = GetMousePosition();
   Vector2 delta = Vector2Subtract(m, ui->mouse_prev);

   rn_graph_move_selected_nodes(g, view, delta);

   ui->mouse_prev = m;

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      ui->state = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_link(RN_UIContext *ui, RN_GraphView *view, RN_Graph *g) // <<<
{
   Vector2 m = GetMousePosition();

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      RN_Id target_pin = rn_pin_at_pos(g, m, 6.0f);

      if (target_pin != RN_NO_ID)
      {
         rn_graph_add_link(g, ui->active_pin, target_pin);
      }

      ui->active_pin = RN_NO_ID;
      ui->state = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_pan(RN_UIContext *ui, RN_GraphView *view, RN_Graph *g) // <<<
{
   Vector2 m = GetMousePosition();
   Vector2 delta = Vector2Subtract(m, ui->mouse_prev);

   // Update the camera/pan
   view->pan = Vector2Add(view->pan, delta);

   ui->mouse_prev = m;

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      ui->state = RN_UI_IDLE;
   }
} // >>>
// >>>

// public functions <<<
RN_Graph * rn_graph_new(void) // <<<
{
   RN_Graph *g = malloc(sizeof *g);
   if (!g)
   {
      return NULL;
   }
   memset(g, 0, sizeof *g);
   g->next_id = 1;
   return g;
} // >>>

void rn_graph_free(RN_Graph *g) // <<<
{
   free(g->nodes);
   free(g->pins);
   free(g->links);
   free(g);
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
   free(ui);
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

void rn_view_free(RN_GraphView *gv) // <<<
{
   free(gv);
} // >>>

RN_Id rn_graph_add_node(RN_Graph *g, const char *type, const char *label) // <<<
{
   g->nodes = realloc(g->nodes, sizeof(RN_Node) * (g->node_count + 1));

   RN_Node *n = &g->nodes[g->node_count++];

   memset(n, 0, sizeof(*n));
   n->id     = rn_next_id(g);
   n->type   = type;
   n->label  = label;

   // sensible defaults
   n->x      = 100;
   n->y      = 100;
   n->width  = 160;
   n->height = 100;

   return n->id;
} // >>>

RN_Id rn_node_add_pin(RN_Graph *g, RN_Id node_id, const char *name, RN_PinDirection dir, RN_PinType type) // <<<
{
   g->pins = realloc(g->pins, sizeof(RN_Pin) * (g->pin_count + 1));

   RN_Pin *p = &g->pins[g->pin_count++];

   RN_Node *n = rn_graph_get_node(g, node_id);

   memset(p, 0, sizeof(*p));
   p->id        = rn_next_id(g);
   p->name      = name;
   p->direction = dir;
   p->type      = type;
   p->node_id   = n->id;
   p->link_id   = RN_NO_ID;

   // Optional: auto-layout later
   p->x = 0;
   p->y = 0;

   // Track pin count per node (optional)
   n->pin_count++;

   return p->id;
} // >>>

RN_Id rn_graph_add_link(RN_Graph *g, RN_Id from_pin_id, RN_Id to_pin_id) // <<<
{
   if (!rn_graph_can_link(g, from_pin_id, to_pin_id))
   {
      return RN_NO_ID;
   }

   return rn_graph_link_pins(g, from_pin_id, to_pin_id);
} // >>>

void rn_graph_draw(RN_Graph *g) // <<<
{
   for (int i = 0; i < g->link_count; i++)
   {
      rn_link_draw(g, &g->links[i]);
   }

   for (int i = 0; i < g->node_count; i++)
   {
      rn_node_draw(g, &g->nodes[i]);
      rn_node_draw_pins(g, &g->nodes[i]);
   }
} // >>>

void rn_node_set_pos(RN_Graph *g, RN_Id node_id, Vector2 pos) // <<<
{
   RN_Node *n = rn_graph_get_node(g, node_id);

   if (!n)
   {
      return;
   }

   n->x = pos.x;
   n->y = pos.y;
} // >>>

void rn_node_get_pos(RN_Graph *g, RN_Id node_id, Vector2 *pos) // <<<
{
   RN_Node *n = rn_graph_get_node(g, node_id);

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

void rn_ui_update(RN_UIContext *ui, RN_GraphView *view, RN_Graph *g) // <<<
{
    switch (ui->state)
    {
       case RN_UI_IDLE:    rn_ui_update_idle(ui, view, g);    break;
       case RN_UI_MOVE:    rn_ui_update_move(ui, view, g);    break;
       case RN_UI_LINK:    rn_ui_update_link(ui, view, g);    break;
       case RN_UI_PAN:     rn_ui_update_pan(ui, view, g);     break;
    }
} // >>>


/* void rn_graph_handle_mouse(RN_Graph *g) // <<< */
/* { */
/*    Vector2 mouse_pos; */
/*    RN_Id   id; */
/*    RN_Node *node; */
/*  */
/*    if ( IsMouseButtonDown(MOUSE_LEFT_BUTTON) ) */
/*    { */
/*       SetMouseCursor(MOUSE_CURSOR_POINTING_HAND); */
/*       mouse_pos = GetMousePosition(); */
/*       id = rn_node_at_pos(g, mouse_pos); */
/*       if (id != RN_NO_ID) */
/*       { */
/*          node = rn_graph_get_node(g, id); */
/*          printf("name=%s, id=%d, x=%f, y=%f\n", node->type, node->id, node->x, node->y); */
/*       } */
/*    } */
/*  */
/*    if ( IsMouseButtonReleased(MOUSE_LEFT_BUTTON) ) */
/*    { */
/*       SetMouseCursor(MOUSE_CURSOR_DEFAULT); */
/*    } */
/* } // >>> */

/* void rn_graph_handle_keyboard(RN_Graph *g) // <<< */
/* { */
/*    if (IsKeyPressed(KEY_F)) */
/*    { */
/*       ToggleFullscreen(); */
/*    } */
/* } // >>> */
// >>>

// vim: fdm=marker fmr=<<<,>>>
