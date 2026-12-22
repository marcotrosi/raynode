// compiled into raynode.c for the Lua tests, see the makefile
//
// If RAYNODE_TEST_ESCAPE is set, Escape is pressed once after 1 s, to cancel a run.

#include "raylib.h"
#include <stdlib.h>

static bool test_is_escape(void) // <<<
{
   static bool is_used;
   if (is_used || !getenv("RAYNODE_TEST_ESCAPE") || (GetTime() < 1.0)) return false;
   is_used = true;
   return true;
} // >>>

#define IsKeyPressed(k) ((((k) == KEY_ESCAPE) && test_is_escape()) || (IsKeyPressed)(k))

// vim: fdm=marker fmr=<<<,>>>
