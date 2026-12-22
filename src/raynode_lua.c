// Lua module, local rn = require "raynode"
//
// rn.add_pin_type("mask", "pink")       own pin type, color is optional
// rn.add_type { ... }                   node type, see below
// rn.run { ... }                        opens the window, returns when it is closed
// rn.execute { "ls", "-l" }             only in actions, starts a program and returns its output, the window stays usable
// rn.get_command_text { "ls", "-l" }    the same command as text with quotes, to show it
//
// The node types are described with tables. They are checked in add_type with a pool that is only there for this,
// so that a mistake is reported with the line in the script. rn.run creates them again in the pool of the window.
//
// Every action runs in its own coroutine. rn.execute pauses it, and rn_lua_execute_done continues it when the program
// is finished.

#include "raynode.h"
#include "raynode_app.h"
#include "raynode_command.h"

#include <lua.h>
#include <lauxlib.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// structs <<<
typedef enum
{
   RN_LUA_KIND_INPUT,
   RN_LUA_KIND_OUTPUT,
   RN_LUA_KIND_NUMBER,
   RN_LUA_KIND_BOOL,
   RN_LUA_KIND_SELECT,
   RN_LUA_KIND_TEXT,
   RN_LUA_KIND_DISPLAY,
   RN_LUA_KIND_COUNT
} RN_LuaKind;

typedef struct
{
   RN_LuaKind   kind;
   const char  *name;
   RN_PinType   pin_type;   // RN_LUA_KIND_INPUT and RN_LUA_KIND_OUTPUT
   bool         is_whole;   // RN_LUA_KIND_NUMBER, is an integer in Lua
   const char **options;    // RN_LUA_KIND_SELECT
   int          option_count;
   bool         is_image;   // RN_LUA_KIND_DISPLAY
} RN_LuaItem;

// userdata of a node type, all strings belong to the description of the type
typedef struct
{
   const char *label;
   int         action;      // index in the table of kept values, 0 if there is none
   int         preview;
   const char *preview_name;
   int         meta;        // metatable for the table that the action gets
   int         item_count;
   RN_LuaItem  items[];
} RN_LuaType;

// value in a link
typedef struct
{
   int ref;
} RN_LuaValue;

// action that waits for a program
typedef struct
{
   lua_State *thread;
   int        ref;          // keeps the thread alive
} RN_LuaJob;

typedef struct
{
   lua_State *L;            // the one that called rn.run
   lua_State *thread;       // action that is called at the moment, NULL in a preview
   bool       can_execute;  // false if this action already started a program or if the node has outputs
   RN_Pool   *check_pool;   // only to find mistakes in descriptions
   int        example;      // stack index of the table that was passed to rn.run
   bool       is_running;
   char       error[1024];  // mistake while the window was opened
} RN_LuaState;
// >>>

// variables <<<
static RN_LuaState  rn_lua;                // raylib has only one window, so one state is enough
static const char   rn_lua_types_key = 0;  // the address is the key in the registry, list with all descriptions
static const char   rn_lua_kept_key  = 0;  // list with everything that must not be removed by the garbage collector

static const char   rn_lua_execute_key = 0; // tells that an action was paused by rn.execute

static const char *rn_lua_kinds[]  = {"input", "output", "number", "bool", "select", "text", "display", NULL}; // same order as RN_LuaKind
static const char *rn_lua_colors[] = {"default", "gray", "red", "orange", "yellow", "green", "teal", "blue", "purple", "pink", NULL}; // same order as RN_Color
// >>>

// private prototypes <<<
static int          rn_lua_keep(lua_State *L);
static void         rn_lua_push_kept(lua_State *L, int index);
static void         rn_lua_push_copy(lua_State *L, int index, int depth);
static void         rn_lua_check_keys(lua_State *L, int index, const char *where, const char *keys);
static const char * rn_lua_get_text(lua_State *L, int index, const char *where, const char *key, const char *value);
static float        rn_lua_get_number(lua_State *L, int index, const char *where, const char *key, float value);
static RN_Color     rn_lua_get_color(lua_State *L, int index, const char *where, const char *key);

static void         rn_lua_new_item(lua_State *L, RN_Pool *pool, RN_Id type_id, RN_LuaType *type, int index);
static void         rn_lua_new_type(lua_State *L, RN_Pool *pool, int index);
static void         rn_lua_new_example(lua_State *L, RN_GraphData *gd, RN_Pool *pool, int index);

static int          rn_lua_check_name(lua_State *L);
static void         rn_lua_push_node(lua_State *L, RN_Run *run, RN_LuaType *type);
static bool         rn_lua_check_result(lua_State *L, RN_Run *run, int status);
static bool         rn_lua_set_display(lua_State *L, RN_Run *run, RN_LuaItem *item);
static bool         rn_lua_set_result(lua_State *L, RN_Run *run, RN_LuaType *type);
static bool         rn_lua_set_results(lua_State *L, RN_Run *run, RN_LuaType *type);
static bool         rn_lua_start_program(lua_State *thread, int ref, RN_Run *run);
static bool         rn_lua_continue(lua_State *thread, int ref, RN_Run *run, int arg_count);
static bool         rn_lua_execute_done(RN_Run *run, const RN_CommandResult *result, void *userdata);
static void         rn_lua_check_args(lua_State *L, int index);
static CMD_Args *   rn_lua_new_args(lua_State *L, int index);
static int          rn_lua_execute_continue(lua_State *L, int status, lua_KContext context);
static void         rn_lua_free_value(void *value);
static bool         rn_lua_action(RN_Run *run);
static bool         rn_lua_preview(RN_Run *run);
// >>>

// helper <<<
static int rn_lua_keep(lua_State *L) // <<<
{
   // takes the value from the stack
   lua_rawgetp(L, LUA_REGISTRYINDEX, &rn_lua_kept_key);
   lua_insert(L, -2);
   int index = (int)lua_rawlen(L, -2) + 1;
   lua_rawseti(L, -2, index);
   lua_pop(L, 1);
   return index;
} // >>>

