#include "raynode.h"
#include "raylib.h"
#include "raymath.h"

/* #include <stdio.h> */
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// private prototypes <<<
static inline RN_Id rn_next_id(RN_GraphData *data);
static        void  rn_draw_text(RN_DrawContext *draw, const char *text, Vector2 pos, Color color);

static void         rn_view_select_node(RN_GraphView *view, RN_Id id, bool multi);
static void         rn_view_clear_selection(RN_GraphView *view);
static bool         rn_view_node_is_selected(RN_GraphView *view, RN_Id id);
static Vector2      rn_view_screen_to_world(RN_GraphView *view, Vector2 screen_pos);

static void         rn_ui_update_idle  (RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data);
static void         rn_ui_update_move  (RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data);
static void         rn_ui_update_link  (RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data);
static void         rn_ui_update_unlink(RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data);
static void         rn_ui_update_pan   (RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data);
static void         rn_ui_update_zoom  (RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data);

static RN_Node *    rn_graph_get_node(RN_GraphData *data, RN_Id node_id);
static RN_Pin  *    rn_graph_get_pin (RN_GraphData *data, RN_Id pin_id );
static RN_Link *    rn_graph_get_link(RN_GraphData *data, RN_Id link_id);
static bool         rn_graph_can_link(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id);
static RN_Id        rn_graph_link_pins(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id);
static void         rn_graph_update_link(RN_GraphData *data, RN_Id link_id, RN_Id to_pin_id);
static void         rn_graph_remove_link(RN_GraphData *data, RN_Id link_id);
static void         rn_graph_move_selected_nodes(RN_GraphData *data, RN_GraphView *view, Vector2 delta);

static int          rn_node_count_pins(RN_GraphData *data, RN_Node *n, RN_PinDirection dir);
static void         rn_node_draw(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n);
static void         rn_node_draw_pins(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n);
static RN_Id        rn_node_at_pos(RN_GraphData *data, Vector2 pos);

static Vector2      rn_pin_calc_world_pos(RN_GraphData *data, RN_Pin *p);
static bool         rn_pin_is_type_compatible(RN_PinType a, RN_PinType b);
static bool         rn_pin_has_link(RN_GraphData *data, RN_Id pin_id);
static bool         rn_pin_has_direction(RN_GraphData *data, RN_Id pin_id, RN_PinDirection dir);
static RN_Id        rn_pin_get_link(RN_GraphData *data, RN_Id pin_id);
static RN_Id        rn_pin_at_pos(RN_GraphData *data, Vector2 pos, float radius);

static void         rn_link_draw(RN_DrawContext *draw, RN_GraphData *data, RN_Link *link);
// >>>

// private functions <<<
static inline RN_Id rn_next_id(RN_GraphData *data) // <<<
{
   return data->next_id++;
} // >>>

void rn_draw_text(RN_DrawContext *draw, const char *text, Vector2 pos, Color color) // <<<
{
    DrawTextEx(draw->style->font, text, pos, draw->style->font_size, draw->style->font_spacing, color);
} // >>>

static int rn_node_count_pins(RN_GraphData *data, RN_Node *n, RN_PinDirection dir) // <<<
{
   int count = 0;
   for (int i = 0; i < data->pin_count; i++)
   {
      RN_Pin *p = &data->pins[i];
      if (p->node_id == n->id && p->direction == dir)
      {
         count++;
      }
   }
   return count;
} // >>>

