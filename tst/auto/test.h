// shared by all tests, include it after the code that is tested
//
// Each test is a program that includes the .c files it tests, so it can also use their static functions.
// Only failed checks are printed, then a summary. The exit code is the number of failed checks.

#ifndef TEST_H
#define TEST_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(x) test_check((x), #x, __LINE__)

static int test_count;
static int test_failed_count;

static bool test_check(bool is_ok, const char *text, int line) // <<<
{
   test_count++;
   if (!is_ok)
   {
      test_failed_count++;
      printf("FAIL line %d: %s\n", line, text);
   }
   return is_ok;
} // >>>

static int test_finish(const char *name) // <<<
{
   printf("%-16s %4d checks, %d failed\n", name, test_count, test_failed_count);
   return test_failed_count;
} // >>>

static char * test_new_folder(void) // <<<
{
   // a new empty folder for the files of a test, it is not removed so that the files can be looked at after a failure
   const char *tmp    = getenv("TMPDIR");
   char       *folder = malloc(1024);
   snprintf(folder, 1024, "%s/raynode_test_XXXXXX", (tmp && tmp[0]) ? tmp : "/tmp");
   if (!mkdtemp(folder))
   {
      printf("FAIL can't create a folder in %s\n", folder);
      exit(1);
   }
   return folder;
} // >>>

#endif // TEST_H

// vim: fdm=marker fmr=<<<,>>>