static void rn_lua_push_kept(lua_State *L, int index) // <<<
{
   lua_rawgetp(L, LUA_REGISTRYINDEX, &rn_lua_kept_key);
   lua_rawgeti(L, -1, index);
   lua_remove(L, -2);
} // >>>

static void rn_lua_push_copy(lua_State *L, int index, int depth) // <<<
{
   // a description can't change anymore after it was added, so its tables are copied
   index = lua_absindex(L, index);
   if (!lua_istable(L, index))
   {
      lua_pushvalue(L, index);
      return;
   }

   if (depth > 8) luaL_error(L, "the description contains too many tables inside of each other");
   luaL_checkstack(L, 8, NULL);
   lua_newtable(L);
   lua_pushnil(L);
   while (lua_next(L, index) != 0)
   {
      lua_pushvalue(L, -2);
      rn_lua_push_copy(L, -2, depth + 1);
      lua_rawset(L, -5);
      lua_pop(L, 1);
   }
} // >>>

static void rn_lua_check_keys(lua_State *L, int index, const char *where, const char *keys) // <<<
{
   // finds typing mistakes, keys is like " name label "
   index = lua_absindex(L, index);
   lua_pushnil(L);
   while (lua_next(L, index) != 0)
   {
      if (lua_type(L, -2) == LUA_TSTRING)
      {
         const char *key = lua_tostring(L, -2);
         if (!strstr(keys, lua_pushfstring(L, " %s ", key))) luaL_error(L, "%s: unknown field '%s'", where, key);
         lua_pop(L, 1);
      }
      lua_pop(L, 1);
   }
} // >>>

static const char * rn_lua_get_text(lua_State *L, int index, const char *where, const char *key, const char *value) // <<<
{
   // the text stays valid because it belongs to the table, without a default value it is required
   int type = lua_getfield(L, index, key);
   if ((type == LUA_TNIL) && !value) luaL_error(L, "%s: '%s' is missing", where, key);
   if (type != LUA_TNIL)
   {
      if (type != LUA_TSTRING) luaL_error(L, "%s: '%s' has to be a string, not %s", where, key, luaL_typename(L, -1));
      value = lua_tostring(L, -1);
   }
   lua_pop(L, 1);
   return value;
} // >>>

static float rn_lua_get_number(lua_State *L, int index, const char *where, const char *key, float value) // <<<
{
   int type = lua_getfield(L, index, key);
   if (type != LUA_TNIL)
   {
      if (type != LUA_TNUMBER) luaL_error(L, "%s: '%s' has to be a number, not %s", where, key, luaL_typename(L, -1));
      value = (float)lua_tonumber(L, -1);
   }
   lua_pop(L, 1);
   return value;
} // >>>

static RN_Color rn_lua_get_color(lua_State *L, int index, const char *where, const char *key) // <<<
{
   const char *name = rn_lua_get_text(L, index, where, key, "default");
   for (int i = 0; rn_lua_colors[i]; i++)
   {
      if (strcmp(rn_lua_colors[i], name) == 0) return (RN_Color)i;
   }
   luaL_error(L, "%s: unknown color '%s'", where, name);
   return RN_COLOR_DEFAULT;
} // >>>
// >>>

