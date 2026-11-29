#include <time.h>
#include "adsb.h"
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

double fw_now(void) { static LARGE_INTEGER f; LARGE_INTEGER c; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (double)c.QuadPart / (double)f.QuadPart; }

/* ---- a small JSON reader: just enough for the "ac" array (adsb.fi calls it "aircraft") -------------------------------------------------- */
typedef struct { const char *p, *end; } J;
static void ws(J *j) { while (j->p < j->end && (unsigned char)*j->p <= ' ') j->p++; }
static int jstr(J *j, char *out, int cap) {
  if (j->p >= j->end || *j->p != '"') return 0; j->p++; int n = 0;
  while (j->p < j->end && *j->p != '"') { char c = *j->p++; if (c == '\\' && j->p < j->end) { char e = *j->p++; if (e == 'u') { j->p += 4; c = '?'; } else c = e == 'n' ? ' ' : e; } if (out && n < cap - 1) out[n++] = c; }
  if (j->p < j->end) j->p++; if (out) out[n] = 0; return 1;
}
static void skip_value(J *j) {
  ws(j); if (j->p >= j->end) return; char c = *j->p;
  if (c == '"') jstr(j, NULL, 0);
  else if (c == '{' || c == '[') { char open = c, close = c == '{' ? '}' : ']'; int depth = 1; j->p++;
    while (j->p < j->end && depth) { char d = *j->p; if (d == '"') { jstr(j, NULL, 0); continue; } if (d == open) depth++; else if (d == close) depth--; j->p++; } }
  else while (j->p < j->end && *j->p != ',' && *j->p != '}' && *j->p != ']') j->p++;
}
static double jnum(J *j) { char *e; double v = strtod(j->p, &e); if (e == j->p) { skip_value(j); return 0; } j->p = e; return v; }

static int parse_aircraft(J *j, Aircraft *a, double tnow) {
  memset(a, 0, sizeof *a); int haveLat = 0, haveLon = 0; double seen = 0;
  ws(j); if (j->p >= j->end || *j->p != '{') return 0; j->p++;
  for (;;) {
    ws(j); if (j->p >= j->end) return 0; if (*j->p == '}') { j->p++; break; }
    char key[24]; if (!jstr(j, key, sizeof key)) return 0; ws(j); if (j->p < j->end && *j->p == ':') j->p++; ws(j);
    if (!strcmp(key, "hex")) jstr(j, a->hex, sizeof a->hex);
    else if (!strcmp(key, "flight")) { jstr(j, a->flight, sizeof a->flight); for (int n = (int)strlen(a->flight); n > 0 && a->flight[n - 1] == ' '; n--) a->flight[n - 1] = 0; }
    else if (!strcmp(key, "t")) jstr(j, a->type, sizeof a->type);
    else if (!strcmp(key, "squawk")) { if (*j->p == '"') jstr(j, a->squawk, sizeof a->squawk); else skip_value(j); }
    else if (!strcmp(key, "alt_baro")) { if (*j->p == '"') { char s[16]; jstr(j, s, sizeof s); if (!strcmp(s, "ground")) a->ground = 1; } else { a->alt = jnum(j); a->hasAlt = 1; } }
    else if (!strcmp(key, "gs")) { a->gs = jnum(j); a->hasGs = 1; }
    else if (!strcmp(key, "track")) { a->track = jnum(j); a->hasTrack = 1; }
    else if (!strcmp(key, "baro_rate")) { a->rate = jnum(j); a->hasRate = 1; }
    else if (!strcmp(key, "lat")) { a->lat = jnum(j); haveLat = 1; }
    else if (!strcmp(key, "lon")) { a->lon = jnum(j); haveLon = 1; }
    else if (!strcmp(key, "seen_pos")) seen = jnum(j);
    else skip_value(j);
    ws(j); if (j->p < j->end && *j->p == ',') j->p++;
  }
  a->t0 = tnow - seen;
  return haveLat && haveLon;
}
int adsb_parse(const char *buf, int len, Aircraft *out, int max, double tnow) {
  J j = { buf, buf + len }; const char *k = NULL;
  for (const char *p = buf; p + 5 < buf + len; p++) { if (!memcmp(p, "\"ac\"", 4)) { k = p + 4; break; } if (p + 10 < buf + len && !memcmp(p, "\"aircraft\"", 10)) { k = p + 10; break; } }
  if (!k) return -1;
  j.p = k; ws(&j); if (j.p < j.end && *j.p == ':') j.p++; ws(&j); if (j.p >= j.end || *j.p != '[') return -1; j.p++;
  int n = 0;
  for (;;) {
    ws(&j); if (j.p >= j.end || *j.p == ']') break;
    Aircraft a; const char *before = j.p;
    if (parse_aircraft(&j, &a, tnow) && n < max) out[n++] = a;
    ws(&j); if (j.p < j.end && *j.p == ',') j.p++;
    if (j.p == before) break;   // no progress: stop rather than loop forever on bad input
  }
  return n;
}
int adsb_load_fixture(const char *path, Aircraft *out, int max) {
  FILE *f = fopen(path, "rb"); if (!f) return -1; fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  char *b = malloc(n + 1); if (!b) { fclose(f); return -1; } fread(b, 1, n, f); fclose(f); b[n] = 0;
  int c = adsb_parse(b, (int)n, out, max, fw_now()); free(b); return c;
}

