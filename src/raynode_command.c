#include "raynode_command.h"

#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

CMD_Args * cmd_args_new(void) // <<<
{
   return calloc(1, sizeof(CMD_Args));
} // >>>

CMD_Args * cmd_args_copy(const CMD_Args *args) // <<<
{
   CMD_Args *copy = cmd_args_new();
   cmd_args_add_args(copy, args);
   return copy;
} // >>>

void cmd_args_free(void *args) // <<<
{
   CMD_Args *a = args;
   if (!a) return;

   for (int i = 0; i < a->arg_count; i++)
   {
      free(a->args[i].text);
   }
   free(a->args);
   free(a);
} // >>>

void cmd_args_add(CMD_Args *args, const char *text) // <<<
{
   args->args = realloc(args->args, sizeof(CMD_Arg) * (args->arg_count + 1));
   args->args[args->arg_count++] = (CMD_Arg){ cmd_text_new("%s", text), args->has_break_after };
   args->has_break_after = false;
} // >>>

void cmd_args_add_option(CMD_Args *args, const char *option, const char *value) // <<<
{
   cmd_args_add(args, option);
   cmd_args_add(args, value);
} // >>>

void cmd_args_add_args(CMD_Args *args, const CMD_Args *other) // <<<
{
   for (int i = 0; i < other->arg_count; i++)
   {
      if (other->args[i].has_break) cmd_args_add_break(args);
      cmd_args_add(args, other->args[i].text);
   }
} // >>>

void cmd_args_add_break(CMD_Args *args) // <<<
{
   args->has_break_after = true;
} // >>>

char * cmd_args_to_text(const CMD_Args *args, const char *program) // <<<
{
   static const char *safe = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./:,+%@=";

   size_t size = strlen(program) + 1;
   for (int i = 0; i < args->arg_count; i++)
   {
      size += (strlen(args->args[i].text) * 4) + 8; // worst case: only quotes, and a new line
   }

   char *text = malloc(size);
   char *end  = text + strlen(program);
   memcpy(text, program, strlen(program));

   for (int i = 0; i < args->arg_count; i++)
   {
      const char *arg       = args->args[i].text;
      const char *separator = args->args[i].has_break ? " \\\n   " : " "; // a shell ignores a line end after a backslash
      bool        is_quoted = (arg[0] == 0) || (arg[0] == '=') || (arg[strspn(arg, safe)] != 0);

      memcpy(end, separator, strlen(separator));
      end += strlen(separator);

      if (is_quoted) *end++ = '\'';
      for (const char *c = arg; *c != 0; c++)
      {
         if (*c == '\'')
         {
            memcpy(end, "'\\''", 4);
            end += 4;
         }
         else *end++ = *c;
      }
      if (is_quoted) *end++ = '\'';
   }
   *end = 0;
   return text;
} // >>>

bool cmd_args_start(RN_Run *run, const char *program, CMD_Args *args, RN_CommandDone done, void *userdata) // <<<
{
   const char **texts = malloc(sizeof(char *) * (args->arg_count + 1));
   texts[0] = program;
   for (int i = 0; i < args->arg_count; i++)
   {
      texts[i + 1] = args->args[i].text;
   }

   bool is_ok = rn_run_start_command(run, texts, args->arg_count + 1, done, userdata);
   free(texts);
   cmd_args_free(args);
   return is_ok;
} // >>>

char * cmd_text_new(const char *format, ...) // <<<
{
   va_list values;
   va_start(values, format);
   int size = vsnprintf(NULL, 0, format, values) + 1;
   va_end(values);

   char *text = malloc(size);
   va_start(values, format);
   vsnprintf(text, size, format, values);
   va_end(values);
   return text;
} // >>>

// vim: fdm=marker fmr=<<<,>>>