// descriptions <<<
static void rn_lua_new_item(lua_State *L, RN_Pool *pool, RN_Id type_id, RN_LuaType *type, int index) // <<<
{
   static const char *keys[] = {" input type ", " output type ", " number default min max step ", " bool default ", " select items default ", " text default ", " display type width rows preview "};

   RN_LuaItem *item = &type->items[type->item_count];
   index            = lua_absindex(L, index);
   item->kind       = RN_LUA_KIND_COUNT;

   for (int i = 0; i < RN_LUA_KIND_COUNT; i++)
   {
      if (lua_getfield(L, index, rn_lua_kinds[i]) != LUA_TNIL) item->kind = (RN_LuaKind)i;
      lua_pop(L, 1);
      if (item->kind != RN_LUA_KIND_COUNT) break;
   }
   if (item->kind == RN_LUA_KIND_COUNT)
   {
      luaL_error(L, "%s: row %d needs one of input, output, number, bool, select, text, display", type->label, type->item_count + 1);
   }

   const char *kind  = rn_lua_kinds[item->kind];
   item->name        = rn_lua_get_text(L, index, type->label, kind, NULL);
   const char *where = lua_pushfstring(L, "%s, %s", type->label, item->name);
   rn_lua_check_keys(L, index, where, keys[item->kind]);

   // what the action gets is in one table, and what it returns in another one
   bool is_result = (item->kind == RN_LUA_KIND_OUTPUT) || (item->kind == RN_LUA_KIND_DISPLAY);
   for (int i = 0; i < type->item_count; i++)
   {
      RN_LuaItem *other = &type->items[i];
      if ((is_result == ((other->kind == RN_LUA_KIND_OUTPUT) || (other->kind == RN_LUA_KIND_DISPLAY))) && (strcmp(other->name, item->name) == 0))
      {
         luaL_error(L, "%s: the name is used twice", where);
      }
   }

   bool is_ok = false;
   switch (item->kind)
   {
      case RN_LUA_KIND_INPUT:
      case RN_LUA_KIND_OUTPUT:
      {
         const char *name = rn_lua_get_text(L, index, where, "type", "any");
         item->pin_type   = rn_pool_get_pin_type(pool, name);
         if (item->pin_type == RN_PIN_UNKNOWN) luaL_error(L, "%s: unknown pin type '%s', see add_pin_type", where, name);
         is_ok = rn_type_add_pin(pool, type_id, item->name, (item->kind == RN_LUA_KIND_INPUT) ? RN_PIN_DIR_INPUT : RN_PIN_DIR_OUTPUT, item->pin_type);
         break;
      }

      case RN_LUA_KIND_NUMBER:
      {
         float min   = rn_lua_get_number(L, index, where, "min",  0.0f);
         float max   = rn_lua_get_number(L, index, where, "max",  fmaxf(min, 100.0f));
         float step  = rn_lua_get_number(L, index, where, "step", 1.0f);
         float value = rn_lua_get_number(L, index, where, "default", fminf(fmaxf(0.0f, min), max));
         if (!(min <= max))                      luaL_error(L, "%s: 'min' is larger than 'max'", where);
         if (!(step > 0.0f))                     luaL_error(L, "%s: 'step' has to be larger than 0", where);
         if (!((value >= min) && (value <= max))) luaL_error(L, "%s: 'default' is not between 'min' and 'max'", where);
         item->is_whole = (step == floorf(step)) && (value == floorf(value));
         is_ok          = rn_type_add_param_number(pool, type_id, item->name, value, min, max, step);
         break;
      }

      case RN_LUA_KIND_BOOL:
      {
         int value_type = lua_getfield(L, index, "default");
         if ((value_type != LUA_TNIL) && (value_type != LUA_TBOOLEAN)) luaL_error(L, "%s: 'default' has to be true or false", where);
         is_ok = rn_type_add_param_bool(pool, type_id, item->name, lua_toboolean(L, -1));
         lua_pop(L, 1);
         break;
      }

      case RN_LUA_KIND_SELECT:
      {
         if (lua_getfield(L, index, "items") != LUA_TTABLE) luaL_error(L, "%s: 'items' has to be a list of strings", where);
         item->option_count = (int)lua_rawlen(L, -1);
         if (item->option_count == 0) luaL_error(L, "%s: 'items' is empty", where);

         item->options = lua_newuserdatauv(L, sizeof(char *) * item->option_count, 0);
         (void)rn_lua_keep(L);

         const char *text  = rn_lua_get_text(L, index, where, "default", "");
         int         value = (text[0] == 0) ? 0 : -1;
         for (int i = 0; i < item->option_count; i++)
         {
            if (lua_rawgeti(L, -1, i + 1) != LUA_TSTRING) luaL_error(L, "%s: 'items' has to be a list of strings", where);
            item->options[i] = lua_tostring(L, -1);
            if (strcmp(item->options[i], text) == 0) value = i;
            lua_pop(L, 1);
         }
         if (value < 0) luaL_error(L, "%s: the default '%s' is not one of the items", where, text);
         is_ok = rn_type_add_param_select(pool, type_id, item->name, item->options, item->option_count, value);
         lua_pop(L, 1);
         break;
      }

      case RN_LUA_KIND_TEXT:
         is_ok = rn_type_add_param_text(pool, type_id, item->name, rn_lua_get_text(L, index, where, "default", ""));
         break;

      default:
      {
         float width = rn_lua_get_number(L, index, where, "width", 140.0f);
         float rows  = rn_lua_get_number(L, index, where, "rows",  1.0f);
         if (!((width >= 1.0f) && (width <= 10000.0f))) luaL_error(L, "%s: 'width' has to be between 1 and 10000", where);
         if (!((rows  >= 1.0f) && (rows  <= 1000.0f)))  luaL_error(L, "%s: 'rows' has to be between 1 and 1000", where);

         const char *name = rn_lua_get_text(L, index, where, "type", "text");
         item->is_image   = (strcmp(name, "image") == 0);
         if (!item->is_image && (strcmp(name, "text") != 0)) luaL_error(L, "%s: 'type' has to be text or image", where);
         is_ok = item->is_image ? rn_type_add_display_image(pool, type_id, item->name, width, (int)rows)
                                : rn_type_add_display_text (pool, type_id, item->name, width, (int)rows);

         int preview_type = lua_getfield(L, index, "preview");
         if (preview_type == LUA_TNIL)
         {
            lua_pop(L, 1);
            break;
         }
         if (preview_type != LUA_TFUNCTION) luaL_error(L, "%s: 'preview' has to be a function, not %s", where, luaL_typename(L, -1));
         if (type->preview != 0)            luaL_error(L, "%s: only one display can have a preview", where);
         type->preview      = rn_lua_keep(L);
         type->preview_name = item->name;
         break;
      }
   }

   if (!is_ok) luaL_error(L, "%s: can't be added", where);
   type->item_count++;
   lua_pop(L, 1); // where
} // >>>

static void rn_lua_new_type(lua_State *L, RN_Pool *pool, int index) // <<<
{
   index = lua_absindex(L, index);

   // a pin type is only a list with the name and the color
   if (lua_getfield(L, index, "pin_type") != LUA_TNIL)
   {
      (void)rn_pool_add_pin_type(pool, lua_tostring(L, -1), rn_lua_get_color(L, index, "add_pin_type", "color"));
      rn_pool_set_free_value(pool, rn_pool_get_pin_type(pool, lua_tostring(L, -1)), rn_lua_free_value);
      lua_pop(L, 1);
      return;
   }
   lua_pop(L, 1);

   const char *name  = rn_lua_get_text(L, index, "add_type", "name", NULL);
   const char *label = rn_lua_get_text(L, index, name, "label", name);
   rn_lua_check_keys(L, index, name, " name label category color action ");

   RN_Color    color      = rn_lua_get_color(L, index, name, "color");
   const char *category   = rn_lua_get_text(L, index, name, "category", "Other");
   int         item_count = (int)lua_rawlen(L, index);
   size_t      size       = sizeof(RN_LuaType) + (sizeof(RN_LuaItem) * item_count);
   RN_LuaType *type       = lua_newuserdatauv(L, size, 0);
   memset(type, 0, size);
   type->label = name;
   (void)rn_lua_keep(L);

   int action_type = lua_getfield(L, index, "action");
   if ((action_type != LUA_TNIL) && (action_type != LUA_TFUNCTION)) luaL_error(L, "%s: 'action' has to be a function, not %s", name, luaL_typename(L, -1));
   if (action_type == LUA_TFUNCTION) type->action = rn_lua_keep(L); else lua_pop(L, 1);

   RN_Id type_id = rn_pool_add_type(pool, name, label, category);
   if (type_id == RN_NO_ID) luaL_error(L, "%s: there is already a type with this name", name);
   (void)rn_type_set_color(pool, type_id, color);

   for (int i = 0; i < item_count; i++)
   {
      if (lua_rawgeti(L, index, i + 1) != LUA_TTABLE) luaL_error(L, "%s: row %d has to be a table", name, i + 1);
      rn_lua_new_item(L, pool, type_id, type, -1);
      lua_pop(L, 1);
   }

   // the names are known to the metatable, so that the action can't use a wrong one
   lua_createtable(L, 0, 1);
   lua_newtable(L);
   for (int i = 0; i < type->item_count; i++)
   {
      if ((type->items[i].kind == RN_LUA_KIND_OUTPUT) || (type->items[i].kind == RN_LUA_KIND_DISPLAY)) continue;
      lua_pushboolean(L, true);
      lua_setfield(L, -2, type->items[i].name);
   }
   lua_pushcclosure(L, rn_lua_check_name, 1);
   lua_setfield(L, -2, "__index");
   type->meta = rn_lua_keep(L);

   if (type->action != 0)  (void)rn_type_set_action (pool, type_id, rn_lua_action, type);
   else                    (void)rn_type_set_action (pool, type_id, NULL, type); // the preview needs the userdata, too
   if (type->preview != 0) (void)rn_type_set_preview(pool, type_id, type->preview_name, rn_lua_preview);
} // >>>

