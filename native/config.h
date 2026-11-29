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
  int monitor, attach, configured;
} FwConfig;
extern FwConfig cfg;
extern char iniPath[MAX_PATH];
void cfg_defaults(void);
void cfg_load(void);
int cfg_save(void);
int cfg_changed(void);   // has the ini been rewritten since cfg_load
