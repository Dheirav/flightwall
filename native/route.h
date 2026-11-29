#pragma once
#include <stddef.h>
// Where a flight is coming from and going to, looked up by callsign from adsbdb.com. Off unless chosen: it sends each airline callsign
// that is on screen to a second service. Answers are kept in memory only (never saved or bundled), looked up at most once a second, and
// at most 300 times a day.
typedef struct { char iata[4], city[40]; double lat, lon; } RouteEnd;
typedef struct { RouteEnd from, to; } RouteInfo;
void route_start(void);
void route_stop(void);
void route_set_paused(int paused);
int route_get(const char *callsign, RouteInfo *out);   // 1 if the route is known; otherwise 0, and a lookup is queued the first time
int route_parse(const char *json, RouteInfo *out);     // reads adsbdb's answer; 1 on success
// Is this route believable for a plane at this position and heading? If so, *out is the route the right way round (a callsign is often
// used out and back, and the database keeps only one direction, so the heading decides when it is clear).
int route_shown(const RouteInfo *r, double lat, double lon, double track, int hasTrack, int ground, RouteInfo *out);