static void rn_lua_new_example(lua_State *L, RN_GraphData *gd, RN_Pool *pool, int index) // <<<
{
   // nodes = { {"id", "Type", x, y, {Param = value}}, ... }, links = { {"id", "Output", "id", "Input"}, ... }
   index = lua_absindex(L, index);
   int top = lua_gettop(L);

   if (lua_getfield(L, index, "nodes") == LUA_TNIL)
   {
      lua_settop(L, top);
      return;
   }
   luaL_argexpected(L, lua_istable(L, -1), 1, "a table for 'nodes'");
   int nodes = lua_gettop(L);
   lua_newtable(L); // id -> node id of raynode
   int ids = lua_gettop(L);

   for (int i = 1; i <= (int)lua_rawlen(L, nodes); i++)
   {
      if (lua_rawgeti(L, nodes, i) != LUA_TTABLE) luaL_error(L, "node %d has to be a table", i);
      int node = lua_gettop(L);
      lua_rawgeti(L, node, 1);
      lua_rawgeti(L, node, 2);
      lua_rawgeti(L, node, 3);
      lua_rawgeti(L, node, 4);
      if ((lua_type(L, node + 1) != LUA_TSTRING) || (lua_type(L, node + 2) != LUA_TSTRING) || (lua_type(L, node + 3) != LUA_TNUMBER) || (lua_type(L, node + 4) != LUA_TNUMBER))
      {
         luaL_error(L, "node %d has to be {\"id\", \"Type\", x, y}", i);
      }

      const char *id   = lua_tostring(L, node + 1);
      const char *type = lua_tostring(L, node + 2);
      if (lua_getfield(L, ids, id) != LUA_TNIL) luaL_error(L, "node '%s' exists twice", id);

      RN_Id node_id = rn_graph_add_node_from_type(gd, pool, rn_pool_get_type_id(pool, type));
      if (node_id == RN_NO_ID) luaL_error(L, "node '%s': unknown type '%s'", id, type);
      rn_node_set_pos(gd, node_id, (Vector2){(float)lua_tonumber(L, node + 3), (float)lua_tonumber(L, node + 4)});
      lua_pushinteger(L, node_id);
      lua_setfield(L, ids, id);

      // values of the params
      if (lua_rawgeti(L, node, 5) == LUA_TTABLE)
      {
         int values = lua_gettop(L);
         lua_pushnil(L);
         while (lua_next(L, values) != 0)
         {
            const char *name     = (lua_type(L, -2) == LUA_TSTRING) ? lua_tostring(L, -2) : "?";
            RN_Id       param_id = rn_node_get_param_id(gd, node_id, name);
            bool        is_ok    = false;
            for (int j = 0; (param_id != RN_NO_ID) && (j < gd->param_count); j++)
            {
               RN_Param *param = &gd->params[j];
               if (param->id != param_id) continue;

               if ((param->type == RN_PARAM_NUMBER) && (lua_type(L, -1) == LUA_TNUMBER))  { rn_param_set_number(gd, param_id, (float)lua_tonumber(L, -1)); is_ok = true; }
               if ((param->type == RN_PARAM_BOOL)   && (lua_type(L, -1) == LUA_TBOOLEAN)) { rn_param_set_bool  (gd, param_id, lua_toboolean(L, -1));       is_ok = true; }
               if ((param->type == RN_PARAM_TEXT)   && (lua_type(L, -1) == LUA_TSTRING))  { rn_param_set_text  (gd, param_id, lua_tostring(L, -1));        is_ok = true; }
               for (int k = 0; (param->type == RN_PARAM_SELECT) && (lua_type(L, -1) == LUA_TSTRING) && (k < param->item_count); k++)
               {
                  if (strcmp(param->items[k], lua_tostring(L, -1)) == 0) { rn_param_set_select(gd, param_id, k); is_ok = true; }
               }
               break;
            }
            if (!is_ok) luaL_error(L, "node '%s': there is no parameter '%s', or the value doesn't fit", id, name);
            lua_pop(L, 1);
         }
      }
      else if (!lua_isnil(L, -1)) luaL_error(L, "node '%s': the values have to be a table", id);
      lua_settop(L, ids);
   }

   int links_type = lua_getfield(L, index, "links");
   if ((links_type != LUA_TNIL) && (links_type != LUA_TTABLE)) luaL_error(L, "'links' has to be a table");
   int links = lua_gettop(L);
   for (int i = 1; (links_type == LUA_TTABLE) && (i <= (int)lua_rawlen(L, links)); i++)
   {
      if (lua_rawgeti(L, links, i) != LUA_TTABLE) luaL_error(L, "link %d has to be a table", i);
      int link = lua_gettop(L);
      for (int j = 1; j <= 4; j++)
      {
         if (lua_rawgeti(L, link, j) != LUA_TSTRING) luaL_error(L, "link %d has to be {\"id\", \"Output\", \"id\", \"Input\"}", i);
      }

      const char *from   = lua_tostring(L, link + 1);
      const char *output = lua_tostring(L, link + 2);
      const char *to     = lua_tostring(L, link + 3);
      const char *input  = lua_tostring(L, link + 4);
      if (lua_getfield(L, ids, from) == LUA_TNIL) luaL_error(L, "link %d: there is no node '%s'", i, from);
      if (lua_getfield(L, ids, to)   == LUA_TNIL) luaL_error(L, "link %d: there is no node '%s'", i, to);

      RN_Id from_pin = rn_node_get_pin_id(gd, (RN_Id)lua_tointeger(L, -2), output, RN_PIN_DIR_OUTPUT);
      RN_Id to_pin   = rn_node_get_pin_id(gd, (RN_Id)lua_tointeger(L, -1), input,  RN_PIN_DIR_INPUT);
      if (from_pin == RN_NO_ID) luaL_error(L, "link %d: '%s' has no output '%s'", i, from, output);
      if (to_pin   == RN_NO_ID) luaL_error(L, "link %d: '%s' has no input '%s'",  i, to,   input);
      if (rn_graph_add_link(gd, from_pin, to_pin) == RN_NO_ID) luaL_error(L, "link %d: '%s' can't be linked to '%s'", i, output, input);
      lua_settop(L, links);
   }
   lua_settop(L, top);
} // >>>
// >>>

