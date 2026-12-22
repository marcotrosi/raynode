// replaces the input functions of raylib, so that a test can click and type without a window
// include it before raynode.c

#ifndef INPUT_MOCK_H
#define INPUT_MOCK_H

#include "raylib.h"
#include <string.h>

static Vector2     mock_mouse_pos;
static bool        mock_is_left_pressed;
static bool        mock_is_left_released;
static bool        mock_is_left_down;
static bool        mock_is_right_pressed;
static bool        mock_is_middle_pressed;
static bool        mock_is_middle_down;
static bool        mock_is_ctrl_down;
static bool        mock_is_shift_down;
static bool        mock_is_alt_down;
static int         mock_key_pressed;
static float       mock_wheel;
static double      mock_now;
static const int  *mock_typed_chars; // ends with 0
static char        mock_clipboard[4096];

static int mock_get_char(void) // <<<
{
   return (mock_typed_chars && *mock_typed_chars) ? *mock_typed_chars++ : 0;
} // >>>

static Vector2 mock_measure_text(const char *text) // <<<
{
   // every character is 8 pixels wide, so positions in a text can be calculated
   int count = 0;
   for (; *text; text++)
   {
      if ((*text & 0xC0) != 0x80) count++;
   }
   return (Vector2){ count ? (count * 8) - 1 : 0, 14 };
} // >>>

#define GetMousePosition()              (mock_mouse_pos)
#define GetScreenWidth()                (800)
#define GetScreenHeight()               (600)
#define IsMouseButtonPressed(b)         (((b) == MOUSE_RIGHT_BUTTON) ? mock_is_right_pressed : ((b) == MOUSE_MIDDLE_BUTTON) ? mock_is_middle_pressed : mock_is_left_pressed)
#define IsMouseButtonDown(b)            (((b) == MOUSE_MIDDLE_BUTTON) ? mock_is_middle_down : mock_is_left_down)
#define IsMouseButtonReleased(b)        (mock_is_left_released)
#define IsKeyDown(k)                    ((((k) == KEY_LEFT_SHIFT) || ((k) == KEY_RIGHT_SHIFT)) ? mock_is_shift_down : (((k) == KEY_LEFT_ALT) || ((k) == KEY_RIGHT_ALT)) ? mock_is_alt_down : mock_is_ctrl_down)
#define IsKeyPressed(k)                 (mock_key_pressed == (k))
#define IsKeyPressedRepeat(k)           (0)
#define GetMouseWheelMove()             (mock_wheel)
#define GetTime()                       (mock_now)
#define GetCharPressed()                mock_get_char()
#define GetClipboardText()              ((const char *)mock_clipboard)
#define SetClipboardText(s)             strcpy(mock_clipboard, (s))
#define MeasureTextEx(font, t, s, sp)   mock_measure_text(t)

#endif // INPUT_MOCK_H

// vim: fdm=marker fmr=<<<,>>>
