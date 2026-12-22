// compiled into raynode_app.c for the Lua tests, see the makefile
//
// Instead of a person: Cmd+R in frame 4, the window closes after frame 60 (2 s), then the error of the last run is
// printed, so that the test can check it. Errors of programs come later than the return of rn_graph_run.

#include "raylib.h"
#include "raynode.h"
#include <stdio.h>

static int test_frame;

static bool test_should_close(RN_GraphData *graph) // <<<
{
   test_frame++;
   if (test_frame <= 60) return false;

   printf("TEST error: %s\n", rn_graph_get_error(graph, NULL));
   fflush(stdout);
   return true;
} // >>>

#define IsKeyPressed(k)           (((k) == KEY_R) && (test_frame == 4))
#define rn_ui_is_modifier_down(k) ((k) == KEY_LEFT_SUPER)
#define WindowShouldClose()       test_should_close(gd)

// vim: fdm=marker fmr=<<<,>>>
