#ifndef RAYNODE_APP_H
#define RAYNODE_APP_H

#include "raynode.h"

// window, main loop and shortcuts, a helper to get started quickly, not needed to use raynode
typedef struct
{
   const char *title;
   void      (*add_types)(RN_Pool *pool);                      // nodes in the menu
   void      (*add_example)(RN_GraphData *gd, RN_Pool *pool);  // graph that is shown if no file is opened
} App;

extern int   app_run(const App *app, int argc, char **argv); // a graph file can be given as argument
extern RN_Id app_add_node(RN_GraphData *gd, RN_Pool *pool, const char *type, float x, float y);
extern void  app_link_nodes(RN_GraphData *gd, RN_Id from, const char *output, RN_Id to, const char *input);

#endif // RAYNODE_APP_H