static bool rn_graph_can_link(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id) // <<<
{
   RN_Pin *from = rn_graph_get_pin(data, from_pin_id);
   RN_Pin *to   = rn_graph_get_pin(data, to_pin_id);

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

static RN_Id rn_graph_link_pins(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id) // <<<
{
   data->links = realloc(data->links, sizeof(RN_Link) * (data->link_count + 1));

   RN_Link *l = &data->links[data->link_count++];

   memset(l, 0, sizeof(*l));
   l->id       = rn_next_id(data);
   l->from_pin = from_pin_id;
   l->to_pin   = to_pin_id;

   // update pin state
   for (int i = 0; i < data->pin_count; i++)
   {
      if (data->pins[i].id == from_pin_id || data->pins[i].id == to_pin_id)
      {
         data->pins[i].link_id = l->id;
      }
   }

   return l->id;
} // >>>

void rn_graph_update_link(RN_GraphData *data, RN_Id link_id, RN_Id to_pin_id) // <<<
{
   if (!data || (link_id == RN_NO_ID) || (to_pin_id == RN_NO_ID))
   {
      return;
   }

   RN_Link *link = rn_graph_get_link(data, link_id);

   if(!link)
   {
      return;
   }

   // unlink curr pin
   RN_Pin * curr_pin = rn_graph_get_pin(data, link->to_pin);
   if(!curr_pin)
   {
      return;
   }
   curr_pin->link_id = RN_NO_ID;

   // update link
   link->to_pin = to_pin_id;

   // update new pin
   RN_Pin * new_pin = rn_graph_get_pin(data, to_pin_id);
   if (!new_pin || (new_pin->link_id != RN_NO_ID) || (new_pin->direction != RN_PIN_INPUT))
   {
      rn_graph_remove_link(data, link_id);
      return;
   }
   new_pin->link_id = link_id;

   return;
} // >>>

void rn_graph_remove_link(RN_GraphData *data, RN_Id link_id) // <<<
{
   if (!data || (link_id == RN_NO_ID))
   {
      return;
   }

   // we are looping and not using rn_graph_get_link() because we also need to shift the array
   for (int i = 0; i < data->link_count; ++i)
   {
      RN_Link *link = &(data->links[i]);
      if (link->id == link_id)
      {
         // clear pin connections
         if (link->from_pin != RN_NO_ID) {
            RN_Pin *from = rn_graph_get_pin(data, link->from_pin);
            if (from->link_id == link_id)
            {
               from->link_id = RN_NO_ID;
            }
         }
         if (link->to_pin != RN_NO_ID) {
            RN_Pin *to = rn_graph_get_pin(data, link->to_pin);
            if (to->link_id == link_id)
            {
               to->link_id = RN_NO_ID;
            }
         }

         // remove link by shifting array left
         for (int j = i; j + 1 < data->link_count; ++j)
         {
            data->links[j] = data->links[j + 1];
         }
         data->link_count--;

         return;
      }
   }
} // >>>

static Vector2 rn_pin_calc_world_pos(RN_GraphData *data, RN_Pin *p) // <<<
{
   RN_Node *n = rn_graph_get_node(data, p->node_id);

   int index = 0;
   int total = 0;

   // determine vertical index
   for (int i = 0; i < data->pin_count; i++)
   {
      RN_Pin *q = &data->pins[i];
      if ((q->node_id == n->id) && (q->direction == p->direction))
      {
         if (q->id == p->id)
         {
            break;
         }
         index++;
      }
   }

   total = rn_node_count_pins(data, n, p->direction);

   float spacing = n->height / (total + 1);
   float y = n->y + spacing * (index + 1);
   float x = (p->direction == RN_PIN_INPUT) ? (n->x) : (n->x + n->width);

   return (Vector2){ x, y };
} // >>>

static RN_Node *rn_graph_get_node(RN_GraphData *data, RN_Id node_id) // <<<
{
   for (int i = 0; i < data->node_count; i++)
   {
      if (data->nodes[i].id == node_id)
      {
         return &data->nodes[i];
      }
   }
   return NULL;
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

static void rn_node_draw(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n) // <<<
{
   int   segments              = 12;
   float node_height           = n->height;
   Color border_color          = draw->style->node_border;
   float border_thickness      = draw->style->node_border_thickness;
   float titlebar_height       = draw->style->font_size * 1.5f; // 50% more than the font size
   float title_y_offset        = (titlebar_height - draw->style->font_size) * 0.5f;
   float node_roundness        = draw->style->node_radius / (fminf(n->width, node_height                    ) * 0.5f);
   float nodecontent_roundness = draw->style->node_radius / (fminf(n->width, (node_height - titlebar_height)) * 0.5f);

   Rectangle node_rec          = {n->x, n->y                  , n->width, node_height                  };
   Rectangle nodecontent_rec   = {n->x, n->y + titlebar_height, n->width, node_height - titlebar_height};
   Rectangle coverup_rec       = {n->x, n->y + titlebar_height, n->width, draw->style->node_radius     };

   DrawRectangleRounded(node_rec       , node_roundness       , segments, draw->style->node_title_bg);
   DrawRectangleRounded(nodecontent_rec, nodecontent_roundness, segments, draw->style->node_bg      );
   DrawRectangleRec    (coverup_rec    ,                                  draw->style->node_bg      );

   rn_draw_text(draw, n->label, (Vector2){n->x + 8, n->y + title_y_offset}, draw->style->node_title_fg);

   if (rn_view_node_is_selected(draw->view, n->id))
   {
      border_color     = draw->style->node_highlight;
      border_thickness = draw->style->node_highlight_thickness;
   }
   DrawRectangleRoundedLinesEx(node_rec, node_roundness, segments, border_thickness, border_color);
} // >>>

static void rn_node_draw_pins(RN_DrawContext *draw, RN_GraphData *data, RN_Node *n) // <<<
{
   Vector2 pos;
   Color   c;

   for (int i = 0; i < data->pin_count; i++)
   {
      RN_Pin *p = &data->pins[i];
      if (p->node_id != n->id)
      {
         continue;
      }

      pos = rn_pin_calc_world_pos(data, p);

      c = (p->direction == RN_PIN_INPUT) ? draw->style->pin_in : draw->style->pin_out;

      DrawCircleV(pos, draw->style->pin_radius, c);
   }
} // >>>

static void rn_link_draw(RN_DrawContext *draw, RN_GraphData *data, RN_Link *link) // <<<
{
   RN_Pin *from = rn_graph_get_pin(data, link->from_pin);
   RN_Pin *to   = rn_graph_get_pin(data, link->to_pin);

   if ((!from || !to) || (link->id == draw->ui->link_floating))
   {
      return;
   }

   Vector2 a = rn_pin_calc_world_pos(data, from);
   Vector2 b = rn_pin_calc_world_pos(data, to);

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
   for (int i = 0; i < data->pin_count; i++)
   {
      RN_Pin *p = &data->pins[i];
      if ((p->id == pin_id) && (p->link_id != RN_NO_ID))
      {
         return true;
      }
   }
   return false;
} // >>>

static bool rn_pin_has_direction(RN_GraphData *data, RN_Id pin_id, RN_PinDirection dir) // <<<
{
   RN_Pin *p = rn_graph_get_pin(data, pin_id);
   return (p->direction == dir);
} // >>>

static RN_Id rn_pin_get_link(RN_GraphData *data, RN_Id pin_id) // <<<
{
   for (int i = 0; i < data->pin_count; i++)
   {
      RN_Pin *p = &data->pins[i];
      if ((p->id == pin_id) && (p->link_id != RN_NO_ID))
      {
         return p->link_id;
      }
   }
   return RN_NO_ID;
} // >>>

static RN_Id rn_node_at_pos(RN_GraphData *data, Vector2 pos) // <<<
{
   RN_Node *n;

   // iterate back to front so later nodes are "on top"
   for (int i = data->node_count - 1; i >= 0; i--)
   {
      n = &data->nodes[i];

      if ((pos.x >= n->x) && (pos.x <= (n->x + n->width)) && (pos.y >= n->y) && (pos.y <= (n->y + n->height)))
      {
         return n->id;
      }
   }
   return RN_NO_ID;
} // >>>

static RN_Id rn_pin_at_pos(RN_GraphData *data, Vector2 pos, float radius) // <<<
{
   Vector2 wpos;
   RN_Pin *p;
   float   dx;
   float   dy;
   float   r2 = radius * radius;

   for (int i = 0; i < data->pin_count; i++)
   {
      p    = &data->pins[i];
      wpos = rn_pin_calc_world_pos(data, p);
      dx   = pos.x - wpos.x;
      dy   = pos.y - wpos.y;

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

static void rn_view_clear_selection(RN_GraphView *view) // <<<
{
   // We don't free the memory here to avoid constant malloc/free usage.
   // We can rely on rn_ui_free to clean up the actual pointer later.
   view->selection_count = 0;
} // >>>

static bool rn_view_node_is_selected(RN_GraphView *view, RN_Id id)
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
}

static Vector2 rn_view_screen_to_world(RN_GraphView *view, Vector2 screen_pos) // <<<
{
   // Convert Screen (Mouse) coordinates to World (Graph) coordinates
   return Vector2Scale(Vector2Subtract(screen_pos, view->pan), 1.0f / view->zoom);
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

static void rn_ui_update_idle(RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data) // <<<
{
   Vector2 m_screen = GetMousePosition();
   Vector2 m        = rn_view_screen_to_world(view, m_screen);
   ui->pin_hovered  = rn_pin_at_pos(data, m, 6.0f);
   ui->node_hovered = (ui->pin_hovered == RN_NO_ID) ? rn_node_at_pos(data, m) : RN_NO_ID;
   ui->mouse_wheel  = GetMouseWheelMove();

   if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
   {
      if (ui->pin_hovered != RN_NO_ID)
      {
         if (rn_pin_has_link(data, ui->pin_hovered) && rn_pin_has_direction(data, ui->pin_hovered, RN_PIN_INPUT))
         {
            ui->state = RN_UI_UNLINK;
         }
         else if (!rn_pin_has_link(data, ui->pin_hovered) && rn_pin_has_direction(data, ui->pin_hovered, RN_PIN_OUTPUT))
         {
            ui->state = RN_UI_LINK;
         }

         ui->pin_clicked = ui->pin_hovered;
      }
      else if (ui->node_hovered != RN_NO_ID)
      {
         rn_view_select_node(view, ui->node_hovered, (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)));
         ui->state          = RN_UI_MOVE;
         ui->mouse_prev_pos = m_screen;
      }
      else
      {
         rn_view_clear_selection(view);
         ui->state          = RN_UI_PAN;
         ui->mouse_prev_pos = m_screen;
      }
   }
   else if (ui->mouse_wheel != 0)
   {
      ui->state = RN_UI_ZOOM;
   }
} // >>>

static void rn_ui_update_move(RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data) // <<<
{
   Vector2 m     = GetMousePosition();
   Vector2 delta = Vector2Subtract(m, ui->mouse_prev_pos);

   rn_graph_move_selected_nodes(data, view, delta);

   ui->mouse_prev_pos = m;

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      ui->state = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_link(RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data) // <<<
{
   Vector2 m = rn_view_screen_to_world(view, GetMousePosition());

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      RN_Id target_pin = rn_pin_at_pos(data, m, 6.0f);

      if (target_pin != RN_NO_ID)
      {
         rn_graph_add_link(data, ui->pin_clicked, target_pin);
      }

      ui->pin_clicked = RN_NO_ID;
      ui->state       = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_unlink(RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data) // <<<
{
   Vector2 m = rn_view_screen_to_world(view, GetMousePosition());

   if (ui->pin_fixed == RN_NO_ID)
   {
      RN_Id link_id     = rn_pin_get_link(data, ui->pin_clicked);
      RN_Link *link     = rn_graph_get_link(data, link_id);
      ui->link_floating = link_id;
      ui->pin_fixed     = link->from_pin;
   }

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      RN_Id release_target = rn_pin_at_pos(data, m, 6.0f); // releasing at background or in_pin
      RN_Id link_id        = rn_pin_get_link(data, ui->pin_clicked);

      if (release_target == RN_NO_ID)
      {
         rn_graph_remove_link(data, link_id);
      }
      else
      {
         rn_graph_update_link(data, link_id, release_target);
      }

      ui->pin_clicked   = RN_NO_ID;
      ui->pin_fixed     = RN_NO_ID;
      ui->link_floating = RN_NO_ID;
      ui->state         = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_pan(RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data) // <<<
{
   Vector2 m = GetMousePosition();
   Vector2 delta = Vector2Subtract(m, ui->mouse_prev_pos);

   // Update the camera/pan
   view->pan = Vector2Add(view->pan, delta);

   ui->mouse_prev_pos = m;

   if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
   {
      ui->state = RN_UI_IDLE;
   }
} // >>>

static void rn_ui_update_zoom(RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data) // <<<
{
   // Get where the mouse is in the world BEFORE zoom
   Vector2 mouse_world = rn_view_screen_to_world(view, GetMousePosition());

   // Apply zoom
   view->zoom += ui->mouse_wheel * 0.1f;
   view->zoom  = Clamp(view->zoom, 0.4f, 4.0f);

   // Adjust Pan so the point under mouse remains stationary
   // New Offset = MouseScreen - (MouseWorld * NewZoom)
   Vector2 mouse_screen = GetMousePosition();
   view->pan            = Vector2Subtract(mouse_screen, Vector2Scale(mouse_world, view->zoom));

   ui->mouse_wheel = 0.0f;
   ui->state       = RN_UI_IDLE;
} // >>>
// >>>

// public functions <<<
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
   free(data->nodes);
   free(data->pins);
   free(data->links);
   free(data);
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

void rn_view_free(RN_GraphView *view) // <<<
{
   if (!view)
   {
      return;
   }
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
            st->node_radius              = 10.0f;
            st->node_border_thickness    = 1.5f;
            st->node_highlight_thickness = 2.0f;
            st->pin_radius               = 5.0f;
            st->link_thickness           = 2.0f;

            // colors
            st->world_bg                 = RN_GRAY1;
            st->node_bg                  = RN_GRAY2;
            st->node_border              = RN_GRAY4;
            st->node_highlight           = RN_HONEY;
            st->node_title_bg            = RN_ROYAL;
            st->node_title_fg            = RN_GRAY8;
            st->pin_in                   = RN_AZURE;
            st->pin_out                  = ORANGE;
            st->link_connected           = RN_GRAY8;
            st->link_connecting          = RN_HONEY;

            // typography
            st->font_size                = 14;
            st->font_spacing             = 1;

            break;
         }

      case RN_THEME_LIGHT_DARK:
         {
            // geometry
            st->node_radius              = 10.0f;
            st->node_border_thickness    = 1.5f;
            st->node_highlight_thickness = 2.0f;
            st->pin_radius               = 5.0f;
            st->link_thickness           = 2.0f;

            // colors
            st->world_bg                 = RN_GRAY9;
            st->node_bg                  = RN_GRAY3;
            st->node_border              = RN_BLACK;
            st->node_highlight           = RN_HONEY;
            st->node_title_bg            = MAROON;
            st->node_title_fg            = RN_GRAY8;
            st->pin_in                   = RN_AZURE;
            st->pin_out                  = ORANGE;
            st->link_connected           = RN_GRAY3;
            st->link_connecting          = RN_HONEY;

            // typography
            st->font_size                = 14;
            st->font_spacing             = 1;

            break;
         }

      case RN_THEME_DARK_LIGHT:
         {
            // geometry
            st->node_radius              = 10.0f;
            st->node_border_thickness    = 1.5f;
            st->node_highlight_thickness = 2.0f;
            st->pin_radius               = 5.0f;
            st->link_thickness           = 2.0f;

            // colors
            st->world_bg                 = RN_GRAY2;
            st->node_bg                  = RN_GRAY8;
            st->node_border              = RN_BLACK;
            st->node_highlight           = RN_HONEY;
            st->node_title_bg            = MAROON;
            st->node_title_fg            = RN_GRAY2;
            st->pin_in                   = RN_AZURE;
            st->pin_out                  = ORANGE;
            st->link_connected           = RN_GRAY8;
            st->link_connecting          = RN_HONEY;

            // typography
            st->font_size                = 14;
            st->font_spacing             = 1;

            break;
         }

      case RN_THEME_LIGHT_LIGHT:
         {
            // geometry
            st->node_radius              = 10.0f;
            st->node_border_thickness    = 1.5f;
            st->node_highlight_thickness = 2.0f;
            st->pin_radius               = 5.0f;
            st->link_thickness           = 2.0f;

            // colors
            st->world_bg                 = RN_GRAY9;
            st->node_bg                  = RN_GRAY8;
            st->node_border              = RN_BLACK;
            st->node_highlight           = RN_HONEY;
            st->node_title_bg            = MAROON;
            st->node_title_fg            = RN_GRAY5;
            st->pin_in                   = RN_AZURE;
            st->pin_out                  = ORANGE;
            st->link_connected           = RN_GRAY7;
            st->link_connecting          = RN_HONEY;

            // typography
            st->font_size                = 14;
            st->font_spacing             = 1;

            break;
         }
   }

   st->font = LoadFontEx("assets/fonts/dejavu-sans/DejaVuSans.ttf", 32, NULL, 0);
   if (st->font.texture.id == 0)
   {
      TraceLog(LOG_ERROR, "Failed to load font");
   }
   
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
   n->id     = rn_next_id(data);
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
   data->pins = realloc(data->pins, sizeof(RN_Pin) * (data->pin_count + 1));

   RN_Pin *p = &data->pins[data->pin_count++];

   RN_Node *n = rn_graph_get_node(data, node_id);

   memset(p, 0, sizeof(*p));
   p->id        = rn_next_id(data);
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

RN_Id rn_graph_add_link(RN_GraphData *data, RN_Id from_pin_id, RN_Id to_pin_id) // <<<
{
   if (!rn_graph_can_link(data, from_pin_id, to_pin_id))
   {
      return RN_NO_ID;
   }

   return rn_graph_link_pins(data, from_pin_id, to_pin_id);
} // >>>

void rn_graph_draw(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   for (int i = 0; i < data->link_count; i++)
   {
      rn_link_draw(draw, data, &data->links[i]);
   }

   for (int i = 0; i < data->node_count; i++)
   {
      rn_node_draw(draw, data, &data->nodes[i]);
      rn_node_draw_pins(draw, data, &data->nodes[i]);
   }
} // >>>

void rn_view_draw(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   // TODO: will I need this again?
} // >>>

void rn_ui_draw(RN_DrawContext *draw, RN_GraphData *data) // <<<
{
   // Draw the connection line while dragging
   if (draw->ui->state == RN_UI_LINK && draw->ui->pin_clicked != RN_NO_ID)
   {
      RN_Pin *p = rn_graph_get_pin(data, draw->ui->pin_clicked);
      if (p)
      {
         Vector2 start = rn_pin_calc_world_pos(data, p);
         Vector2 end   = rn_view_screen_to_world(draw->view, GetMousePosition());

         DrawLineBezier(start, end, draw->style->link_thickness, draw->style->link_connecting);
      }
   }
   else if (draw->ui->state == RN_UI_UNLINK && draw->ui->pin_fixed != RN_NO_ID)
   {
      RN_Pin *p = rn_graph_get_pin(data, draw->ui->pin_fixed);
      if (p)
      {
         Vector2 start = rn_pin_calc_world_pos(data, p);
         Vector2 end   = rn_view_screen_to_world(draw->view, GetMousePosition());

         DrawLineBezier(start, end, draw->style->link_thickness, draw->style->link_connecting);
      }
   }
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

void rn_ui_update(RN_UIContext *ui, RN_GraphView *view, RN_GraphData *data) // <<<
{
    switch (ui->state)
    {
       case RN_UI_IDLE:    rn_ui_update_idle(ui, view, data);    break;
       case RN_UI_MOVE:    rn_ui_update_move(ui, view, data);    break;
       case RN_UI_LINK:    rn_ui_update_link(ui, view, data);    break;
       case RN_UI_UNLINK:  rn_ui_update_unlink(ui, view, data);  break;
       case RN_UI_ZOOM:    rn_ui_update_zoom(ui, view, data);    break;
       case RN_UI_PAN:     rn_ui_update_pan(ui, view, data);     break;
    }
} // >>>
// >>>

// vim: fdm=marker fmr=<<<,>>>