// run <<<
static int rn_lua_check_name(lua_State *L) // <<<
{
   // inputs without a link are also not in the table, these are nil
   lua_pushvalue(L, 2);
   if (lua_rawget(L, lua_upvalueindex(1)) == LUA_TNIL)
   {
      return luaL_error(L, "the node has no input or parameter '%s'", luaL_tolstring(L, 2, NULL));
   }
   lua_pushnil(L);
   return 1;
} // >>>

static void rn_lua_push_node(lua_State *L, RN_Run *run, RN_LuaType *type) // <<<
{
   lua_createtable(L, 0, type->item_count);
   for (int i = 0; i < type->item_count; i++)
   {
      RN_LuaItem *item = &type->items[i];
      switch (item->kind)
      {
         case RN_LUA_KIND_INPUT:
         {
            RN_LuaValue *value = rn_run_get_input(run, item->name);
            if (value) lua_rawgeti(L, LUA_REGISTRYINDEX, value->ref); else lua_pushnil(L);
            break;
         }

         case RN_LUA_KIND_NUMBER:
         {
            float number = rn_run_get_number(run, item->name);
            char  text[32];
            if (item->is_whole && (number == floorf(number)))
            {
               lua_pushinteger(L, (lua_Integer)number);
               break;
            }
            // a float is less precise than a number in Lua, without this 0.1 would be 0.10000000149012
            snprintf(text, sizeof(text), "%.7g", number);
            lua_pushnumber(L, strtod(text, NULL));
            break;
         }

         case RN_LUA_KIND_BOOL:
            lua_pushboolean(L, rn_run_get_bool(run, item->name));
            break;

         case RN_LUA_KIND_SELECT:
         {
            int option = rn_run_get_select(run, item->name);
            if ((option >= 0) && (option < item->option_count)) lua_pushstring(L, item->options[option]); else lua_pushnil(L);
            break;
         }

         case RN_LUA_KIND_TEXT:
            lua_pushstring(L, rn_run_get_text(run, item->name));
            break;

         default:
            continue;
      }
      lua_setfield(L, -2, item->name);
   }

   rn_lua_push_kept(L, type->meta);
   lua_setmetatable(L, -2);
} // >>>

static bool rn_lua_check_result(lua_State *L, RN_Run *run, int status) // <<<
{
   // the last two values are the results, or the last one is the error, nil and a message is also an error
   bool is_error = (status != LUA_OK) || (!lua_toboolean(L, -2) && !lua_isnil(L, -1));
   if (!is_error) return true;

   const char *message = lua_tostring(L, -1);
   return rn_run_set_error(run, message ? message : "Error without a message");
} // >>>

static bool rn_lua_set_display(lua_State *L, RN_Run *run, RN_LuaItem *item) // <<<
{
   // value at -1
   int kind = lua_type(L, -1);

   if (!item->is_image)
   {
      if ((kind != LUA_TSTRING) && (kind != LUA_TNUMBER)) return rn_run_set_error(run, TextFormat("%s has to be a text, not %s", item->name, lua_typename(L, kind)));
      lua_pushvalue(L, -1); // lua_tostring changes a number
      bool is_ok = rn_run_set_text(run, item->name, lua_tostring(L, -1));
      lua_pop(L, 1);
      return is_ok;
   }

   // the content of an image file
   static const struct { const char *start; int size; const char *type; } formats[] =
   {
      {"\x89PNG", 4, ".png"}, {"\xFF\xD8", 2, ".jpg"}, {"GIF8", 4, ".gif"}, {"BM", 2, ".bmp"}, {"qoif", 4, ".qoi"}
   };
   if (kind != LUA_TSTRING) return rn_run_set_error(run, TextFormat("%s has to be the content of an image file, not %s", item->name, lua_typename(L, kind)));

   size_t      size = 0;
   const char *data = lua_tolstring(L, -1, &size);
   for (int i = 0; i < (int)(sizeof(formats) / sizeof(formats[0])); i++)
   {
      if ((size < (size_t)formats[i].size) || (memcmp(data, formats[i].start, formats[i].size) != 0)) continue;

      Image image = LoadImageFromMemory(formats[i].type, (const unsigned char *)data, (int)size);
      if (image.data) return rn_run_set_image(run, item->name, image);
   }
   return rn_run_set_error(run, TextFormat("%s can't be shown, it has to be the content of an image file, best is PNG", item->name));
} // >>>

