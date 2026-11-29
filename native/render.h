#pragma once
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include "config.h"
#include "adsb.h"
// Draws the whole picture as text: a grid of characters, one font, one colour per character. Only the cells that
// changed since the last frame are redrawn, which is what keeps an animated wallpaper cheap.
void render_setup(HDC dc, int W, int H);                 // rebuild the grid and the static map for the current config and screen size
void render_frame(HDC dc, double now, const Aircraft *ac, int n, const AdsbStatus *st);   // draws into dc; `now` is the animation clock in seconds
int render_dirty(const RECT **rects);                    // after render_frame: the pixel areas that changed (one rect per run of cells)
void render_set_cursor(int px, int py);                  // where the mouse is over the wallpaper, in pixels (-1, -1 when it is not over the bare desktop)
int render_hover_aircraft(void);                         // index into the aircraft array of the plane under the cursor in the last frame, or -1
void render_invalidate(void);                            // force the next frame to repaint everything
int render_query_nm(void);                               // how far from the centre the data request must reach to fill the screen
uint32_t render_bg_bgr(void);
int render_theme_count(void);
const char *render_theme_key(int i);                     // the name stored in flightwall.ini
const char *render_theme_label(int i);                   // the name shown to people
int render_theme_index(const char *key);                 // position of a stored name in that list (0, the default, when it is not known)
void render_free(void);
int render_selftest(HDC dc, FILE *out);                 // map-projection checks; returns the number that failed
