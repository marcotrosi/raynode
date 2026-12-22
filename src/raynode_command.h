#ifndef RAYNODE_COMMAND_H
#define RAYNODE_COMMAND_H

#include "raynode.h"

// Arguments for a program, used by the nodes that work with command line tools.
// It is a list and not one string, so file names can contain spaces.
typedef struct
{
   char *text;
   bool  has_break; // continue in a new line before this argument, only to make the text easier to read
} CMD_Arg;

typedef struct
{
   CMD_Arg *args;
   int      arg_count;
   bool     has_break_after;
} CMD_Args;

extern CMD_Args * cmd_args_new(void);
extern CMD_Args * cmd_args_copy(const CMD_Args *args);
extern void       cmd_args_free(void *args); // void, so that it can be used with rn_pool_set_free_value
extern void       cmd_args_add(CMD_Args *args, const char *text);
extern void       cmd_args_add_option(CMD_Args *args, const char *option, const char *value);
extern void       cmd_args_add_args(CMD_Args *args, const CMD_Args *other);
extern void       cmd_args_add_break(CMD_Args *args);

// as it is typed in a shell, with quotes where they are needed, has to be freed
extern char     * cmd_args_to_text(const CMD_Args *args, const char *program);

// runs the program in the background, see rn_run_start_command, the args are freed
extern bool       cmd_args_start(RN_Run *run, const char *program, CMD_Args *args, RN_CommandDone done, void *userdata);

// like printf into new memory, has to be freed
extern char     * cmd_text_new(const char *format, ...);

#endif // RAYNODE_COMMAND_H

// vim: fdm=marker fmr=<<<,>>>
