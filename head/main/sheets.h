// What a screen in a file of its own gets from screens.c, which keeps the gestures and the older sheets. Display locked, always.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"
#include "face.h"

#define NOT_NOW "Not during an update"        // net_updating(): nothing may set her off, and she says so

// building blocks: on the sheet, in TH's colours (theme.h: on_bg / muted for words on the sheet itself, on_surface / muted_s on
// TH.surface, theme_word() for a coloured word or sign)
lv_obj_t *label(lv_obj_t *p, int x, int y, const char *s, const lv_font_t *f, uint32_t c, int space);
lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h, int r, uint32_t c);
lv_obj_t *cut(lv_obj_t *l, int w);                      // a label of one line, w px: "..." when it's longer
void set_text(lv_obj_t *l, const char *s);              // redraws only when it says something else
// a button = any object, found by position: it lights up under a finger and then goes back to colour c. set_btn(i, NULL, 0)
// takes one away (a hidden one is still found). A new sheet starts with none
#define NBTN 16
void set_btn(int i, lv_obj_t *o, uint32_t c);          // i: 0 .. NBTN - 1
int hit(lv_point_t p);                                  // -> i, -1 = none

// open: the menu calls it. The others may be NULL. Swipes do nothing on such a screen: close it with a button (a swipe down also closes the hotspot's)
typedef struct {
    void (*open)(void);                 // draws into sheet_new()
    void (*tap)(int btn, lv_point_t p); // a tap, btn -1 = beside the buttons
    void (*tick)(void);                 // every 60 ms while it's open
    void (*closed)(void);               // gone: by sheet_close(), another sheet, or low battery. Must not open a sheet
    bool (*touch)(void);                // finger down, before anything else. true = dealt with, that finger does nothing more
    void (*draw)(void);                 // TH has changed (also under a finger, up to 16 x a second): a page with sheet_new() again, what was
                                        // picked on it stays. NULL = open() does it
    bool (*lit)(void);                  // true = the screen isn't dimmed meanwhile
} screen_t;
extern const screen_t SCREEN_DRIVE, SCREEN_SEND, SCREEN_HOTSPOT;
extern const screen_t SCREEN_LOAD;      // what's in her: two fingers held on her face open it, not the menu
void text_fit(const char *name, char *out, int max, const lv_font_t *f, int w);     // in her fonts' letters, cut with "..." to w px. max: at most the bytes of name + 4
void load_line(char *out, int max, const lv_font_t *f, int w);                      // everything in her, in one line

// A clean see-through page for screen s over her face, eyes = FACE_MENU (small on top) or FACE_NONE. Whatever was open closes;
// called again by the screen that is open, only the page is new (no closed(), and a finger that's down stays). Fine from a timer
// of the screen's own. Under a screen that arrives or closes itself, the finger that's down does nothing more. Every call
// wakes a dimmed screen. The second tap of a double tap doesn't reach a screen that has just arrived.
// It stays while she moves. A touch then still stops her, unless touch() says it saw to it: only do that if it did.
lv_obj_t *sheet_new(const screen_t *s, face_t eyes);
void touch_taps(void);                  // for touch() when it returns true: dealt with, but if that finger taps, tap() still gets it. Not together with closing the sheet
void touch_pause(void);                 // for touch(): she moves, this finger stops her, or makes her carry on
void sheet_changed(bool page);          // the screen that is open drew itself anew, and a button means something else now: a finger that landed before
                                        // that can be seen taps nothing. page: all of it is another page, the second tap of a double tap isn't for it either
void sheet_close(void);                 // back to her face
bool sheet_free(void);                  // nothing open, no demo tour, battery not low: a screen may come back by itself now
const char *why_text(uint8_t why);      // why she stopped, in the phone page's words (WHY in web/page.html). "" = nothing to say