/* ---- the network side ------------------------------------------------------------------------------------ */
int fw_http_get(const wchar_t *host, const wchar_t *path, char **out, int *outLen, int *status) {   // also used by the update check
  *out = NULL; *outLen = 0; *status = 0; int ok = 0;
  HINTERNET s = WinHttpOpen(L"FlightWall/1.3 (free hobby wallpaper app; about one request every 10 s)", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0);
  if (!s) s = WinHttpOpen(L"FlightWall/1.3 (free hobby wallpaper app; about one request every 10 s)", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
  if (!s) return 0;
  WinHttpSetTimeouts(s, 6000, 6000, 10000, 15000);   // adsb.lol is sometimes slow (8 s seen), so wait rather than give up on it
  HINTERNET c = WinHttpConnect(s, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
  HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : NULL;
  if (r && WinHttpSendRequest(r, NULL, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(r, NULL)) {
    DWORD sc = 0, sz = sizeof sc; WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &sc, &sz, NULL); *status = (int)sc;
    int cap = 1 << 18, len = 0; char *buf = malloc(cap);
    for (; buf;) { DWORD avail = 0; if (!WinHttpQueryDataAvailable(r, &avail) || !avail) break;
      if (len + (int)avail + 1 > cap) { if (cap >= (8 << 20)) break; cap *= 2; char *nb = realloc(buf, cap); if (!nb) break; buf = nb; }
      DWORD got = 0; if (!WinHttpReadData(r, buf + len, avail, &got) || !got) break; len += got; }
    if (buf) { buf[len] = 0; *out = buf; *outLen = len; ok = sc == 200; if (!ok) { free(buf); *out = NULL; } }
  }
  if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); WinHttpCloseHandle(s);
  return ok;
}

static CRITICAL_SECTION cs; static int csInit;
static Aircraft cur[MAX_AC]; static int curN; static AdsbStatus st;
static volatile int stopFlag, pausedFlag; static HANDLE thr, wake;
static double qLat, qLon; static int qNm, qRefresh;
// Free community feeds, in the order we ask them. Read from their own pages on 28 Nov 2026:
//  adsb.fi    personal, non-commercial use; must cite adsb.fi and link its home page; 1 request/s per IP, no daily cap.
//  adsb.lol   ODbL; without a key only 500 requests/day per IP (we keep to 400), so it is the backup, not the main source.
// airplanes.live is not used: it answers 403 to this program and its terms could not be read.
static const struct { const wchar_t *host; const wchar_t *fmt; const char *name; int dailyCap; } SOURCES[] = {
  { L"opendata.adsb.fi", L"/api/v3/lat/%.4f/lon/%.4f/dist/%d", "adsb.fi", 0 },
  { L"api.adsb.lol", L"/v2/point/%.4f/%.4f/%d", "adsb.lol", 400 } };
#define NSOURCES 2
static ULONGLONG coolUntil[NSOURCES]; static int usedToday[NSOURCES]; static long usedDay[NSOURCES];   // a source that says no is left alone for a while

static DWORD WINAPI worker(LPVOID arg) {
  (void)arg; static Aircraft tmp[MAX_AC];
  while (!stopFlag) {
    if (!pausedFlag) {
      int got = -1; const char *used = ""; char err[160] = ""; int failed = 0; ULONGLONG nowMs = GetTickCount64(); long day = (long)(time(NULL) / 86400);
      for (int s = 0; s < NSOURCES && got < 0; s++) {
        char why[40] = "";
        if (usedDay[s] != day) { usedDay[s] = day; usedToday[s] = 0; }
        if (nowMs < coolUntil[s]) snprintf(why, sizeof why, "resting");
        else if (SOURCES[s].dailyCap && usedToday[s] >= SOURCES[s].dailyCap) snprintf(why, sizeof why, "daily limit reached");
        else {
          wchar_t path[96]; swprintf(path, 96, SOURCES[s].fmt, qLat, qLon, qNm); char *buf; int len, status; usedToday[s]++;
          if (fw_http_get(SOURCES[s].host, path, &buf, &len, &status)) { got = adsb_parse(buf, len, tmp, MAX_AC, fw_now()); free(buf); if (got >= 0) { used = SOURCES[s].name; break; } snprintf(why, sizeof why, "unreadable reply"); coolUntil[s] = nowMs + 20000; }
          else if (status) { snprintf(why, sizeof why, "HTTP %d", status); coolUntil[s] = nowMs + ((status == 429 || status == 403) ? 15 * 60 * 1000 : 20000); }   // told to stop: stay away, do not hammer
          else { snprintf(why, sizeof why, "no answer"); coolUntil[s] = nowMs + 20000; }
        }
        size_t L = strlen(err); snprintf(err + L, sizeof err - L, "%s%s %s", failed++ ? ", " : "", SOURCES[s].name, why);   // every source's reason, not just the last one's
      }
      EnterCriticalSection(&cs);
      if (got >= 0) { memcpy(cur, tmp, sizeof(Aircraft) * got); curN = got; st.ok = 1; st.count = got; st.seq++; st.lastOk = fw_now(); strncpy(st.source, used, sizeof st.source - 1); st.error[0] = 0; }
      else { st.ok = 0; strncpy(st.error, err, sizeof st.error - 1); }
      LeaveCriticalSection(&cs);
    }
    { static int fails; fails = st.ok ? 0 : fails + 1; int wait = qRefresh << (fails > 3 ? 3 : fails); if (wait > 60) wait = 60; if (wait < qRefresh) wait = qRefresh;   // slow down while nothing answers
      WaitForSingleObject(wake, wait * 1000); }   // sleeps until the next request, or until asked to go now / stop
  }
  return 0;
}
void adsb_start(double lat, double lon, int radiusNm, int refreshS) {
  if (!csInit) { InitializeCriticalSection(&cs); csInit = 1; }
  adsb_stop();
  qLat = lat; qLon = lon; qNm = radiusNm < 5 ? 5 : (radiusNm > 250 ? 250 : radiusNm); qRefresh = refreshS < 8 ? 8 : refreshS;
  EnterCriticalSection(&cs); curN = 0; memset(&st, 0, sizeof st); strcpy(st.error, "connecting..."); LeaveCriticalSection(&cs);
  stopFlag = 0; wake = CreateEventA(NULL, FALSE, FALSE, NULL); thr = CreateThread(NULL, 0, worker, NULL, 0, NULL);
}
void adsb_stop(void) { if (!thr) return; stopFlag = 1; SetEvent(wake); WaitForSingleObject(thr, 15000); CloseHandle(thr); CloseHandle(wake); thr = NULL; wake = NULL; }
void adsb_set_paused(int p) { pausedFlag = p; if (!p && wake) SetEvent(wake); }
void adsb_refresh_now(void) { if (wake) SetEvent(wake); }
int adsb_snapshot(Aircraft *out, int max, AdsbStatus *s) {
  if (!csInit) return 0; EnterCriticalSection(&cs);
  int n = curN < max ? curN : max; memcpy(out, cur, sizeof(Aircraft) * n); if (s) *s = st; LeaveCriticalSection(&cs); return n;
}
