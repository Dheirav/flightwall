#pragma once
#include <windows.h>
// Live aircraft from a free community ADS-B feed (adsb.lol, falling back to airplanes.live). Both return the
// same JSON for "everything within N nautical miles of a point". A background thread asks every refresh seconds.
#define MAX_AC 600
typedef struct {
  char hex[8], flight[10], type[8], squawk[6];   // squawk: the four-digit transponder code, as text
  double lat, lon, alt, gs, track, rate;   // alt in feet, gs in knots, track in degrees, rate in feet per minute
  double t0;                               // fw_now() at which lat/lon was true, for dead reckoning between requests
  int ground, hasAlt, hasGs, hasTrack, hasRate;
} Aircraft;
typedef struct { int ok, count, seq; double lastOk; char source[24], error[160]; } AdsbStatus;
double fw_now(void);                       // seconds on a steady clock
int adsb_parse(const char *buf, int len, Aircraft *out, int max, double tnow);
void adsb_start(double lat, double lon, int radiusNm, int refreshS);
void adsb_stop(void);
void adsb_set_paused(int p);
void adsb_refresh_now(void);
int adsb_snapshot(Aircraft *out, int max, AdsbStatus *st);   // copy of the latest data; returns the count
// Test hook: load from a saved JSON file instead of the network.
int adsb_load_fixture(const char *path, Aircraft *out, int max);

// One HTTPS GET with a polite User-Agent. Returns 1 only for status 200, and then *out is a malloc'ed, NUL-terminated body to free.
int fw_http_get(const wchar_t *host, const wchar_t *path, char **out, int *outLen, int *status);
