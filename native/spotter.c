#include "spotter.h"
#include "names.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

#define MAXSEEN 4096
typedef struct { char hex[8], pfx[4], type[8]; int hour; } Seen;
typedef struct { char flight[10]; double v; int ok; } Rec;
static char dirPath[MAX_PATH]; static double homeLat, homeLon; static int homeR = 25;
static long fake; static int dirty; static long lastDay = -1;
static Seen seen[MAXSEEN]; static int nseen; static int slot[MAXSEEN * 2];   // slot: open-addressing table of indexes into seen, -1 = empty
static int hourN[24];
static struct { char t[8]; int n; } types[128]; static int ntypes;
static struct { char p[4]; int n; } pfxs[160]; static int npfx;
static Rec hi, fast, near_;
static char dayStr[16];

static time_t clock_now(void) { return fake ? (time_t)fake : time(NULL); }
static void day_of(time_t t, char *out, size_t n, int *hour) { struct tm tmv; localtime_s(&tmv, &t); snprintf(out, n, "%04d-%02d-%02d", tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday); if (hour) *hour = tmv.tm_hour; }
static unsigned hash_hex(const char *s) { unsigned h = 2166136261u; for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u; return h; }
static void clear_today(void) { nseen = ntypes = npfx = 0; memset(hourN, 0, sizeof hourN); memset(&hi, 0, sizeof hi); memset(&fast, 0, sizeof fast); memset(&near_, 0, sizeof near_); for (int i = 0; i < MAXSEEN * 2; i++) slot[i] = -1; dirty = 0; }
static int find_seen(const char *hex) { unsigned h = hash_hex(hex) % (MAXSEEN * 2); for (int k = 0; k < MAXSEEN * 2; k++) { int s = slot[(h + k) % (MAXSEEN * 2)]; if (s < 0) return -(int)((h + k) % (MAXSEEN * 2)) - 1; if (!strcmp(seen[s].hex, hex)) return s; } return -1; }
static void count_type(const char *t) { if (!t[0]) return; for (int i = 0; i < ntypes; i++) if (!strcmp(types[i].t, t)) { types[i].n++; return; } if (ntypes < 128) { snprintf(types[ntypes].t, sizeof types[0].t, "%s", t); types[ntypes++].n = 1; } }
static void count_pfx(const char *p) { if (!p[0]) return; for (int i = 0; i < npfx; i++) if (!strcmp(pfxs[i].p, p)) { pfxs[i].n++; return; } if (npfx < 160) { snprintf(pfxs[npfx].p, sizeof pfxs[0].p, "%s", p); pfxs[npfx++].n = 1; } }
static void airline_prefix(const char *flight, char *out) { out[0] = 0; if (flight[0] >= 'A' && flight[0] <= 'Z' && flight[1] >= 'A' && flight[1] <= 'Z' && flight[2] >= 'A' && flight[2] <= 'Z' && flight[3] >= '0' && flight[3] <= '9') { memcpy(out, flight, 3); out[3] = 0; } }
static void add_seen(const char *hex, const char *pfx, const char *type, int hour) {   // also used when reloading from disk: the counters are rebuilt from the list
  int f = find_seen(hex); if (f >= 0 || nseen >= MAXSEEN) return; int at = -f - 1;
  snprintf(seen[nseen].hex, sizeof seen[0].hex, "%s", hex); snprintf(seen[nseen].pfx, sizeof seen[0].pfx, "%s", pfx); snprintf(seen[nseen].type, sizeof seen[0].type, "%s", type); seen[nseen].hour = hour;
  slot[at] = nseen++; if (hour >= 0 && hour < 24) hourN[hour]++; count_type(type); count_pfx(pfx); }
static void path_of(const char *name, char *out, size_t n) { snprintf(out, n, "%s\\%s", dirPath, name); }

