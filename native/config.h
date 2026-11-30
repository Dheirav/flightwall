#pragma once
#include <windows.h>
// Everything the wizard sets lives in flightwall.ini next to the program. The running wallpaper re-reads it
// every couple of seconds, so changing location from the tray takes effect without a restart.
typedef struct {
  double lat, lon; char place[80]; int radiusKm;        // where, and how far (half the height of the view)
  int refreshS, fps, fontPx;                            // seconds between data requests, redraws per second, 0 = automatic text size
  char theme[16];                                       // dark | amber | green | mono | cb (colour-blind safe)
  int labCallsign, labType, labAlt, labSpeed;           // what is written beside each plane
  int airports, cities, trails;
  int board;                                            // the flight list down the right-hand side (wide screens only)
  int routes;                                           // look up where each plane is coming from and going to (sends callsigns to adsbdb.com; off unless chosen)
  int names;                                            // write the airline and aircraft name for the nearest plane
  int batterySaver;                                     // draw fewer frames while the laptop runs on battery
  int updateCheck;                                      // ask GitHub once at start whether a newer version exists (off unless chosen)
  char watch[160];                                      // comma-separated callsign starts, aircraft types or hex codes to be told about
  int logging;                                          // keep flightwall.log (on by default; the tray item "Keep a log file" and logging=0 in the ini turn it off)
  int emergency;                                        // tell me when a plane squawks 7700, 7600 or 7500 (on by default; only while the wallpaper is being drawn)
  int spotter;                                          // keep a small daily list of what flew over (a text file on this PC; on by default)
  int nPlaces; struct { char name[40]; double lat, lon; int radiusKm; } places[8];   // places the tray menu can switch between
  int monitor, attach, configured;
} FwConfig;
extern FwConfig cfg;
extern char iniPath[MAX_PATH];
void cfg_defaults(void);
void cfg_load(void);
int cfg_save(void);
int cfg_place_current(void);                 // index of the saved place that is the current one, or -1
int cfg_place_save_current(void);            // add (or update) the current place; returns its index, or -1 when the list is full
void cfg_place_forget(int i);
void cfg_place_apply(int i);                 // make saved place i the current one (the caller saves and reloads)
void cfg_places_from(const char *ini);       // copy the saved places out of another settings file (used when reinstalling over an old install)
int cfg_changed(void);   // has the ini been rewritten since cfg_load