static bool rn_lua_set_result(lua_State *L, RN_Run *run, RN_LuaType *type) // <<<
{
   // name at -2, value at -1
   const char *name = (lua_type(L, -2) == LUA_TSTRING) ? lua_tostring(L, -2) : "?";
   int         kind = lua_type(L, -1);

   for (int i = 0; i < type->item_count; i++)
   {
      RN_LuaItem *item = &type->items[i];
      if (((item->kind != RN_LUA_KIND_OUTPUT) && (item->kind != RN_LUA_KIND_DISPLAY)) || (strcmp(item->name, name) != 0)) continue;

      if (item->kind == RN_LUA_KIND_DISPLAY) return rn_lua_set_display(L, run, item);

      if ((item->pin_type == RN_PIN_NUMBER) && (kind != LUA_TNUMBER)) return rn_run_set_error(run, TextFormat("%s has to be a number, not %s", name, lua_typename(L, kind)));
      if ((item->pin_type == RN_PIN_TEXT)   && (kind != LUA_TSTRING)) return rn_run_set_error(run, TextFormat("%s has to be a text, not %s",   name, lua_typename(L, kind)));

      RN_LuaValue *value = malloc(sizeof(RN_LuaValue));
      if (!value) return rn_run_set_error(run, "No memory left");
      lua_pushvalue(L, -1);
      value->ref = luaL_ref(L, LUA_REGISTRYINDEX);
      return rn_run_set_output(run, name, value);
   }
   return rn_run_set_error(run, TextFormat("The action returns \"%s\", but there is no output or display with this name", name));
} // >>>

static void rn_lua_free_value(void *value) // <<<
{
   if (!value) return;
   luaL_unref(rn_lua.L, LUA_REGISTRYINDEX, ((RN_LuaValue *)value)->ref);
   free(value);
} // >>>

static bool rn_lua_set_results(lua_State *L, RN_Run *run, RN_LuaType *type) // <<<
{
   // table at -1
   bool is_ok = true;
   if (lua_istable(L, -1))
   {
      int results = lua_gettop(L);
      lua_pushnil(L);
      while (is_ok && (lua_next(L, results) != 0))
      {
         is_ok = rn_lua_set_result(L, run, type);
         lua_pop(L, 1);
      }
      lua_settop(L, results);
   }
   else if (!lua_isnil(L, -1))
   {
      is_ok = rn_run_set_error(run, TextFormat("The action has to return a table, not %s", luaL_typename(L, -1)));
   }
   else
   {
      for (int i = 0; is_ok && (i < type->item_count); i++)
      {
         if (type->items[i].kind == RN_LUA_KIND_OUTPUT) is_ok = rn_run_set_error(run, "The action returns nothing, but the node has an output");
      }
   }
   return is_ok;
} // >>>

static bool rn_lua_start_program(lua_State *thread, int ref, RN_Run *run) // <<<
{
   // the list is the last value of the paused action, the thread is freed when the program is finished
   CMD_Args  *args = rn_lua_new_args(thread, -1);
   RN_LuaJob *job  = malloc(sizeof(RN_LuaJob));
   *job = (RN_LuaJob){ thread, ref };

   const char **texts = malloc(sizeof(char *) * args->arg_count);
   for (int i = 0; i < args->arg_count; i++)
   {
      texts[i] = args->args[i].text;
   }
   bool is_ok = rn_run_start_command(run, texts, args->arg_count, rn_lua_execute_done, job);
   free(texts);
   cmd_args_free(args);
   return is_ok;
} // >>>

static bool rn_lua_continue(lua_State *thread, int ref, RN_Run *run, int arg_count) // <<<
{
   // starts or continues an action, frees the thread when the action is finished
   RN_LuaType *type         = rn_run_get_userdata(run);
   int         result_count = 0;

   lua_State *last = rn_lua.thread;
   rn_lua.thread   = thread;
   int status      = lua_resume(thread, rn_lua.L, arg_count, &result_count);
   rn_lua.thread   = last;

   bool is_ok = false;
   if (status == LUA_YIELD)
   {
      if ((result_count == 2) && (lua_touserdata(thread, -2) == (void *)&rn_lua_execute_key))
      {
         return rn_lua_start_program(thread, ref, run);
      }
      is_ok = rn_run_set_error(run, "The action can't use coroutine.yield");
   }
   else
   {
      // exactly two results
      if (status == LUA_OK) lua_settop(thread, lua_gettop(thread) - result_count + 2);
      is_ok = rn_lua_check_result(thread, run, status);
      if (is_ok)
      {
         lua_pop(thread, 1);
         is_ok = rn_lua_set_results(thread, run, type);
      }
   }

   (void)lua_closethread(thread, rn_lua.L);
   luaL_unref(rn_lua.L, LUA_REGISTRYINDEX, ref);
   return is_ok;
} // >>>

static bool rn_lua_execute_done(RN_Run *run, const RN_CommandResult *result, void *userdata) // <<<
{
   RN_LuaJob job = *(RN_LuaJob *)userdata;
   free(userdata);

   if (result->is_cancelled)
   {
      // the action never continues, but its variables with <close> are closed
      (void)lua_closethread(job.thread, rn_lua.L);
      luaL_unref(rn_lua.L, LUA_REGISTRYINDEX, job.ref);
      return false;
   }

   lua_pop(job.thread, 2); // what rn_lua_execute gave to lua_yieldk
   if (result->is_ok)
   {
      lua_createtable(job.thread, 0, 2);
      lua_pushlstring(job.thread, (const char *)result->output, (size_t)result->size);
      lua_setfield(job.thread, -2, "output");
      lua_pushstring(job.thread, result->error);
      lua_setfield(job.thread, -2, "error");
   }
   else
   {
      // without the line end, it is shown at the node
      size_t size = strlen(result->error);
      while ((size > 0) && strchr(" \t\r\n", result->error[size - 1])) size--;
      if (size > 0) lua_pushlstring(job.thread, result->error, size); else lua_pushliteral(job.thread, "The program failed without a message");
   }

   rn_lua.can_execute = false;
   return rn_lua_continue(job.thread, job.ref, run, 1);
} // >>>

