#pragma once
#include "adsb.h"
// A small daily list of what flew over, kept as plain text on this PC (spotter.txt, one line per day, plus spotter-today.dat so a restart
// does not count the same plane twice). Nothing in it leaves the computer, and it only holds what the program already shows on screen.
void spotter_init(const char *dir);                       // where the two files live; picks up today's count if the program was restarted
void spotter_set_home(double lat, double lon, int radiusKm);   // only planes inside this circle are counted
void spotter_feed(const Aircraft *ac, int n);             // call with each new snapshot
void spotter_summary(char *out, int n);                   // a few lines about today, for a message box
int spotter_flush(void);                                  // write the files now if anything changed; 1 on success
int spotter_count(void);                                  // different aircraft seen today
void spotter_set_clock(long fakeTime);                    // test hook: 0 = use the real clock
