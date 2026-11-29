#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "route.h"
#include "adsb.h"
#define PI 3.14159265358979323846
/* ---- reading the answer ------------------------------------------------------------------------------------ */
static int str_field(const char *obj, const char *key, char *out, size_t n) {   // "key":"value" inside one airport object; keeps printable ASCII only
  char pat[32]; snprintf(pat, sizeof pat, "\"%s\":\"", key); const char *p = strstr(obj, pat); if (!p) return 0; p += strlen(pat); size_t i = 0;
  while (*p && *p != '"' && i + 1 < n) { unsigned char c = (unsigned char)*p++; if (c == '\\') { if (*p) p++; continue; } if (c >= 0x20 && c < 0x7f) out[i++] = (char)c; } out[i] = 0; return i > 0;
}
static int num_field(const char *obj, const char *key, double *v) { char pat[32]; snprintf(pat, sizeof pat, "\"%s\":", key); const char *p = strstr(obj, pat); if (!p) return 0; *v = atof(p + strlen(pat)); return 1; }
static int end_of(const char *json, const char *key, RouteEnd *e) {   // the object after "origin" or "destination": the text between its braces
  char pat[24]; snprintf(pat, sizeof pat, "\"%s\"", key); const char *p = strstr(json, pat); if (!p) return 0; const char *a = strchr(p, '{'); if (!a) return 0; const char *b = strchr(a, '}'); if (!b || b - a > 600) return 0;
  char obj[640]; memcpy(obj, a, (size_t)(b - a) + 1); obj[b - a + 1] = 0; memset(e, 0, sizeof *e);
  return str_field(obj, "iata_code", e->iata, sizeof e->iata) && num_field(obj, "latitude", &e->lat) && num_field(obj, "longitude", &e->lon) && (str_field(obj, "municipality", e->city, sizeof e->city) || str_field(obj, "name", e->city, sizeof e->city));
}
int route_parse(const char *json, RouteInfo *out) { return end_of(json, "origin", &out->from) && end_of(json, "destination", &out->to); }
/* ---- is it believable, and which way round? ---------------------------------------------------------------- */
static double dist_km(double la1, double lo1, double la2, double lo2) { double p1 = la1 * PI / 180, p2 = la2 * PI / 180, dl = (lo2 - lo1) * PI / 180, dp = p2 - p1; double a = sin(dp / 2) * sin(dp / 2) + cos(p1) * cos(p2) * sin(dl / 2) * sin(dl / 2); return 12742.0 * asin(sqrt(a)); }
static double bearing(double la1, double lo1, double la2, double lo2) { double p1 = la1 * PI / 180, p2 = la2 * PI / 180, dl = (lo2 - lo1) * PI / 180; double y = sin(dl) * cos(p2), x = cos(p1) * sin(p2) - sin(p1) * cos(p2) * cos(dl); return fmod(atan2(y, x) * 180 / PI + 360, 360); }
static double angdiff(double a, double b) { double d = fabs(fmod(a - b + 540, 360) - 180); return d; }
int route_shown(const RouteInfo *r, double lat, double lon, double track, int hasTrack, int ground, RouteInfo *out) {
  double dpo = dist_km(lat, lon, r->from.lat, r->from.lon), dpd = dist_km(lat, lon, r->to.lat, r->to.lon), dod = dist_km(r->from.lat, r->from.lon, r->to.lat, r->to.lon);
  if (dpo + dpd > 1.4 * dod + 250) return 0;   // nowhere near the line between the two airports: a stale or wrong route, so show nothing
  *out = *r;
  if (!ground && hasTrack && dpo > 40 && dpd > 40) {   // clearly under way: the plane points at its destination
    double toDest = angdiff(track, bearing(lat, lon, r->to.lat, r->to.lon)), toOrig = angdiff(track, bearing(lat, lon, r->from.lat, r->from.lon));
    if (toOrig + 60 < toDest) { out->from = r->to; out->to = r->from; } }
  return 1;
}
/* ---- the lookups ------------------------------------------------------------------------------------------- */
#define NCACHE 128
#define NQUEUE 32
enum { RS_PENDING = 1, RS_OK, RS_UNKNOWN };
static struct { char cs[10]; int state; ULONGLONG at; RouteInfo info; } cache[NCACHE];
static int queue[NQUEUE], qh, qn;   // indexes into cache, oldest first
static CRITICAL_SECTION cs; static int csInit; static volatile int stopFlag, pausedFlag; static HANDLE thr, wake;
static ULONGLONG coolUntil; static int usedToday; static long usedDay;
static int valid_callsign(const char *s) { size_t n = strlen(s); if (n < 4 || n > 8) return 0; for (int i = 0; i < 3; i++) if (s[i] < 'A' || s[i] > 'Z') return 0; if (s[3] < '0' || s[3] > '9') return 0; for (size_t i = 4; i < n; i++) if (!((s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= '0' && s[i] <= '9'))) return 0; return 1; }
int route_get(const char *callsign, RouteInfo *out) {
  if (!csInit || !thr || !callsign || !valid_callsign(callsign)) return 0;
  EnterCriticalSection(&cs); ULONGLONG now = GetTickCount64(); int hit = -1, oldest = 0;
  for (int i = 0; i < NCACHE; i++) { if (!strcmp(cache[i].cs, callsign)) { hit = i; break; } if (cache[i].at < cache[oldest].at) oldest = i; }
  int ret = 0;
  if (hit >= 0) {
    ULONGLONG age = now - cache[hit].at;
    if (cache[hit].state == RS_OK) { if (age < 6ull * 3600000) { *out = cache[hit].info; ret = 1; } else cache[hit].state = 0; }   // routes change: ask again after six hours
    else if (cache[hit].state == RS_UNKNOWN && age >= 3600000) cache[hit].state = 0;
    if (cache[hit].state == 0 && qn < NQUEUE) { cache[hit].state = RS_PENDING; cache[hit].at = now; queue[(qh + qn++) % NQUEUE] = hit; SetEvent(wake); }
  } else if (qn < NQUEUE) {
    int s = oldest; snprintf(cache[s].cs, sizeof cache[s].cs, "%s", callsign); cache[s].state = RS_PENDING; cache[s].at = now; queue[(qh + qn++) % NQUEUE] = s; SetEvent(wake);
  }
  LeaveCriticalSection(&cs); return ret;
}
static DWORD WINAPI worker(LPVOID arg) {
  (void)arg;
  while (!stopFlag) {
    WaitForSingleObject(wake, 1000); if (stopFlag) break; if (pausedFlag) continue;
    for (;;) {
      if (stopFlag || pausedFlag) break; EnterCriticalSection(&cs); int idx = -1; char callsign[10] = "";
      if (qn > 0) { idx = queue[qh]; qh = (qh + 1) % NQUEUE; qn--; snprintf(callsign, sizeof callsign, "%s", cache[idx].cs); } LeaveCriticalSection(&cs); if (idx < 0) break;
      ULONGLONG now = GetTickCount64(); long day = (long)(time(NULL) / 86400); if (usedDay != day) { usedDay = day; usedToday = 0; }
      if (now < coolUntil || usedToday >= 300) { EnterCriticalSection(&cs); cache[idx].state = 0; LeaveCriticalSection(&cs); break; }   // resting or out of today's allowance: try again later
      wchar_t path[64]; swprintf(path, 64, L"/v0/callsign/%hs", callsign); char *buf; int len, status; usedToday++;
      RouteInfo ri; int ok = fw_http_get(L"api.adsbdb.com", path, &buf, &len, &status) && route_parse(buf, &ri); if (ok) free(buf);
      EnterCriticalSection(&cs); cache[idx].at = GetTickCount64();
      if (ok) { cache[idx].info = ri; cache[idx].state = RS_OK; } else if (status == 404) cache[idx].state = RS_UNKNOWN; else { cache[idx].state = RS_UNKNOWN; coolUntil = GetTickCount64() + ((status == 429 || status == 403) ? 15 * 60 * 1000 : 30000); }
      LeaveCriticalSection(&cs);
      Sleep(1200);   // never faster than about one lookup a second
    }
  }
  return 0;
}
void route_start(void) { if (!csInit) { InitializeCriticalSection(&cs); csInit = 1; } if (thr) return; memset(cache, 0, sizeof cache); qh = qn = 0; stopFlag = 0; wake = CreateEventA(NULL, FALSE, FALSE, NULL); thr = CreateThread(NULL, 0, worker, NULL, 0, NULL); }
void route_stop(void) { if (!thr) return; stopFlag = 1; SetEvent(wake); WaitForSingleObject(thr, 15000); CloseHandle(thr); CloseHandle(wake); thr = NULL; wake = NULL; }
void route_set_paused(int p) { pausedFlag = p; if (!p && wake) SetEvent(wake); }