static bool rn_lua_action(RN_Run *run) // <<<
{
   lua_State  *L    = rn_lua.L;
   RN_LuaType *type = rn_run_get_userdata(run);
   if (!lua_checkstack(L, 20)) return rn_run_set_error(run, "Lua has no memory left");

   lua_State *thread = lua_newthread(L);
   int        ref    = luaL_ref(L, LUA_REGISTRYINDEX);

   rn_lua.can_execute = true;
   for (int i = 0; i < type->item_count; i++)
   {
      if (type->items[i].kind == RN_LUA_KIND_OUTPUT) rn_lua.can_execute = false;
   }

   rn_lua_push_kept(thread, type->action);
   rn_lua_push_node(thread, run, type);
   return rn_lua_continue(thread, ref, run, 1);
} // >>>

static bool rn_lua_preview(RN_Run *run) // <<<
{
   lua_State  *L    = rn_lua.L;
   RN_LuaType *type = rn_run_get_userdata(run);
   if (!lua_checkstack(L, 20)) return rn_run_set_error(run, "Lua has no memory left");

   int top = lua_gettop(L);
   rn_lua_push_kept(L, type->preview);
   rn_lua_push_node(L, run, type);

   lua_State *last = rn_lua.thread;
   rn_lua.thread   = NULL;
   int status      = lua_pcall(L, 1, 2, 0);
   rn_lua.thread   = last;

   bool is_ok = rn_lua_check_result(L, run, status);
   if (is_ok)
   {
      lua_pop(L, 1);
      for (int i = 0; i < type->item_count; i++)
      {
         RN_LuaItem *item = &type->items[i];
         if ((item->kind != RN_LUA_KIND_DISPLAY) || (strcmp(item->name, type->preview_name) != 0)) continue;
         if (!lua_isnil(L, -1))    is_ok = rn_lua_set_display(L, run, item);
         else if (!item->is_image) is_ok = rn_run_set_text(run, item->name, "");
         else                      is_ok = rn_run_set_error(run, item->name); // an empty image isn't possible
      }
   }
   lua_settop(L, top);
   return is_ok;
} // >>>
// >>>

// programs <<<
static void rn_lua_check_args(lua_State *L, int index) // <<<
{
   luaL_checktype(L, index, LUA_TTABLE);
   int count = (int)lua_rawlen(L, index);
   luaL_argcheck(L, count > 0, index, "the list is empty, the first text has to be the program");

   for (int i = 1; i <= count; i++)
   {
      int type = lua_rawgeti(L, index, i);
      if ((type != LUA_TSTRING) && (type != LUA_TNUMBER)) luaL_error(L, "argument %d of the program has to be a string or a number, not %s", i, luaL_typename(L, -1));
      size_t      size = 0;
      const char *text = lua_tolstring(L, -1, &size);
      if (strlen(text) != size) luaL_error(L, "argument %d of the program contains a 0 byte", i);
      lua_pop(L, 1);
   }
} // >>>

static CMD_Args * rn_lua_new_args(lua_State *L, int index) // <<<
{
   // the list was checked before
   index = lua_absindex(L, index);
   CMD_Args *args = cmd_args_new();
   for (int i = 1; i <= (int)lua_rawlen(L, index); i++)
   {
      lua_rawgeti(L, index, i);
      cmd_args_add(args, lua_tostring(L, -1));
      lua_pop(L, 1);
   }
   return args;
} // >>>

static int rn_lua_execute(lua_State *L) // <<<
{
   rn_lua_check_args(L, 1);
   if (!rn_lua.thread)      return luaL_error(L, "execute can only be used in an action");
   if (L != rn_lua.thread)  return luaL_error(L, "execute can't be used in a coroutine of the action");
   if (!rn_lua.can_execute) return luaL_error(L, "execute can be used only once in an action, and only if the node has no outputs");

   // a copy, so that the script can't change it
   lua_settop(L, 1);
   lua_pushlightuserdata(L, (void *)&rn_lua_execute_key);
   rn_lua_push_copy(L, 1, 0);
   return lua_yieldk(L, 2, 0, rn_lua_execute_continue);
} // >>>

static int rn_lua_execute_continue(lua_State *L, int status, lua_KContext context) // <<<
{
   // the value from rn_lua_execute_done, a table or the message why it failed
   (void)status;
   (void)context;
   if (!lua_istable(L, -1)) return lua_error(L);
   return 1;
} // >>>

static int rn_lua_get_command_text(lua_State *L) // <<<
{
   rn_lua_check_args(L, 1);
   CMD_Args *args    = rn_lua_new_args(L, 1);
   CMD_Args *options = cmd_args_new();
   for (int i = 1; i < args->arg_count; i++)
   {
      cmd_args_add(options, args->args[i].text);
   }
   char *text = cmd_args_to_text(options, args->args[0].text);
   cmd_args_free(options);
   cmd_args_free(args);
   lua_pushstring(L, text);
   free(text);
   return 1;
} // >>>
// >>>

// window <<<
static int rn_lua_do_add_types(lua_State *L) // <<<
{
   RN_Pool *pool = lua_touserdata(L, 1);

   for (int i = RN_PIN_ANY; i < RN_PIN_CUSTOM; i++)
   {
      rn_pool_set_free_value(pool, (RN_PinType)i, rn_lua_free_value);
   }

   lua_rawgetp(L, LUA_REGISTRYINDEX, &rn_lua_types_key);
   for (int i = 1; i <= (int)lua_rawlen(L, 2); i++)
   {
      lua_rawgeti(L, 2, i);
      rn_lua_new_type(L, pool, 3);
      lua_settop(L, 2);
   }
   return 0;
} // >>>

static int rn_lua_do_add_example(lua_State *L) // <<<
{
   rn_lua_new_example(L, lua_touserdata(L, 1), lua_touserdata(L, 2), 3);
   return 0;
} // >>>