static void load_today(void) {
  char p[MAX_PATH]; path_of("spotter-today.dat", p, sizeof p); FILE *f = fopen(p, "r"); if (!f) return; char line[200]; char saved[16] = "";
  if (fgets(line, sizeof line, f) && !strncmp(line, "D ", 2)) sscanf(line + 2, "%15s", saved);
  if (strcmp(saved, dayStr)) { fclose(f); return; }   // an older day: its summary line is already in spotter.txt
  while (fgets(line, sizeof line, f)) { char hex[8] = "", pfx[8] = "", type[10] = "", fl[12] = ""; int hour = -1; double v = 0;
    if (line[0] == 'P') { int n = sscanf(line + 2, "%7s %7s %9s %d", hex, pfx, type, &hour); if (n >= 1) { if (!strcmp(pfx, "-")) pfx[0] = 0; if (!strcmp(type, "-")) type[0] = 0; add_seen(hex, pfx, type, hour); } }
    else if (line[0] == 'H' || line[0] == 'F' || line[0] == 'N') { if (sscanf(line + 2, "%11s %lf", fl, &v) == 2) { Rec *r = line[0] == 'H' ? &hi : line[0] == 'F' ? &fast : &near_; snprintf(r->flight, sizeof r->flight, "%s", fl); r->v = v; r->ok = 1; } } }
  fclose(f);
}
static int save_today(void) {
  char p[MAX_PATH], tmp[MAX_PATH]; path_of("spotter-today.dat", p, sizeof p); snprintf(tmp, sizeof tmp, "%s.tmp", p); FILE *f = fopen(tmp, "w"); if (!f) return 0;
  fprintf(f, "D %s\n", dayStr);
  for (int i = 0; i < nseen; i++) fprintf(f, "P %s %s %s %d\n", seen[i].hex, seen[i].pfx[0] ? seen[i].pfx : "-", seen[i].type[0] ? seen[i].type : "-", seen[i].hour);
  if (hi.ok) fprintf(f, "H %s %.0f\n", hi.flight[0] ? hi.flight : "-", hi.v); if (fast.ok) fprintf(f, "F %s %.0f\n", fast.flight[0] ? fast.flight : "-", fast.v); if (near_.ok) fprintf(f, "N %s %.1f\n", near_.flight[0] ? near_.flight : "-", near_.v);
  int ok = fclose(f) == 0; if (ok) { remove(p); ok = rename(tmp, p) == 0; } return ok;
}
static const char *airline_of(const char *pfx, char *buf, size_t n) { char cs[8]; snprintf(cs, sizeof cs, "%s1", pfx); const char *nm = airline_name(cs); snprintf(buf, n, "%s", nm ? nm : pfx); return buf; }
static void summary_line(char *out, size_t n) {
  int best = -1, bestT = -1, worstT = -1, bh = -1; for (int i = 0; i < npfx; i++) if (best < 0 || pfxs[i].n > pfxs[best].n) best = i;
  for (int i = 0; i < ntypes; i++) { if (bestT < 0 || types[i].n > types[bestT].n) bestT = i; if (worstT < 0 || types[i].n < types[worstT].n) worstT = i; }
  for (int h = 0; h < 24; h++) if (hourN[h] && (bh < 0 || hourN[h] > hourN[bh])) bh = h;
  char b[200] = "", t[80]; snprintf(out, n, "%d aircraft, %d airlines, %d types", nseen, npfx, ntypes);
  if (bh >= 0) { snprintf(t, sizeof t, " | busiest hour %02d:00 (%d)", bh, hourN[bh]); strncat(out, t, n - strlen(out) - 1); }
  if (hi.ok) { snprintf(t, sizeof t, " | highest FL%03d %s", (int)(hi.v / 100), hi.flight); strncat(out, t, n - strlen(out) - 1); }
  if (fast.ok) { snprintf(t, sizeof t, " | fastest %.0f kt %s", fast.v, fast.flight); strncat(out, t, n - strlen(out) - 1); }
  if (near_.ok) { snprintf(t, sizeof t, " | closest %.0f km %s", near_.v, near_.flight); strncat(out, t, n - strlen(out) - 1); }
  if (best >= 0) { snprintf(t, sizeof t, " | most seen airline %s (%d)", airline_of(pfxs[best].p, b, sizeof b), pfxs[best].n); strncat(out, t, n - strlen(out) - 1); }
  if (bestT >= 0) { snprintf(t, sizeof t, " | most seen type %s (%d)", types[bestT].t, types[bestT].n); strncat(out, t, n - strlen(out) - 1); }
  if (worstT >= 0 && ntypes >= 4) { snprintf(t, sizeof t, ", least common %s (%d)", types[worstT].t, types[worstT].n); strncat(out, t, n - strlen(out) - 1); }
}
static int write_history(void) {   // spotter.txt: one line per day, newest last, the last 120 days; today's line is replaced each time
  char p[MAX_PATH], tmp[MAX_PATH]; path_of("spotter.txt", p, sizeof p); snprintf(tmp, sizeof tmp, "%s.tmp", p);
  static char lines[120][420]; int nl = 0; FILE *f = fopen(p, "r");
  if (f) { char l[420]; while (fgets(l, sizeof l, f) && nl < 119) { size_t L = strlen(l); while (L && (l[L - 1] == '\n' || l[L - 1] == '\r')) l[--L] = 0; if (strncmp(l, dayStr, 10) && L > 10) snprintf(lines[nl++], sizeof lines[0], "%s", l); } fclose(f); }
  if (nseen > 0) { char s[360]; summary_line(s, sizeof s); snprintf(lines[nl++], sizeof lines[0], "%s  %s", dayStr, s); }
  f = fopen(tmp, "w"); if (!f) return 0;
  if (nl == 0) fprintf(f, "FlightWall sightings: one line per day, kept on this PC only. Delete this file any time.\n");
  for (int i = 0; i < nl; i++) fprintf(f, "%s\n", lines[i]);
  int ok = fclose(f) == 0; if (ok) { remove(p); ok = rename(tmp, p) == 0; } return ok;
}

void spotter_set_clock(long t) { fake = t; }
void spotter_init(const char *dir) { snprintf(dirPath, sizeof dirPath, "%s", dir); clear_today(); int h; day_of(clock_now(), dayStr, sizeof dayStr, &h); lastDay = 0; load_today(); dirty = 0; }
void spotter_set_home(double lat, double lon, int radiusKm) { homeLat = lat; homeLon = lon; homeR = radiusKm; }
int spotter_count(void) { return nseen; }
int spotter_flush(void) { if (!dirty) return 1; int ok = save_today() && write_history(); if (ok) dirty = 0; return ok; }
void spotter_feed(const Aircraft *ac, int n) {
  char today[16]; int hour; day_of(clock_now(), today, sizeof today, &hour);
  if (strcmp(today, dayStr)) { dirty = dirty || nseen > 0; spotter_flush(); clear_today(); snprintf(dayStr, sizeof dayStr, "%s", today); }   // a new day: write yesterday's line, start again
  for (int i = 0; i < n; i++) { const Aircraft *a = &ac[i]; if (a->ground || !a->hex[0]) continue;
    double dl = a->lon - homeLon; if (dl > 180) dl -= 360; if (dl < -180) dl += 360;   // across the 180 degree line the short way round
    double dx = dl * 111.32 * cos(homeLat * 3.14159265358979 / 180), dy = (a->lat - homeLat) * 110.57, km = sqrt(dx * dx + dy * dy);
    if (km > homeR) continue;
    char pfx[4]; airline_prefix(a->flight, pfx); int before = nseen; add_seen(a->hex, pfx, a->type, hour); if (nseen != before) dirty = 1;
    const char *fl = a->flight[0] ? a->flight : a->hex;
    if (a->hasAlt && a->alt > 0 && (!hi.ok || a->alt > hi.v)) { hi.ok = 1; hi.v = a->alt; snprintf(hi.flight, sizeof hi.flight, "%s", fl); dirty = 1; }
    if (a->hasGs && (!fast.ok || a->gs > fast.v)) { fast.ok = 1; fast.v = a->gs; snprintf(fast.flight, sizeof fast.flight, "%s", fl); dirty = 1; }
    if (!near_.ok || km < near_.v) { near_.ok = 1; near_.v = km; snprintf(near_.flight, sizeof near_.flight, "%s", fl); dirty = 1; } }
}
void spotter_summary(char *out, int n) {
  if (nseen == 0) { snprintf(out, n, "Nothing seen yet today.\n\nThe list counts aircraft in flight inside your circle while FlightWall is drawing."); return; }
  char s[360]; summary_line(s, sizeof s); char *p = s; char *cut; int len = 0; out[0] = 0;
  while (p && *p) { cut = strstr(p, " | "); char part[120]; if (cut) { size_t L = (size_t)(cut - p); if (L >= sizeof part) L = sizeof part - 1; memcpy(part, p, L); part[L] = 0; p = cut + 3; } else { snprintf(part, sizeof part, "%s", p); p = NULL; }
    len += snprintf(out + len, n - len, "%s%s", len ? "\n" : "", part); if (len >= n - 1) break; }
  snprintf(out + len, n - len, "\n\nKept in spotter.txt next to the program. Counts aircraft in flight inside your circle while FlightWall is drawing.");
}