static void rn_lua_add_types(RN_Pool *pool) // <<<
{
   // everything was checked before, but an error must not jump over the functions of the window
   lua_State *L = rn_lua.L;
   lua_pushcfunction(L, rn_lua_do_add_types);
   lua_pushlightuserdata(L, pool);
   if (lua_pcall(L, 1, 0, 0) != LUA_OK)
   {
      snprintf(rn_lua.error, sizeof(rn_lua.error), "%s", lua_tostring(L, -1));
      lua_pop(L, 1);
   }
} // >>>

static void rn_lua_add_example(RN_GraphData *gd, RN_Pool *pool) // <<<
{
   lua_State *L = rn_lua.L;
   lua_pushcfunction(L, rn_lua_do_add_example);
   lua_pushlightuserdata(L, gd);
   lua_pushlightuserdata(L, pool);
   lua_pushvalue(L, rn_lua.example);
   if (lua_pcall(L, 3, 0, 0) != LUA_OK)
   {
      snprintf(rn_lua.error, sizeof(rn_lua.error), "%s", lua_tostring(L, -1));
      lua_pop(L, 1);
   }
} // >>>
// >>>

// module <<<
static void rn_lua_add_description(lua_State *L) // <<<
{
   // takes the description from the stack, it is only added if it is correct
   if (rn_lua.is_running) luaL_error(L, "types can't be added while the window is open");

   rn_lua_new_type(L, rn_lua.check_pool, -1);
   lua_rawgetp(L, LUA_REGISTRYINDEX, &rn_lua_types_key);
   lua_insert(L, -2);
   lua_rawseti(L, -2, (int)lua_rawlen(L, -2) + 1);
   lua_pop(L, 1);
} // >>>

static int rn_lua_add_type(lua_State *L) // <<<
{
   luaL_checktype(L, 1, LUA_TTABLE);
   lua_settop(L, 1);
   rn_lua_push_copy(L, 1, 0);
   rn_lua_add_description(L);
   return 0;
} // >>>

static int rn_lua_add_pin_type(lua_State *L) // <<<
{
   const char *name = luaL_checkstring(L, 1);
   luaL_optstring(L, 2, NULL);
   luaL_argcheck(L, rn_pool_get_pin_type(rn_lua.check_pool, name) == RN_PIN_UNKNOWN, 1, "there is already a pin type with this name");

   lua_settop(L, 2);
   lua_createtable(L, 0, 2);
   lua_pushvalue(L, 1);
   lua_setfield(L, -2, "pin_type");
   lua_pushvalue(L, 2);
   lua_setfield(L, -2, "color");
   rn_lua_add_description(L);
   return 0;
} // >>>

static int rn_lua_run(lua_State *L) // <<<
{
   if (lua_isnoneornil(L, 1))
   {
      lua_settop(L, 0);
      lua_newtable(L);
   }
   luaL_checktype(L, 1, LUA_TTABLE);
   lua_settop(L, 1);
   if (rn_lua.is_running) return luaL_error(L, "the window is already open");

   rn_lua_check_keys(L, 1, "run", " title file nodes links ");
   const char *title = rn_lua_get_text(L, 1, "run", "title", "raynode");
   const char *file  = rn_lua_get_text(L, 1, "run", "file", "");

   // find mistakes in the example before the window opens
   RN_GraphData *gd = rn_graph_new();
   lua_pushcfunction(L, rn_lua_do_add_example);
   lua_pushlightuserdata(L, gd);
   lua_pushlightuserdata(L, rn_lua.check_pool);
   lua_pushvalue(L, 1);
   int status = lua_pcall(L, 3, 0, 0);
   rn_graph_free(gd);
   if (status != LUA_OK)
   {
      luaL_where(L, 1);
      lua_insert(L, -2);
      lua_concat(L, 2);
      return lua_error(L);
   }

   App   app    = { title, rn_lua_add_types, rn_lua_add_example };
   char *argv[] = { (char *)"raynode", (char *)file, NULL };

   rn_lua.L          = L;
   rn_lua.example    = 1;
   rn_lua.thread     = NULL;
   rn_lua.error[0]   = 0;
   rn_lua.is_running = true;
   (void)app_run(&app, (file[0] != 0) ? 2 : 1, argv);
   rn_lua.is_running = false;

   if (rn_lua.error[0] != 0) return luaL_error(L, "%s", rn_lua.error);
   return 0;
} // >>>

static int rn_lua_close(lua_State *L) // <<<
{
   (void)L;
   rn_pool_free(rn_lua.check_pool);
   rn_lua.check_pool = NULL;
   return 0;
} // >>>

LUALIB_API int luaopen_raynode(lua_State *L); // the name is given by Lua

LUALIB_API int luaopen_raynode(lua_State *L) // <<<
{
   static const luaL_Reg functions[] =
   {
      {"add_pin_type",     rn_lua_add_pin_type},
      {"add_type",         rn_lua_add_type},
      {"execute",          rn_lua_execute},
      {"get_command_text", rn_lua_get_command_text},
      {"run",              rn_lua_run},
      {NULL, NULL}
   };

   if (rn_lua.check_pool) return luaL_error(L, "raynode can only be loaded once");

   lua_newtable(L);
   lua_rawsetp(L, LUA_REGISTRYINDEX, &rn_lua_types_key);
   lua_newtable(L);
   lua_rawsetp(L, LUA_REGISTRYINDEX, &rn_lua_kept_key);

   rn_lua.check_pool = rn_pool_new();

   luaL_newlib(L, functions);
   lua_pushliteral(L, RN_VERSION);
   lua_setfield(L, -2, "version");

   // frees the pool when Lua ends
   lua_newtable(L);
   lua_createtable(L, 0, 1);
   lua_pushcfunction(L, rn_lua_close);
   lua_setfield(L, -2, "__gc");
   lua_setmetatable(L, -2);
   (void)rn_lua_keep(L);
   return 1;
} // >>>
// >>>

// vim: fdm=marker fmr=<<<,>>>
