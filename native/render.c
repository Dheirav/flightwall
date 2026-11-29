#include "render.h"
#include "names.h"
#include "route.h"
#include "world.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979
typedef struct { uint32_t bg, land, coast, label, hud, ring, wave, hot, alt[5]; } Theme;   // all BGR, as GDI wants them
#define RGBX(r, g, b) ((uint32_t)((r) | ((g) << 8) | ((b) << 16)))
static const char *THEME_NAMES[] = { "dark", "amber", "green", "mono", "cb", "paper", "ocean", "sunset", "neon" };
#define NTHEMES 9
static const char *THEME_LABELS[] = { "Dark blue", "Amber", "Green radar", "Mono (grey)", "Colour-blind safe", "Paper (light)", "Ocean", "Sunset", "Neon" };   // what the tray menu and the settings window call them
static const Theme THEMES[] = {
  { RGBX(7, 10, 15),  RGBX(34, 44, 58),  RGBX(78, 102, 132), RGBX(200, 208, 220), RGBX(135, 147, 165), RGBX(38, 54, 76),  RGBX(30, 46, 70),  RGBX(255, 255, 255), { RGBX(110, 120, 138), RGBX(255, 155, 61),  RGBX(255, 210, 61),  RGBX(91, 224, 192),  RGBX(124, 196, 255) } },
  { RGBX(10, 8, 5),   RGBX(48, 34, 16),  RGBX(110, 80, 36),  RGBX(255, 224, 168), RGBX(168, 134, 80),  RGBX(70, 50, 22),  RGBX(54, 40, 18),  RGBX(255, 250, 235), { RGBX(120, 102, 72),  RGBX(255, 122, 42),  RGBX(255, 166, 61),  RGBX(255, 210, 122), RGBX(255, 240, 200) } },
  { RGBX(4, 10, 6),   RGBX(20, 44, 30),  RGBX(48, 120, 76),  RGBX(156, 255, 180), RGBX(79, 165, 106),  RGBX(26, 66, 42),  RGBX(20, 54, 34),  RGBX(235, 255, 240), { RGBX(70, 100, 82),   RGBX(120, 200, 100), RGBX(170, 240, 110), RGBX(120, 255, 170), RGBX(210, 255, 220) } },
  { RGBX(10, 10, 10), RGBX(36, 36, 36),  RGBX(88, 88, 88),   RGBX(225, 225, 225), RGBX(136, 136, 136), RGBX(52, 52, 52),  RGBX(40, 40, 40),  RGBX(255, 255, 255), { RGBX(100, 100, 100), RGBX(150, 150, 150), RGBX(185, 185, 185), RGBX(220, 220, 220), RGBX(255, 255, 255) } },
  { RGBX(7, 10, 15),  RGBX(34, 44, 58),  RGBX(78, 102, 132), RGBX(200, 208, 220), RGBX(135, 147, 165), RGBX(38, 54, 76),  RGBX(30, 46, 70),  RGBX(255, 255, 255), { RGBX(110, 120, 138), RGBX(213, 94, 0),    RGBX(240, 228, 66),  RGBX(86, 180, 233),  RGBX(204, 121, 167) } },
  // paper: a light theme for bright desktops (text 13:1 and the plane colours at least 3.9:1 against the background)
  { RGBX(246, 243, 236), RGBX(232, 227, 216), RGBX(160, 150, 128), RGBX(34, 38, 46),    RGBX(88, 92, 102),   RGBX(222, 216, 203), RGBX(228, 222, 210), RGBX(0, 0, 0),       { RGBX(122, 122, 122), RGBX(176, 64, 0),   RGBX(138, 92, 0),   RGBX(0, 112, 92),   RGBX(24, 84, 196) } },
  { RGBX(3, 12, 26),     RGBX(14, 40, 66),    RGBX(52, 112, 156),  RGBX(196, 226, 246), RGBX(110, 160, 196), RGBX(18, 50, 80),    RGBX(14, 42, 70),    RGBX(255, 255, 255), { RGBX(90, 120, 146),  RGBX(255, 176, 64), RGBX(255, 226, 96), RGBX(96, 232, 214), RGBX(150, 214, 255) } },
  { RGBX(16, 8, 22),     RGBX(46, 24, 52),    RGBX(122, 70, 110),  RGBX(255, 224, 214), RGBX(184, 138, 160), RGBX(60, 32, 64),    RGBX(50, 26, 56),    RGBX(255, 255, 255), { RGBX(128, 100, 128), RGBX(255, 112, 92), RGBX(255, 170, 84), RGBX(255, 214, 120), RGBX(255, 160, 224) } },
  { RGBX(4, 4, 10),      RGBX(20, 18, 40),    RGBX(96, 84, 200),   RGBX(230, 230, 255), RGBX(150, 150, 210), RGBX(30, 26, 64),    RGBX(24, 20, 50),    RGBX(255, 255, 255), { RGBX(100, 100, 140), RGBX(255, 60, 180), RGBX(255, 230, 0),  RGBX(0, 255, 160),  RGBX(0, 210, 255) } },
};
static const Theme *T = &THEMES[0];
static uint32_t mixc(uint32_t a, uint32_t b, double t) { if (t < 0) t = 0; if (t > 1) t = 1;
  int ar = a & 255, ag = (a >> 8) & 255, ab = (a >> 16) & 255, br = b & 255, bg = (b >> 8) & 255, bb = (b >> 16) & 255;
  return RGBX((int)(ar + (br - ar) * t), (int)(ag + (bg - ag) * t), (int)(ab + (bb - ab) * t)); }

static int W_, H_, cols, rows, cw, ch, fontPx;
static HFONT font; static HBRUSH bgBrush;
static double kmPerCol, kmPerRow, cosLat0, homeX, homeY;
static char *bch; static uint32_t *bcol; static uint8_t *landMask;     // the map that never changes between data updates
static char *gch; static uint32_t *gcol; static uint8_t *occ;          // the frame being built
static char *pch; static uint32_t *pcol;                               // what is on screen right now
static int *seaIdx, nsea, queryNm, fullNext = 1;
// The airport shown in close-up (the one nearest the centre that we have runways for), and where that close-up sits on screen.
static int boardOn, boardX, hoverPx = -1, hoverPy = -1, lastHoverAc = -1;   // the flight board down the right side, and the mouse
typedef struct { char hex[8]; int x, y, w, h, ox, oy; } LabelRect; static LabelRect labRect[MAX_AC]; static int nLabRect;   // ox, oy: where the text sits relative to its plane
static LabelRect holdRect; static int holdOn; static char lastHoverHex[8];   // the spot where a hovered plane's short label was: its grown label may jump to the other side of the plane, and the mouse must not lose it then   // where each plane's text went last frame, so the mouse can pick a plane by its name too
static int focusAp = -1, nfr; static const WorldRunway *fr[10];   // the airport nearest the centre, drawn on the map itself
static RECT dirty[700]; static int ndirty;
typedef struct { int x, y; char text[8]; int major; } Stat; static Stat *apList; static int napList;
typedef struct { int x, y; const char *name; } CityPos; static CityPos *cityList; static int ncity;

static double dlon(double lon, double centre) { double d = lon - centre; while (d > 180) d -= 360; while (d < -180) d += 360; return d; }   // east-west distance in degrees the short way round, so a map over Fiji or Chukotka does not split at 180
static double near_focus_km(double lat, double lon);
static const char *arr_dep(const Aircraft *a, double lat, double lon);
static void project(double lat, double lon, double *cx, double *cy) {
  double dx = dlon(lon, cfg.lon) * 111.32 * cosLat0, dy = (lat - cfg.lat) * 110.57;
  *cx = homeX + dx / kmPerCol; *cy = homeY - dy / kmPerRow;   // homeX is the middle of the part of the screen the board leaves free
}
static unsigned hash2(int x, int y, int k) { unsigned h = (unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)k * 83492791u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return h; }

/* ---- the land, filled row by row ------------------------------------------------------------------------- */
static double near_focus_km(double lat, double lon) { if (focusAp < 0) return 1e9; const WorldAirport *ap = &WORLD_AIRPORTS[focusAp]; double dx = dlon(lon, ap->lon) * 111.32 * cos(ap->lat * PI / 180), dy = (lat - ap->lat) * 110.57; return sqrt(dx * dx + dy * dy); }
static const char *arr_dep(const Aircraft *a, double lat, double lon) {   // low and close to the drawn airport: coming or going
  if (focusAp < 0 || a->ground || !a->hasAlt || a->alt >= 6000 || !a->hasRate || near_focus_km(lat, lon) >= 18) return NULL; return a->rate < -300 ? "ARR" : a->rate > 300 ? "DEP" : NULL; }
static int route_fits_airport(const Aircraft *a, double lat, double lon, const RouteInfo *ro) {   // a plane landing or taking off here must have this airport at one end of its route
  if (!arr_dep(a, lat, lon) || focusAp < 0) return 1; const char *iata = WORLD_AIRPORTS[focusAp].iata; return !strcmp(ro->from.iata, iata) || !strcmp(ro->to.iata, iata); }

// Which runway is in use. A low plane close to the drawn airport that is lined up with a runway (within 2 km of its centre line, flying along it)
// tells us which end is being used, and for what. An end counts for 20 minutes after the last plane was seen on it.
typedef struct { char id[4]; int dep; double at; } RwUse; static RwUse rwUse[24]; static int nRwUse;
static double angdiff(double a, double b) { double d = fmod(fabs(a - b), 360.0); return d > 180 ? 360 - d : d; }
static void runway_seen(const Aircraft *a, double lat, double lon, double now) {
  const char *tag = arr_dep(a, lat, lon); if (!tag || !a->hasTrack) return; int dep = tag[0] == 'D'; const char *bestId = NULL; double bestCross = 1e9;
  for (int k = 0; k < nfr; k++) { const WorldRunway *r = fr[k];
    double la1 = r->lat1 / 1e5, lo1 = r->lon1 / 1e5, la2 = r->lat2 / 1e5, lo2 = r->lon2 / 1e5, cl = cos(la1 * PI / 180);
    double ux = dlon(lo2, lo1) * 111.32 * cl, uy = (la2 - la1) * 110.57, len = sqrt(ux * ux + uy * uy); if (len < 0.3) continue; ux /= len; uy /= len;
    double px = dlon(lon, lo1) * 111.32 * cl, py = (lat - la1) * 110.57, along = px * ux + py * uy, cross = fabs(px * uy - py * ux);
    if (cross > 2.0 || along < -20 || along > len + 20 || cross >= bestCross) continue;
    double rb = atan2(ux, uy) * 180 / PI; const char *id = angdiff(a->track, rb) < 25 ? r->le : angdiff(a->track, rb + 180) < 25 ? r->he : NULL;   // flying from the "le" end towards the "he" end means runway le is in use
    if (id && id[0]) { bestId = id; bestCross = cross; } }
  if (!bestId) return;
  for (int i = 0; i < nRwUse; i++) if (rwUse[i].dep == dep && !strcmp(rwUse[i].id, bestId)) { rwUse[i].at = now; return; }
  int slot = nRwUse < 24 ? nRwUse++ : 0; if (nRwUse == 24) { double oldest = 1e18; for (int i = 0; i < 24; i++) if (rwUse[i].at < oldest) { oldest = rwUse[i].at; slot = i; } }
  snprintf(rwUse[slot].id, sizeof rwUse[slot].id, "%s", bestId); rwUse[slot].dep = dep; rwUse[slot].at = now;
}
static int runway_text(double now, char *out, size_t n) {   // "ARR 25R  DEP 07": the ends used in the last 20 minutes, newest first, two of each at most
  out[0] = 0; int total = 0;
  for (int dep = 0; dep < 2; dep++) { char part[40] = ""; int shown = 0; int used[24] = { 0 };
    for (; shown < 2; shown++) { int best = -1; for (int i = 0; i < nRwUse; i++) if (!used[i] && rwUse[i].dep == dep && now - rwUse[i].at < 1200 && (best < 0 || rwUse[i].at > rwUse[best].at)) best = i;
      if (best < 0) break; used[best] = 1; size_t L = strlen(part); snprintf(part + L, sizeof part - L, " %s", rwUse[best].id); }
    if (shown) { size_t L = strlen(out); snprintf(out + L, n - L, "%s%s%s", L ? "  " : "", dep ? "DEP" : "ARR", part); total += shown; } }
  return total;
}
// A squawk of 7700, 7600 or 7500 is how a pilot tells air traffic control something is wrong. It is also sometimes set by mistake or in training, so we say what the code means and no more.
static double rel_lum_bg(void) { double v[3] = { (T->bg & 255) / 255.0, ((T->bg >> 8) & 255) / 255.0, ((T->bg >> 16) & 255) / 255.0 }, l = 0; static const double w[3] = { 0.2126, 0.7152, 0.0722 }; for (int i = 0; i < 3; i++) l += w[i] * v[i]; return l; }   // rough brightness of the background
static int is_emergency(const Aircraft *a) { return !a->ground && squawk_meaning(a->squawk) != NULL; }   // a parked plane with a stuck code is not an emergency in the air
static uint32_t alert_col(double now) { uint32_t red = rel_lum_bg() > 0.5 ? RGBX(190, 0, 0) : RGBX(255, 64, 64); return ((int)(now * 1.6)) & 1 ? red : mixc(T->bg, red, 0.75); }   // blinks between full and dim; a darker red on light themes
static int cmpf(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
static void build_land(void) {
  memset(landMask, 0, (size_t)cols * rows);
  double halfLat = rows * kmPerRow / 2 / 110.57 + 0.3, halfLon = cols * kmPerCol / 2 / (111.32 * cosLat0) + 0.3;
  double la0 = cfg.lat - halfLat, la1 = cfg.lat + halfLat;
  for (int r = 0; r < WORLD_LAND_NRINGS; r++) {
    const WorldRing *g = &WORLD_LAND_RINGS[r];
    double rlo0 = g->x0 / 65535.0 * 360 - 180, rlo1 = g->x1 / 65535.0 * 360 - 180, rla0 = g->y0 / 65535.0 * 180 - 90, rla1 = g->y1 / 65535.0 * 180 - 90;
    if (fabs(dlon((rlo0 + rlo1) / 2, cfg.lon)) > (rlo1 - rlo0) / 2 + halfLon || rla1 < la0 || rla0 > la1) continue;
    int n = g->count; float *px = malloc(sizeof(float) * n * 3); if (!px) continue; float *py = px + n, *xs = py + n; float ymin = 1e9f, ymax = -1e9f;
    for (int i = 0; i < n; i++) { double lon = WORLD_LAND_PTS[(g->start + i) * 2] / 65535.0 * 360 - 180, lat = WORLD_LAND_PTS[(g->start + i) * 2 + 1] / 65535.0 * 180 - 90, x, y;
      project(lat, lon, &x, &y); px[i] = (float)x; py[i] = (float)y; if (y < ymin) ymin = (float)y; if (y > ymax) ymax = (float)y; }
    int r0 = (int)floorf(ymin); if (r0 < 0) r0 = 0; int r1 = (int)ceilf(ymax); if (r1 > rows - 1) r1 = rows - 1;
    for (int row = r0; row <= r1; row++) { float yc = row + 0.5f; int k = 0;
      for (int i = 0; i + 1 < n; i++) { float y0 = py[i], y1 = py[i + 1]; if ((y0 <= yc && y1 > yc) || (y1 <= yc && y0 > yc)) xs[k++] = px[i] + (yc - y0) * (px[i + 1] - px[i]) / (y1 - y0); }
      qsort(xs, k, sizeof(float), cmpf);
      for (int i = 0; i + 1 < k; i += 2) { int c0 = (int)ceilf(xs[i] - 0.5f), c1 = (int)floorf(xs[i + 1] - 0.5f); if (c0 < 0) c0 = 0; if (c1 > cols - 1) c1 = cols - 1; for (int c = c0; c <= c1; c++) landMask[row * cols + c] = 1; } }
    free(px);
  }
}

/* ---- text placed on the grid, refusing to overlap what is already there ------------------------------------ */
static int free_span(int x, int y, int len) { if (y < 0 || y >= rows || x < 0 || x + len > cols) return 0; for (int i = 0; i < len; i++) if (occ[y * cols + x + i]) return 0; return 1; }
static void put_text(int x, int y, const char *s, uint32_t col) { for (int i = 0; s[i]; i++) { int c = x + i; if (y < 0 || y >= rows || c < 0 || c >= cols) continue; gch[y * cols + c] = s[i]; gcol[y * cols + c] = col; occ[y * cols + c] = 1; } }
static int place_text(int x, int y, const char *s, uint32_t col) { int len = (int)strlen(s); if (!free_span(x, y, len)) return 0; put_text(x, y, s, col); return 1; }
static void put_char(int x, int y, char c, uint32_t col, int mark) { if (x < 0 || x >= cols || y < 0 || y >= rows) return; gch[y * cols + x] = c; gcol[y * cols + x] = col; if (mark) occ[y * cols + x] = 1; }
static void put_line(double x0, double y0, double x1, double y1, char c, uint32_t col, int mark) {   // a solid line of one character between two cells
  double dx = x1 - x0, dy = y1 - y0; int n = (int)ceil(fmax(fabs(dx), fabs(dy)) * 2.5); if (n < 1) n = 1; for (int i = 0; i <= n; i++) put_char((int)floor(x0 + dx * i / n), (int)floor(y0 + dy * i / n), c, col, mark); }
static void soft_char(int x, int y, char c, uint32_t col) { if (x < 0 || x >= cols || y < 1 || y >= rows - 1 || occ[y * cols + x]) return; gch[y * cols + x] = c; gcol[y * cols + x] = col; }

static int altBand(const Aircraft *a) { if (a->ground) return 0; if (!a->hasAlt) return 2; return a->alt < 5000 ? 1 : a->alt < 15000 ? 2 : a->alt < 30000 ? 3 : 4; }
static char arrow(double trk) { static const char A[] = "^/>\\v/<\\"; int s = (int)floor((trk + 22.5) / 45.0); s = ((s % 8) + 8) % 8; return A[s]; }

/* ---- per-plane memory: where it has been, and when it first appeared ------------------------------------------ */
typedef struct { char hex[8]; float lat[10], lon[10]; int n, seen; double first; } Trail;
static Trail trails[900]; static int ntr;
static Trail *find_trail(const char *hex) { for (int k = 0; k < ntr; k++) if (!strcmp(trails[k].hex, hex)) return &trails[k]; return NULL; }
static void ingest(const Aircraft *ac, int n, int seq, double now) {
  for (int i = 0; i < n; i++) {
    Trail *t = find_trail(ac[i].hex);
    if (!t) { if (ntr >= 900) continue; t = &trails[ntr++]; memset(t, 0, sizeof *t); strncpy(t->hex, ac[i].hex, 7); t->first = now; }
    t->seen = seq;
    if (t->n == 0 || fabs(t->lat[t->n - 1] - ac[i].lat) + fabs(t->lon[t->n - 1] - ac[i].lon) > 0.002) {
      if (t->n == 10) { memmove(t->lat, t->lat + 1, 9 * sizeof(float)); memmove(t->lon, t->lon + 1, 9 * sizeof(float)); t->n = 9; }
      t->lat[t->n] = (float)ac[i].lat; t->lon[t->n] = (float)ac[i].lon; t->n++; }
  }
  for (int k = 0; k < ntr;) { if (trails[k].seen < seq - 12) trails[k] = trails[--ntr]; else k++; }
}

/* ---- the static map: land, coast, range rings, and the lists of airports and cities in view -------------------- */
static int cmpPop(const void *a, const void *b) { return WORLD_LABELS[*(const int *)b].pop - WORLD_LABELS[*(const int *)a].pop; }
static void ring_cells(double radiusKm, char c, uint32_t col, int onlyEmpty) {
  for (int y = 1; y < rows - 1; y++) for (int x = 0; x < cols; x++) {
    double dx = (x + 0.5 - homeX) * kmPerCol, dy = (y + 0.5 - homeY) * kmPerRow, d = sqrt(dx * dx + dy * dy); if (d < 1) continue;
    double ex = 0.5 * (kmPerCol * fabs(dx) + kmPerRow * fabs(dy)) / d;   // half the cell's size measured along the radius, so the ring has no gaps
    if (fabs(d - radiusKm) <= ex) { int i = y * cols + x; if (!onlyEmpty || bch[i] == ' ' || bch[i] == '.') { bch[i] = c; bcol[i] = col; } }
  }
}
static void build_static(void) {
  for (int i = 0; i < cols * rows; i++) { bch[i] = ' '; bcol[i] = T->bg; }
  for (int y = 0; y < rows; y++) for (int x = 0; x < cols; x++) { int i = y * cols + x; if (!landMask[i]) continue;
    int coast = (x == 0 || !landMask[i - 1]) || (x == cols - 1 || !landMask[i + 1]) || (y == 0 || !landMask[i - cols]) || (y == rows - 1 || !landMask[i + cols]);
    bch[i] = coast ? ':' : '.'; bcol[i] = coast ? T->coast : T->land; }
  // Range rings at a third, two thirds and the full radius from the centre, each labelled with its distance.
  homeX = boardOn ? boardX / 2.0 : cols / 2.0; homeY = rows / 2.0;   // with the board, the map's centre sits in the middle of what is left of the screen
  for (int k = 1; k <= 3; k++) { double rk = cfg.radiusKm * k / 3.0; ring_cells(rk, '.', T->ring, 0);
    char lab[16]; snprintf(lab, sizeof lab, "%dkm", (int)(rk + 0.5)); int lx = (int)(homeX + rk / kmPerCol) + 1; if (k == 3) lx = (int)(homeX + rk / kmPerCol) - (int)strlen(lab) - 1;
    for (int i = 0; lab[i]; i++) { int x = lx + i, y = (int)homeY + 1; if (x >= 0 && x < cols && y < rows - 1) { bch[y * cols + x] = lab[i]; bcol[y * cols + x] = T->ring; } } }
  // Sea cells that may carry a wave, kept in a list so animating them costs nothing to find.
  nsea = 0; for (int y = 1; y < rows - 1; y++) for (int x = 0; x < cols; x++) { int i = y * cols + x; if (!landMask[i] && bch[i] == ' ') seaIdx[nsea++] = i; }
  // Airports and cities that fall inside the view.
  napList = 0; for (int i = 0; i < WORLD_NAIRPORTS; i++) { const WorldAirport *a = &WORLD_AIRPORTS[i]; if (fabs(a->lat - cfg.lat) > 12 || fabs(dlon(a->lon, cfg.lon)) > 18) continue;
    if (cfg.radiusKm > 300 && a->major < 2) continue; if (cfg.radiusKm > 150 && a->major < 1) continue; double cx, cy; project(a->lat, a->lon, &cx, &cy); int x = (int)cx, y = (int)cy;
    if (x < 1 || x >= cols - 5 || y < 2 || y >= rows - 2) continue; apList[napList].x = x; apList[napList].y = y; strncpy(apList[napList].text, a->iata, 7); apList[napList].major = a->major; napList++; }
  focusAp = -1; nfr = 0;
  if (cfg.radiusKm <= 150) {
    double hl = rows * kmPerRow / 2 / 110.57, hn = cols * kmPerCol / 2 / (111.32 * cosLat0); double best = 1e9;
    for (int a = 0; a < WORLD_NAIRPORTS; a++) { const WorldAirport *ap = &WORLD_AIRPORTS[a]; if (fabs(ap->lat - cfg.lat) > hl || fabs(dlon(ap->lon, cfg.lon)) > hn) continue;
      int has = 0; for (int k = 0; k < WORLD_NRUNWAYS; k++) if (!strcmp(WORLD_RUNWAYS[k].iata, ap->iata)) { has = 1; break; } if (!has) continue;
      double dx = dlon(ap->lon, cfg.lon) * 111.32 * cosLat0, dy = (ap->lat - cfg.lat) * 110.57, d = sqrt(dx * dx + dy * dy) - ap->major * 25; if (d < best) { best = d; focusAp = a; } }
    for (int k = 0; k < WORLD_NRUNWAYS; k++) { const WorldRunway *rw = &WORLD_RUNWAYS[k]; double xa, ya, xb, yb; project(rw->lat1 / 1e5, rw->lon1 / 1e5, &xa, &ya); project(rw->lat2 / 1e5, rw->lon2 / 1e5, &xb, &yb);
      if ((xa < -2 || xa > cols + 2 || ya < 0 || ya > rows) && (xb < -2 || xb > cols + 2 || yb < 0 || yb > rows)) continue;
      uint32_t col = mixc(T->label, T->hot, 0.45); double dx = xb - xa, dy = yb - ya; int n = (int)ceil(fmax(fabs(dx), fabs(dy)) * 2.5); if (n < 1) n = 1;
      for (int i = 0; i <= n; i++) { int x = (int)floor(xa + dx * i / n), y = (int)floor(ya + dy * i / n); if (x >= 0 && x < cols && y >= 1 && y < rows - 1) { bch[y * cols + x] = '#'; bcol[y * cols + x] = col; } }
      if (focusAp >= 0 && !strcmp(rw->iata, WORLD_AIRPORTS[focusAp].iata) && nfr < 10) fr[nfr++] = rw; }
  }
  ncity = 0; { int *idx = malloc(sizeof(int) * WORLD_NLABELS); int ni = 0; if (idx) {
    double hl = rows * kmPerRow / 2 / 110.57 + 0.05, hn = cols * kmPerCol / 2 / (111.32 * cosLat0) + 0.05;   // only places that fall inside the view
    for (int i = 0; i < WORLD_NLABELS; i++) { double la = WORLD_LABELS[i].lat / 1e4, lo = WORLD_LABELS[i].lon / 1e4; if (fabs(la - cfg.lat) < hl && fabs(dlon(lo, cfg.lon)) < hn) idx[ni++] = i; }
    qsort(idx, ni, sizeof(int), cmpPop); int want = rows / 9 + 1;   // a handful of the biggest places; more than that read as clutter
    for (int k = 0; k < ni && ncity < want; k++) { const WorldLabel *p = &WORLD_LABELS[idx[k]]; double cx, cy; project(p->lat / 1e4, p->lon / 1e4, &cx, &cy); int x = (int)cx, y = (int)cy;
      if (x < 1 || x >= cols - 2 || y < 2 || y >= rows - 2) continue; cityList[ncity].x = x; cityList[ncity].y = y; cityList[ncity].name = WORLD_LABEL_NAMES + p->off; ncity++; }
    free(idx); } }
}

void render_setup(HDC dc, int W, int H) {
  render_free(); W_ = W; H_ = H; focusAp = -1; nfr = 0; nRwUse = 0;
  for (int i = 0; i < NTHEMES; i++) if (!_stricmp(cfg.theme, THEME_NAMES[i])) T = &THEMES[i];
  fontPx = cfg.fontPx ? cfg.fontPx : (H / 62 < 10 ? 10 : H / 62);
  font = CreateFontA(-fontPx, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
  HGDIOBJ old = SelectObject(dc, font); TEXTMETRICA tm; GetTextMetricsA(dc, &tm); SIZE sz; GetTextExtentPoint32A(dc, "MMMMMMMMMM", 10, &sz); SelectObject(dc, old);
  cw = sz.cx / 10; if (cw < 4) cw = 4; ch = tm.tmHeight + tm.tmExternalLeading; if (ch < 8) ch = 8;
  cols = W / cw; rows = H / ch; if (cols > 500) cols = 500; if (rows > 250) rows = 250; if (cols < 20) cols = 20; if (rows < 10) rows = 10;
  boardOn = cfg.board && cols >= 110 && rows >= 32; boardX = cols - 38; homeX = boardOn ? boardX / 2.0 : cols / 2.0; homeY = rows / 2.0;   // the board is 36 wide like the IN VIEW box under it, with a gap
  cosLat0 = cos(cfg.lat * PI / 180); if (cosLat0 < 0.05) cosLat0 = 0.05;
  double kmPerPx = 2.0 * cfg.radiusKm / ((double)rows * ch); kmPerRow = kmPerPx * ch; kmPerCol = kmPerPx * cw;
  double halfW = cols * kmPerCol / 2, halfH = cfg.radiusKm; queryNm = (int)ceil(sqrt(halfW * halfW + halfH * halfH) / 1.852); if (queryNm > 250) queryNm = 250;
  size_t n = (size_t)cols * rows; bch = malloc(n); bcol = malloc(n * 4); landMask = calloc(n, 1); gch = malloc(n); gcol = malloc(n * 4); occ = malloc(n); pch = malloc(n); pcol = malloc(n * 4);
  seaIdx = malloc(n * sizeof(int)); apList = malloc(sizeof(Stat) * (WORLD_NAIRPORTS + 1)); cityList = malloc(sizeof(CityPos) * (rows / 3 + 8));
  bgBrush = CreateSolidBrush(T->bg); build_land(); build_static(); ntr = 0; fullNext = 1;
}
void render_set_cursor(int px, int py) { hoverPx = px; hoverPy = py; }
int render_hover_aircraft(void) { return lastHoverAc; }
void render_free(void) {
  free(bch); free(bcol); free(landMask); free(gch); free(gcol); free(occ); free(pch); free(pcol); free(seaIdx); free(apList); free(cityList);
  bch = gch = pch = NULL; bcol = gcol = pcol = NULL; landMask = occ = NULL; seaIdx = NULL; apList = NULL; cityList = NULL;
  if (font) { DeleteObject(font); font = NULL; } if (bgBrush) { DeleteObject(bgBrush); bgBrush = NULL; }
}
int render_query_nm(void) { return queryNm; }
int render_theme_count(void) { return NTHEMES; }
const char *render_theme_key(int i) { return i >= 0 && i < NTHEMES ? THEME_NAMES[i] : ""; }       // what the ini file holds: "paper"
const char *render_theme_label(int i) { return i >= 0 && i < NTHEMES ? THEME_LABELS[i] : ""; }    // what people read: "Paper (light)"
int render_theme_index(const char *key) { for (int i = 0; i < NTHEMES; i++) if (key && !_stricmp(key, THEME_NAMES[i])) return i; return 0; }   // an unknown name means the default, as the renderer treats it
uint32_t render_bg_bgr(void) { return T->bg; }
void render_invalidate(void) { fullNext = 1; }
int render_dirty(const RECT **r) { *r = dirty; return ndirty; }

/* ---- one frame -------------------------------------------------------------------------------------------------- */
static void draw_line_cells(double x0, double y0, double x1, double y1, char c, uint32_t col, int step) {   // a dotted line between two cells
  double dx = x1 - x0, dy = y1 - y0; int n = (int)fmax(fabs(dx), fabs(dy)); for (int i = 1; i < n; i += step) soft_char((int)(x0 + dx * i / n), (int)(y0 + dy * i / n), c, col); }

static void flush(HDC dc) {
  size_t cells = (size_t)cols * rows; ndirty = 0; int overflow = 0;
  HGDIOBJ old = SelectObject(dc, font); SetBkMode(dc, TRANSPARENT);
  if (fullNext) { RECT all = { 0, 0, W_, H_ }; FillRect(dc, &all, bgBrush); memset(pch, 0x7f, cells); fullNext = 0; dirty[0] = all; ndirty = 1; overflow = 1; }
  for (int y = 0; y < rows; y++) {
    int x = 0;
    while (x < cols) {
      int i = y * cols + x; if (gch[i] == pch[i] && gcol[i] == pcol[i]) { x++; continue; }
      int a = x, last = x; x++; while (x < cols && x - last <= 2) { int j = y * cols + x; if (gch[j] != pch[j] || gcol[j] != pcol[j]) last = x; x++; }
      int b = last + 1, a2 = a > 0 ? a - 1 : a, b2 = b < cols ? b + 1 : b;   // repaint one neighbour each side so anti-aliased glyph edges never leave a trace
      RECT rc = { a2 * cw, y * ch, b2 * cw, (y + 1) * ch }; if (!overflow) FillRect(dc, &rc, bgBrush);
      for (int k = a2; k < b2;) { while (k < b2 && gch[y * cols + k] == ' ') k++; if (k >= b2) break;
        uint32_t col = gcol[y * cols + k]; int k0 = k; char run[256]; int len = 0;
        while (k < b2 && gcol[y * cols + k] == col && len < 250) { run[len++] = gch[y * cols + k]; k++; }
        while (len > 0 && run[len - 1] == ' ') len--; if (len > 0) { SetTextColor(dc, col); TextOutA(dc, k0 * cw, y * ch, run, len); } }
      for (int k = a; k < b; k++) { pch[y * cols + k] = gch[y * cols + k]; pcol[y * cols + k] = gcol[y * cols + k]; }
      if (!overflow) { if (ndirty < 700) dirty[ndirty++] = rc; else { RECT all = { 0, 0, W_, H_ }; dirty[0] = all; ndirty = 1; overflow = 1; } }
      x = b;
    }
  }
  SelectObject(dc, old);
}

void render_frame(HDC dc, double now, const Aircraft *ac, int n, const AdsbStatus *st) {
  if (!bch) return;
  size_t cells = (size_t)cols * rows; memcpy(gch, bch, cells); memcpy(gcol, bcol, cells * 4); memset(occ, 0, cells);
  static int lastIngest = -1; if (st && st->seq != lastIngest) { lastIngest = st->seq; ingest(ac, n, st->seq, now); }
  for (int x = 0; x < cols; x++) { gch[x] = ' '; gch[(size_t)(rows - 1) * cols + x] = ' '; }
  double cx, cy; char buf[200];
  int frame = (int)(now * 12);

  // Sea: a few cells at a time lift into a wave and settle again.
  for (int k = 0; k < nsea; k++) { int i = seaIdx[k]; unsigned h = hash2(i, 1, 7); double v = sin(now * 0.7 + (h & 1023) * 0.00614); if (v > 0.975) { gch[i] = '~'; gcol[i] = T->wave; } }

  // Radar sweep: a spoke turning around the centre, with fainter spokes fading behind it.
  double period = cfg.radiusKm <= 100 ? 6.0 : 9.0, theta = fmod(now / period, 1.0) * 2 * PI;
  for (int s = 0; s < 4; s++) { double a = theta - s * 0.085; double sx = sin(a), sy = cos(a); uint32_t col = mixc(T->bg, T->hud, s == 0 ? 0.5 : 0.24 - s * 0.06);
    char g = fabs(sx) < 0.38 ? '|' : fabs(sy) < 0.38 ? '-' : (sx * -sy < 0 ? '/' : '\\'); int lastx = -1, lasty = -1;
    for (double d = 3; d < 2000; d += kmPerCol * 0.5) { double x = homeX + d * sx / kmPerCol, y = homeY - d * sy / kmPerRow; if (x < 0 || x >= cols || y < 1 || y >= rows - 1) break;
      int xi = (int)x, yi = (int)y; if (xi == lastx && yi == lasty) continue; lastx = xi; lasty = yi; int i = yi * cols + xi; if (gch[i] == ' ' || gch[i] == '.' || gch[i] == '~') { gch[i] = g; gcol[i] = col; } } }

  // The centre: a steady marker with a ring that expands from it every three seconds.
  { double ph = fmod(now, 3.0) / 3.0; double rk = ph * cfg.radiusKm * 0.45; uint32_t col = mixc(T->hud, T->bg, ph);
    for (int y = 1; y < rows - 1; y++) for (int x = 0; x < cols; x++) { double dx = (x + 0.5 - homeX) * kmPerCol, dy = (y + 0.5 - homeY) * kmPerRow, d = sqrt(dx * dx + dy * dy); if (d < 1) continue;
      double ex = 0.5 * (kmPerCol * fabs(dx) + kmPerRow * fabs(dy)) / d; if (fabs(d - rk) <= ex) { int i = y * cols + x; if (gch[i] == ' ' || gch[i] == '.' || gch[i] == '~') { gch[i] = 'o'; gcol[i] = col; } } } }

  // Heads-up text first, so nothing else is drawn through it.
  SYSTEMTIME lt; GetLocalTime(&lt);
  snprintf(buf, sizeof buf, " FLIGHTWALL"); put_text(0, 0, buf, T->label);
  snprintf(buf, sizeof buf, "  %s   %.2f%c %.2f%c   radius %d km", cfg.place, fabs(cfg.lat), cfg.lat >= 0 ? 'N' : 'S', fabs(cfg.lon), cfg.lon >= 0 ? 'E' : 'W', cfg.radiusKm); put_text(11, 0, buf, T->hud);
  if (st && st->ok) { snprintf(buf, sizeof buf, "%d aircraft   %02d:%02d:%02d   via %s ", st->count, lt.wHour, lt.wMinute, lt.wSecond, st->source); int x = cols - (int)strlen(buf); put_text(x, 0, buf, T->hud);
    double since = fw_now() - st->lastOk; if ((int)(now * 2) % 2 == 0 || since < 1.0) put_text(x - 7, 0, "LIVE o", since < 1.0 ? T->hot : T->alt[3]); else put_text(x - 7, 0, "LIVE  ", T->alt[3]); }
  else { static const char *dots[] = { "", ".", "..", "..." }; snprintf(buf, sizeof buf, "%s%s%s ", st && st->error[0] && strncmp(st->error, "connecting", 10) ? "no data, retrying: " : "", st && st->error[0] ? st->error : "scanning", (st && st->ok == 0 && (!st->error[0] || !strncmp(st->error, "connecting", 10))) ? dots[(int)(now * 2) % 4] : ""); put_text(cols - (int)strlen(buf), 0, buf, RGBX(230, 110, 90)); }
  { int x = 1; const char *names[5] = { "ground", "<5k ft", "<15k", "<30k", "30k+" }; put_text(x, rows - 1, "altitude:", T->hud); x += 10;
    for (int b = 0; b < 5; b++) { put_text(x, rows - 1, names[b], T->alt[b]); x += (int)strlen(names[b]) + 2; }
    put_text(x + 2, rows - 1, "arrows show heading, dots show where they are heading", T->hud); }

  // Planes: where each one is now, moved on from its last report along its heading, so it glides between updates.
  typedef struct { int i, x, y; double d, fx, fy, br, km, lat, lon; } Q; static Q q[MAX_AC]; int nq = 0;
  for (int i = 0; i < n; i++) {
    double dt = now - ac[i].t0; if (dt < 0) dt = 0; if (dt > 90) dt = 90; double lat = ac[i].lat, lon = ac[i].lon;
    if (ac[i].hasGs && ac[i].hasTrack && !ac[i].ground && ac[i].gs > 20) { double km = ac[i].gs * 1.852 * dt / 3600.0, tr = ac[i].track * PI / 180; lat += km * cos(tr) / 110.57; lon += km * sin(tr) / (111.32 * cos(lat * PI / 180)); }
    project(lat, lon, &cx, &cy); if (cx < 0 || cx >= cols || cy < 1 || cy >= rows - 1 || (boardOn && cx >= boardX - 1)) continue;   // planes under the board are only in the board's count
    double dxk = (cx - homeX) * kmPerCol, dyk = (homeY - cy) * kmPerRow;
    q[nq].lat = lat; q[nq].lon = lon; q[nq].i = i; q[nq].x = (int)cx; q[nq].y = (int)cy; q[nq].fx = cx; q[nq].fy = cy; q[nq].km = sqrt(dxk * dxk + dyk * dyk); q[nq].d = (cx - homeX) * (cx - homeX) + (cy - homeY) * (cy - homeY) * 4;
    q[nq].br = atan2(dxk, dyk); if (q[nq].br < 0) q[nq].br += 2 * PI; nq++;
  }
  for (int a = 1; a < nq; a++) { Q t = q[a]; int b = a - 1; while (b >= 0 && q[b].d > t.d) { q[b + 1] = q[b]; b--; } q[b + 1] = t; }
  // Summary numbers for the panel, from this frame's planes.
  int bandCount[5] = { 0 }; double fastest = 0, highest = -1; int fastI = -1, highI = -1, nearI = -1; double nearKm = 1e9;
  for (int k = 0; k < nq; k++) { const Aircraft *a = &ac[q[k].i]; bandCount[altBand(a)]++; if (a->ground) continue;
    if (a->hasGs && a->gs > fastest) { fastest = a->gs; fastI = k; } if (a->hasAlt && a->alt > highest) { highest = a->alt; highI = k; } if (q[k].km < nearKm) { nearKm = q[k].km; nearI = k; } }
  int emI = -1; for (int k = 0; k < nq; k++) { const Aircraft *a = &ac[q[k].i]; runway_seen(a, q[k].lat, q[k].lon, now); if (is_emergency(a) && (emI < 0 || q[k].km < q[emI].km)) emI = k; }
  if (emI >= 0) { const Aircraft *a = &ac[q[emI].i]; char b[120]; snprintf(b, sizeof b, "!! %s squawking %s (%s), %.0f km away !!", a->flight[0] ? a->flight : a->hex, a->squawk, squawk_meaning(a->squawk), q[emI].km); int x = (int)homeX - (int)strlen(b) / 2; if (x < 0) x = 0; put_text(x, 1, b, alert_col(now)); }   // a banner across the top of the map, blinking
  // The panel, bottom right, if the screen is big enough for it.
  if (cols >= 110 && rows >= 32) { int pw = 36, ph = focusAp >= 0 ? 12 : 11, px = cols - pw - 2, py = rows - ph - 2; int maxc = 1; for (int b = 0; b < 5; b++) if (bandCount[b] > maxc) maxc = bandCount[b];
    char ln[80]; snprintf(ln, sizeof ln, "+-- IN VIEW "); while ((int)strlen(ln) < pw - 1) strcat(ln, "-"); strcat(ln, "+"); put_text(px, py, ln, T->hud);
    for (int r = 1; r < ph - 1; r++) { put_text(px, py + r, "|", T->hud); put_text(px + pw - 1, py + r, "|", T->hud); for (int c = 1; c < pw - 1; c++) put_char(px + c, py + r, ' ', T->bg, 1); }
    const char *bn[5] = { "on ground", "below 5k ft", "5k - 15k ft", "15k - 30k ft", "above 30k ft" };
    for (int b = 0; b < 5; b++) { put_text(px + 2, py + 1 + b, bn[b], T->alt[b]); int len = bandCount[b] * 8 / maxc; if (bandCount[b] && !len) len = 1; for (int c = 0; c < len; c++) put_char(px + 17 + c, py + 1 + b, '#', T->alt[b], 1); snprintf(ln, sizeof ln, "%3d", bandCount[b]); put_text(px + pw - 6, py + 1 + b, ln, T->alt[b]); }
    put_text(px + 1, py + 6, "------------------------------------", T->ring);
    if (fastI >= 0) { const Aircraft *a = &ac[q[fastI].i]; snprintf(ln, sizeof ln, "fastest  %-8s %4.0f kt", a->flight[0] ? a->flight : a->hex, a->gs); put_text(px + 2, py + 7, ln, T->label); }
    if (highI >= 0) { const Aircraft *a = &ac[q[highI].i]; snprintf(ln, sizeof ln, "highest  %-8s FL%03d", a->flight[0] ? a->flight : a->hex, (int)(a->alt / 100)); put_text(px + 2, py + 8, ln, T->label); }
    if (nearI >= 0) { const Aircraft *a = &ac[q[nearI].i]; snprintf(ln, sizeof ln, "nearest  %-8s %4.0f km", a->flight[0] ? a->flight : a->hex, nearKm); put_text(px + 2, py + 9, ln, T->label); }
    if (focusAp >= 0) { char rw[40]; int any = runway_text(now, rw, sizeof rw); snprintf(ln, sizeof ln, "runway  %s", any ? rw : "(none seen yet)"); ln[pw - 3] = 0; put_text(px + 2, py + 10, ln, T->label); }
    snprintf(ln, sizeof ln, "+"); while ((int)strlen(ln) < pw - 1) strcat(ln, "-"); strcat(ln, "+"); put_text(px, py + ph - 1, ln, T->hud); }

  // Which plane is the mouse on? A board row if it is over the board, else a plane (or the cell next to one) on the map.
  int hoverK = -1; lastHoverAc = -1; int hcx = hoverPx >= 0 ? hoverPx / cw : -1, hcy = hoverPy >= 0 ? hoverPy / ch : -1;
  int bx = cols - 38, by = 2, bwid = 36, bcap = rows - 16, nrow = (bcap - by - 1) / 2, bbot = by + 1 + 2 * 4;   // the board sits above the IN VIEW box; two lines per flight
  if (hcx >= 0 && !(boardOn && hcx >= bx && hcx < bx + bwid && hcy >= by)) { double best = 1e9;
    for (int k = 0; k < nq; k++) { int dx = q[k].x - hcx, dy = q[k].y - hcy; if (abs(dx) <= 2 && abs(dy) <= 1) { double d = dx * dx + 4.0 * dy * dy; if (d < best) { best = d; hoverK = k; } } } 
    const LabelRect *via = NULL;
    if (hoverK < 0 && lastHoverHex[0]) for (int k = 0; k < nq && hoverK < 0; k++) if (!strncmp(ac[q[k].i].hex, lastHoverHex, 8)) {   // the plane already under the mouse keeps it while the mouse is still on its name, or on the spot its short name had: two labels fighting for one spot must not trade the hover back and forth
      for (int r = 0; r < nLabRect; r++) { const LabelRect *lr = &labRect[r]; if (!strncmp(lr->hex, lastHoverHex, 8) && hcx >= lr->x && hcx < lr->x + lr->w && hcy >= lr->y && hcy < lr->y + lr->h) { hoverK = k; break; } }
      if (hoverK < 0 && holdOn && !strncmp(holdRect.hex, lastHoverHex, 8)) { int x = q[k].x + holdRect.ox, y = q[k].y + holdRect.oy; if (hcx >= x && hcx < x + holdRect.w && hcy >= y && hcy < y + holdRect.h) hoverK = k; } }
    if (hoverK < 0) for (int r = 0; r < nLabRect && hoverK < 0; r++) { const LabelRect *lr = &labRect[r];   // not on a plane: on its name? (the text from the last frame, which has hardly moved)
      if (hcx < lr->x || hcx >= lr->x + lr->w || hcy < lr->y || hcy >= lr->y + lr->h) continue;
      for (int k = 0; k < nq; k++) if (!strncmp(ac[q[k].i].hex, lr->hex, 8)) { hoverK = k; via = lr; break; } }
    if (hoverK >= 0 && via && strncmp(ac[q[hoverK].i].hex, lastHoverHex, 8)) { holdRect = *via; holdOn = 1; }   // a new hover that began on a label: remember that label's spot
    else if (hoverK >= 0 && !via && strncmp(ac[q[hoverK].i].hex, holdRect.hex, 8)) holdOn = 0;
  }
  if (hoverK < 0) holdOn = 0;
  if (hoverK >= 0) memcpy(lastHoverHex, ac[q[hoverK].i].hex, 8); else lastHoverHex[0] = 0;
  if (boardOn && nrow > 0) {
    int shown = nq < nrow ? nq : nrow; { int used = shown < 4 ? 4 : shown; if (used > nrow) used = nrow; bbot = by + 1 + 2 * used; }   // the box is as tall as its flights (at least four), so a quiet sky is not a tall empty frame
    char ln[96]; snprintf(ln, sizeof ln, "+-- FLIGHTS (%d) ", nq); while ((int)strlen(ln) < bwid - 1) strcat(ln, "-"); strcat(ln, "+"); put_text(bx, by, ln, T->hud);
    for (int y = by + 1; y < bbot; y++) { put_text(bx, y, "|", T->hud); put_text(bx + bwid - 1, y, "|", T->hud); for (int c = 1; c < bwid - 1; c++) put_char(bx + c, y, ' ', T->bg, 1); }
    if (hcx >= bx && hcx < bx + bwid && hcy > by && hcy < bbot) { int rr = (hcy - by - 1) / 2; if (rr < shown) hoverK = rr; }
    for (int r2 = 0; r2 < shown; r2++) {
      const Aircraft *a = &ac[q[r2].i]; int hot = r2 == hoverK; int y = by + 1 + 2 * r2; const char *cs = a->flight[0] ? a->flight : a->hex; const char *al = airline_name(a->flight), *tn = type_name(a->type);
      char name[40]; snprintf(name, sizeof name, "%s%s%s", al ? al : "", al && tn ? " " : "", tn ? tn : (al ? "" : a->type)); if (strlen(name) > 24 && al) snprintf(name, sizeof name, "%s", al);   // too long for the board: the airline alone
      char l1[48]; int em = is_emergency(a); snprintf(l1, sizeof l1, "%c%-7.7s %-.24s", hot ? '>' : em ? '!' : ' ', cs, name); l1[bwid - 2] = 0;
      char alt[16] = ""; if (a->ground) snprintf(alt, sizeof alt, "ground"); else if (a->hasAlt) { if (a->alt >= 18000) snprintf(alt, sizeof alt, "FL%03d", (int)(a->alt / 100 + 0.5)); else snprintf(alt, sizeof alt, "%dft", (int)(a->alt + 0.5)); }
      char rt[12] = ""; if (cfg.routes && !a->ground) { RouteInfo ri, ro; if (route_get(a->flight, &ri) && route_shown(&ri, q[r2].lat, q[r2].lon, a->track, a->hasTrack, a->ground, &ro) && route_fits_airport(a, q[r2].lat, q[r2].lon, &ro)) snprintf(rt, sizeof rt, "%s>%s", ro.from.iata, ro.to.iata); }
      const char *tag = arr_dep(a, q[r2].lat, q[r2].lon); char gs[12] = ""; if (a->hasGs && !a->ground) snprintf(gs, sizeof gs, "%dkt", (int)(a->gs + 0.5));
      char sqs[12] = ""; if (em) snprintf(sqs, sizeof sqs, "SQK %s ", a->squawk);
      char l2[64]; snprintf(l2, sizeof l2, "  %s%s%s%s%s%s%s%.0fkm%s%s", sqs, rt, rt[0] ? " " : "", alt, alt[0] ? " " : "", gs, gs[0] ? " " : "", q[r2].km, tag ? " " : "", tag ? tag : "");
      l2[bwid - 2] = 0;
      uint32_t col = em ? alert_col(now) : hot ? T->hot : T->alt[altBand(a)]; put_text(bx + 1, y, l1, col); put_text(bx + 1, y + 1, l2, em ? col : hot ? T->label : T->hud); }
    if (nq > shown) { char more[32]; snprintf(more, sizeof more, "+-- %d more ", nq - shown); snprintf(ln, sizeof ln, "%s", more); while ((int)strlen(ln) < bwid - 1) strcat(ln, "-"); strcat(ln, "+"); put_text(bx, bbot, ln, T->hud); }
    else { snprintf(ln, sizeof ln, "+"); while ((int)strlen(ln) < bwid - 1) strcat(ln, "-"); strcat(ln, "+"); put_text(bx, bbot, ln, T->hud); }
  }
  if (hoverK >= 0) lastHoverAc = q[hoverK].i;
  for (int k = 0; k < nq; k++) occ[q[k].y * cols + q[k].x] = 1;   // a plane's own cell is taken before any place name goes down
  // Airports (beacons that blink) and the biggest cities, so the map has something to be oriented by.
  if (focusAp >= 0) {
    for (int k = 0; k < nfr; k++) { double xa, ya, xb, yb; project(fr[k]->lat1 / 1e5, fr[k]->lon1 / 1e5, &xa, &ya); project(fr[k]->lat2 / 1e5, fr[k]->lon2 / 1e5, &xb, &yb);
      double ph = fmod(now * 0.6 + k * 0.37, 1.0); put_char((int)floor(xa + (xb - xa) * ph), (int)floor(ya + (yb - ya) * ph), '*', T->hot, 1);   // a light running along the runway
      double ex = xb - xa, ey = yb - ya, el = sqrt(ex * ex + ey * ey); if (el < 0.5) continue; ex /= el; ey /= el;
      place_text((int)floor(xa - ex * 2.5) - 1, (int)floor(ya - ey * 1.5), fr[k]->le, T->hot); place_text((int)floor(xb + ex * 2.5) - 1, (int)floor(yb + ey * 1.5), fr[k]->he, T->hot); }
    double ax, ay; project(WORLD_AIRPORTS[focusAp].lat, WORLD_AIRPORTS[focusAp].lon, &ax, &ay); char nm[64]; snprintf(nm, sizeof nm, "%s %s", WORLD_AIRPORTS[focusAp].iata, WORLD_AIRPORTS[focusAp].name); int nl = (int)strlen(nm), ox[] = { -nl / 2, -nl / 2, 4, -nl - 4 }, oy[] = { 4, -4, 0, 0 }, done = 0;
    for (int t = 0; t < 4 && !done; t++) done = place_text((int)ax + ox[t], (int)ay + oy[t], nm, T->hot);
    if (!done) put_text((int)ax + ox[0], (int)ay + oy[0], nm, T->hot);   // the code must always be there, even over a dim label
    for (int k = 0; k < nfr; k++) { double xa, ya, xb, yb; project(fr[k]->lat1 / 1e5, fr[k]->lon1 / 1e5, &xa, &ya); project(fr[k]->lat2 / 1e5, fr[k]->lon2 / 1e5, &xb, &yb);
      int n = (int)ceil(fmax(fabs(xb - xa), fabs(yb - ya)) * 2.5) + 1; for (int i = 0; i <= n; i++) { int x = (int)floor(xa + (xb - xa) * i / n), y = (int)floor(ya + (yb - ya) * i / n); if (x >= 0 && x < cols && y >= 0 && y < rows) occ[y * cols + x] = 1; } } }
  if (cfg.airports) for (int k = 0; k < napList; k++) { int x = apList[k].x, y = apList[k].y; if (occ[y * cols + x] || (focusAp >= 0 && !strcmp(apList[k].text, WORLD_AIRPORTS[focusAp].iata))) continue; int on = ((int)(now * 0.8 + hash2(x, y, 3) % 5)) % 2 == 0;
    put_char(x, y, on ? '*' : '+', on ? T->label : T->coast, 1); place_text(x + 2, y, apList[k].text, T->coast); }
  uint32_t dim = mixc(T->label, T->bg, 0.5);
  if (cfg.cities) for (int k = 0; k < ncity; k++) { int x = cityList[k].x, y = cityList[k].y; if (occ[y * cols + x]) continue; put_char(x, y, '.', dim, 1); place_text(x + 2, y, cityList[k].name, dim); }
  put_char((int)homeX, (int)homeY, '*', T->hot, 1);

  // The nearest plane gets a dashed line to the centre and brackets round it.
  if (nearI >= 0) { draw_line_cells(homeX, homeY, q[nearI].fx, q[nearI].fy, '.', mixc(T->bg, T->hud, 0.5), 2); }
  // Direction cues: each plane's trail behind it, and dots marching ahead along its heading.
  for (int k = 0; k < nq; k++) { const Aircraft *a = &ac[q[k].i]; if (a->ground) continue; uint32_t col = T->alt[altBand(a)];
    Trail *tr = cfg.trails ? find_trail(a->hex) : NULL;
    if (tr) for (int p = 0; p < tr->n; p++) { double x, y; project(tr->lat[p], tr->lon[p], &x, &y); int xi = (int)x, yi = (int)y; if (xi == q[k].x && yi == q[k].y) continue; soft_char(xi, yi, '.', mixc(T->bg, col, 0.25 + 0.55 * (p + 1) / tr->n)); }
    if (a->hasTrack && a->hasGs && a->gs > 100) { double tr2 = a->track * PI / 180, stepKm = kmPerCol * 1.3; int phase = (int)(now * (1.5 + a->gs / 300.0));
      for (int s = 2; s <= 6; s++) if (((s + phase) & 1) == 0) { double x = q[k].fx + s * stepKm * sin(tr2) / kmPerCol, y = q[k].fy - s * stepKm * cos(tr2) / kmPerRow; soft_char((int)x, (int)y, '.', mixc(T->bg, col, 0.45 - s * 0.045)); } } }
  for (int k = 0; k < nq; k++) { const Aircraft *a = &ac[q[k].i]; double diff = fmod(theta - q[k].br + 4 * PI, 2 * PI), ping = diff < 2.2 ? 1.0 - diff / 2.2 : 0.0; uint32_t col = mixc(T->alt[altBand(a)], T->hot, 0.9 * ping * ping); if (is_emergency(a)) col = alert_col(now);
    put_char(q[k].x, q[k].y, a->ground ? 'x' : (a->hasTrack ? arrow(a->track) : '+'), col, 1);
    if (k == nearI || k == hoverK || is_emergency(a)) { uint32_t bc = is_emergency(a) ? alert_col(now) : T->hot; soft_char(q[k].x - 1, q[k].y, '[', bc); soft_char(q[k].x + 1, q[k].y, ']', bc); } }
  // Labels, nearest first. A plane's text "decodes" out of noise the first moment it appears.
  nLabRect = 0;
  for (int kk = 0; kk < nq; kk++) { int k = kk; if (hoverK >= 0) k = kk == 0 ? hoverK : (kk <= hoverK ? kk - 1 : kk);   // the plane under the mouse is labelled first
    const Aircraft *a = &ac[q[k].i]; double diff = fmod(theta - q[k].br + 4 * PI, 2 * PI), ping = diff < 2.2 ? 1.0 - diff / 2.2 : 0.0; uint32_t col = mixc(a->ground ? mixc(T->alt[0], T->bg, 0.3) : T->alt[altBand(a)], T->hot, 0.8 * ping * ping);
    char l1[40] = "", l2[40] = "";
    if (cfg.labCallsign) snprintf(l1, sizeof l1, "%s", a->flight[0] ? a->flight : a->hex);
    if (cfg.labType && a->type[0] && !a->ground) { size_t L = strlen(l1); snprintf(l1 + L, sizeof l1 - L, "%s%s", L ? " " : "", a->type); }
    int spot = k == hoverK || (cfg.names && k == nearI && !a->ground);
    if (spot) {   // the nearest plane, and any plane the mouse is on, gets its airline and aircraft written out; everyone else keeps the short codes, so the screen stays calm
      const char *al = airline_name(a->flight), *tn = type_name(a->type);
      if (al || tn) { snprintf(l1, sizeof l1, "%s%s%s", al ? al : "", al && tn ? " " : "", tn ? tn : (al ? "" : a->type)); if (cfg.labCallsign && a->flight[0] && al) { size_t L = strlen(l1); snprintf(l1 + L, sizeof l1 - L, " (%s)", a->flight); } } }
    if (cfg.labAlt && !a->ground) { if (a->hasAlt) { if (a->alt >= 18000) snprintf(l2, sizeof l2, "FL%03d", (int)(a->alt / 100 + 0.5)); else snprintf(l2, sizeof l2, "%dft", (int)(a->alt + 0.5));
        if (a->hasRate) { size_t L = strlen(l2); if (a->rate > 300) { l2[L] = '+'; l2[L + 1] = 0; } else if (a->rate < -300) { l2[L] = '-'; l2[L + 1] = 0; } } } }
    if (cfg.labSpeed && a->hasGs && !a->ground) { size_t L = strlen(l2); snprintf(l2 + L, sizeof l2 - L, "%s%dkt", L ? " " : "", (int)(a->gs + 0.5)); }
    if (k == nearI && !a->ground) { size_t L = strlen(l2); snprintf(l2 + L, sizeof l2 - L, "%s%.0fkm", L ? " " : "", nearKm); }
    if (focusAp >= 0 && !a->ground && a->hasAlt && a->alt < 6000 && a->hasRate && near_focus_km(q[k].lat, q[k].lon) < 18) {   // low and close to the drawn airport: say whether it is coming or going
      const char *tag = a->rate < -300 ? "ARR" : a->rate > 300 ? "DEP" : NULL; if (tag) { size_t L = strlen(l2); snprintf(l2 + L, sizeof l2 - L, "%s%s", L ? " " : "", tag); } }
    int em = is_emergency(a); if (em) { char tmp[40]; snprintf(tmp, sizeof tmp, "SQK %s%s%s", a->squawk, l2[0] ? " " : "", l2); snprintf(l2, sizeof l2, "%s", tmp); col = alert_col(now); }
    char l3[48] = "";   // the route: the nearest plane gets city names on a line of its own, everyone else a short "BLR>MAA" on line two
    if (cfg.routes && (!a->ground || k == hoverK)) { RouteInfo ri, ro;
      if (route_get(a->flight, &ri) && route_shown(&ri, q[k].lat, q[k].lon, a->track, a->hasTrack, a->ground, &ro) && route_fits_airport(a, q[k].lat, q[k].lon, &ro)) {
        if (spot && ro.from.city[0] && ro.to.city[0]) snprintf(l3, sizeof l3, "%s to %s", ro.from.city, ro.to.city);
        else { char *dst = l2[0] ? l2 : l1; size_t L = strlen(dst); snprintf(dst + L, sizeof l2 - L, "%s%s>%s", L ? " " : "", ro.from.iata, ro.to.iata); } } }
    if (!l2[0] && l3[0]) { strcpy(l2, l3); l3[0] = 0; }
    if (!l1[0] && l2[0]) { strcpy(l1, l2); l2[0] = 0; }
    if (!l1[0]) continue;
    Trail *tr = find_trail(a->hex); double age = tr ? now - tr->first : 99; if (age >= 0 && age < 2.0) { int reveal = (int)(age * 22); static const char noise[] = "#%&@*+=?/<>"; int len1 = (int)strlen(l1), len2 = (int)strlen(l2);   // bounded by the text, never by finding a terminator: reveal can pass the end of a 40-byte buffer
      for (int c = reveal < 0 ? 0 : reveal; c < len1; c++) if (l1[c] != ' ') l1[c] = noise[hash2(q[k].x + c, q[k].y, frame) % 11];
      for (int c = reveal - 4 < 0 ? 0 : reveal - 4; c < len2; c++) if (l2[c] != ' ') l2[c] = noise[hash2(q[k].x + c, q[k].y + 1, frame) % 11]; }
    int n1 = (int)strlen(l1), n2 = (int)strlen(l2), n3 = (int)strlen(l3), w = n1 > n2 ? n1 : n2, cx2 = q[k].x, cy2 = q[k].y; if (n3 > w) w = n3; int lines = 1 + (n2 > 0) + (n3 > 0);
    struct { int x, y; } tries[] = { { cx2 + 2, cy2 }, { cx2 - 1 - w, cy2 }, { cx2 - w / 2, cy2 - 1 - lines }, { cx2 - w / 2, cy2 + 2 }, { cx2 + 2, cy2 - 1 }, { cx2 - 1 - w, cy2 - 1 } };
    for (int t = 0; t < 6; t++) { int x = tries[t].x, y = tries[t].y; if (!free_span(x, y, n1) || (n2 && !free_span(x, y + 1, n2)) || (n3 && !free_span(x, y + 2, n3))) continue;
      if (nLabRect < MAX_AC) { LabelRect *lr = &labRect[nLabRect++]; memcpy(lr->hex, a->hex, 8); lr->x = x; lr->y = y; lr->w = w; lr->h = lines; lr->ox = x - q[k].x; lr->oy = y - q[k].y; }
      put_text(x, y, l1, col); if (n2) put_text(x, y + 1, l2, em ? col : mixc(T->hud, T->hot, 0.6 * ping)); if (n3) put_text(x, y + 2, l3, mixc(T->hud, T->hot, 0.4 * ping)); break; } }

  flush(dc);
}

/* ---- self-test (run by `FlightWall.exe --selftest out.txt`, and by the automatic build) ------------------------------ */
static double rel_lum(uint32_t c) { double v[3] = { (c & 255) / 255.0, ((c >> 8) & 255) / 255.0, ((c >> 16) & 255) / 255.0 }, l = 0; static const double w[3] = { 0.2126, 0.7152, 0.0722 };
  for (int i = 0; i < 3; i++) { double x = v[i]; x = x <= 0.03928 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4); l += w[i] * x; } return l; }
static double contrast(uint32_t a, uint32_t b) { double x = rel_lum(a), y = rel_lum(b); if (x < y) { double t = x; x = y; y = t; } return (x + 0.05) / (y + 0.05); }
static int grid_has(const char *str) { size_t L = strlen(str); for (int y = 0; y < rows; y++) for (int x = 0; x + (int)L <= cols; x++) if (!memcmp(pch + (size_t)y * cols + x, str, L)) return 1; return 0; }   // is this text on screen right now?
int render_selftest(HDC dc, FILE *out) {
  int bad = 0;
#define CHECK(c, what) do { if (!(c)) { fprintf(out, "FAIL %s\n", what); bad++; } else fprintf(out, "ok   %s\n", what); } while (0)
  CHECK(fabs(dlon(-179.9, 179.9) - 0.2) < 1e-9, "east-west distance across the 180 degree line, going east");
  CHECK(fabs(dlon(179.9, -179.9) + 0.2) < 1e-9, "east-west distance across the 180 degree line, going west");
  CHECK(fabs(dlon(10, 350) - 20) < 1e-9, "east-west distance across the 0 to 360 wrap");
  FwConfig save = cfg; cfg.lat = -17.75; cfg.lon = 179.9; cfg.radiusKm = 80; render_setup(dc, 1920, 1080);
  double xe, ye, xw, yw, xc, yc; project(-17.75, 179.95, &xe, &ye); project(-17.75, -179.95, &xw, &yw); project(cfg.lat, cfg.lon, &xc, &yc);
  CHECK(xw > xe && fabs((xw - xe) - 0.1 * 111.32 * cosLat0 / kmPerCol) < 0.5, "either side of the 180 line is 0.1 degree apart on the map");
  CHECK(fabs(ye - yw) < 1e-9, "both sides of the 180 line are on the same row");
  CHECK(fabs(xc - homeX) < 1e-6 && fabs(yc - homeY) < 1e-6, "the centre of the map projects to the home cell");
  CHECK(xe > homeX && xw > homeX, "places east of the centre are drawn to the right, across the 180 line too");
  { // the first two seconds of a plane's life scramble its label; this once ran off the end of a buffer and hung the wallpaper
    cfg.lat = 13.0827; cfg.lon = 80.2707; cfg.radiusKm = 25; cfg.names = 1; cfg.labCallsign = cfg.labType = cfg.labAlt = cfg.labSpeed = 1; render_setup(dc, 1920, 1080);
    Aircraft pl[2]; memset(pl, 0, sizeof pl); double t0 = 1000.0; AdsbStatus st; memset(&st, 0, sizeof st); st.ok = 1; st.count = 2;
    snprintf(pl[0].hex, sizeof pl[0].hex, "800001"); snprintf(pl[0].flight, sizeof pl[0].flight, "AXB1578"); snprintf(pl[0].type, sizeof pl[0].type, "B38M"); pl[0].lat = 13.05; pl[0].lon = 80.24; pl[0].alt = 12400; pl[0].gs = 288; pl[0].track = 20; pl[0].rate = 1800; pl[0].hasAlt = pl[0].hasGs = pl[0].hasTrack = pl[0].hasRate = 1; pl[0].t0 = t0;
    pl[1] = pl[0]; snprintf(pl[1].hex, sizeof pl[1].hex, "800002"); snprintf(pl[1].flight, sizeof pl[1].flight, "AIC222"); snprintf(pl[1].type, sizeof pl[1].type, "B788"); pl[1].lat = 13.12; pl[1].lon = 80.33;
    for (int i = 0; i <= 23; i++) render_frame(dc, t0 + i * 0.09, pl, 2, &st);   // steps through ages 0 to 2.07 s, including the last fifth of a second
    CHECK(1, "a new plane's label scramble finishes for every age, including the last fifth of a second (a hang here fails the run by timeout)");
  }
  { // the flight board and hover: many planes, many screen sizes, the mouse in and out of the board (this once-style bug class hangs or crashes, so it is exercised hard)
    static const int sizes[][2] = { { 1000, 600 }, { 1280, 720 }, { 1366, 768 }, { 1920, 1080 }, { 2560, 1080 }, { 3840, 2160 } }; static Aircraft many[40]; memset(many, 0, sizeof many);
    static const char *airl[] = { "IGO", "AIC", "AXB", "VTI", "SIA", "UAE", "QTR", "THY", "ZZZ", "N12" }; static const char *typ[] = { "A21N", "B788", "B38M", "A320", "A359", "B77W", "A388", "ZZZZ", "B77L", "A20N" };
    cfg.lat = 13.0827; cfg.lon = 80.2707; cfg.radiusKm = 40; cfg.board = 1; cfg.names = 1; cfg.routes = 0; AdsbStatus st2; memset(&st2, 0, sizeof st2); st2.ok = 1; st2.count = 40; double t1 = 5000.0; int okAll = 1, picked = 0;
    for (int i = 0; i < 40; i++) { snprintf(many[i].hex, sizeof many[i].hex, "9%05d", i); snprintf(many[i].flight, sizeof many[i].flight, "%s%d%s", airl[i % 10], 100 + i * 37, i % 3 ? "" : "AB"); snprintf(many[i].type, sizeof many[i].type, "%s", typ[(i * 3) % 10]);
      many[i].lat = 13.0827 + (((i * 7) % 21) - 10) * 0.025; many[i].lon = 80.2707 + (((i * 11) % 25) - 12) * 0.03; many[i].alt = 1000 + i * 900; many[i].gs = 150 + i * 8; many[i].track = i * 29 % 360; many[i].rate = (i % 3 - 1) * 1200; many[i].t0 = t1;
      many[i].hasAlt = many[i].hasGs = many[i].hasTrack = many[i].hasRate = 1; many[i].ground = i % 13 == 0; }
    for (int s = 0; s < 6; s++) { render_setup(dc, sizes[s][0], sizes[s][1]);
      for (int step = 0; step < 4; step++) { for (int cx = -1; cx < 3; cx++) { render_set_cursor(cx < 0 ? -1 : sizes[s][0] * (cx + 1) / 4, cx < 0 ? -1 : sizes[s][1] / (2 + step)); render_frame(dc, t1 + step * 0.7 + cx * 0.05, many, 40, &st2); } }
      if (sizes[s][0] >= 1280) { render_set_cursor(-1, -1); render_frame(dc, t1 + 3, many, 40, &st2); picked += render_hover_aircraft() == -1; } }
    render_set_cursor(-1, -1); CHECK(okAll && picked >= 1, "the board and the hover card draw without trouble on every screen size, with the mouse anywhere");
    // the mouse on a plane picks that plane
    render_setup(dc, 1920, 1080); render_frame(dc, t1 + 4, many, 40, &st2); int found = 0;
    for (int py = 40; py < 1000 && !found; py += 14) for (int px = 20; px < 1450; px += 8) { render_set_cursor(px, py); render_frame(dc, t1 + 4, many, 40, &st2); if (render_hover_aircraft() >= 0) { found = 1; break; } }
    CHECK(found, "the mouse over a plane on the map picks a plane"); render_set_cursor(-1, -1); render_frame(dc, t1 + 4, many, 40, &st2); CHECK(render_hover_aircraft() == -1, "the mouse off the wallpaper picks nothing");
    { // the mouse on a plane's NAME (a cell well away from the plane itself) picks that plane
      render_frame(dc, t1 + 4, many, 40, &st2); static LabelRect snap[MAX_AC]; int ns = nLabRect; memcpy(snap, labRect, sizeof(LabelRect) * ns); int byName = 0, tried = 0;
      for (int r = 0; r < ns && tried < 12; r++) { tried++; render_set_cursor((snap[r].x + snap[r].w - 1) * cw + cw / 2, snap[r].y * ch + ch / 2); render_frame(dc, t1 + 4, many, 40, &st2);
        int h = render_hover_aircraft(); if (h >= 0 && !strncmp(many[h].hex, snap[r].hex, 8)) byName++; }
      render_set_cursor(-1, -1); render_frame(dc, t1 + 4, many, 40, &st2);
      CHECK(ns > 0 && byName >= 1, "the mouse on a plane's name picks that plane");
      { // the pick must not flip back and forth while the mouse is still: two labels fighting for one spot used to hand the hover to each other every frame
        int flicker = 0, tested = 0;
        for (int r = 0; r < ns && r < 24; r++) { render_set_cursor(-1, -1); render_frame(dc, t1 + 4, many, 40, &st2); int prev = -2, changes = 0;
          render_set_cursor((snap[r].x + snap[r].w / 2) * cw + cw / 2, snap[r].y * ch + ch / 2);   // the middle of the name
          for (int f = 0; f < 8; f++) { render_frame(dc, t1 + 4 + f * 0.12, many, 40, &st2); int h = render_hover_aircraft(); if (f > 0 && h != prev) changes++; prev = h; }
          tested++; if (changes >= 2) flicker++; }
        render_set_cursor(-1, -1); render_frame(dc, t1 + 4, many, 40, &st2);
        CHECK(tested >= 1 && flicker == 0, "a hovered plane does not flip back and forth while the mouse is still (its label may move to the other side)"); } }
  }
  { // themes: readable on their own background, and every one draws
    int okAll = 1; double worstText = 99, worstPlane = 99; char bad_[40] = "";
    for (int i = 0; i < NTHEMES; i++) { const Theme *t = &THEMES[i]; double lab = contrast(t->label, t->bg), hud = contrast(t->hud, t->bg), hot = contrast(t->hot, t->bg); if (lab < worstText) worstText = lab; if (hud < worstText) worstText = hud;
      for (int b = 0; b < 5; b++) { double c = contrast(t->alt[b], t->bg); if (c < worstPlane) worstPlane = c; }
      if (lab < 7 || hud < 4.5 || hot < 7) { okAll = 0; snprintf(bad_, sizeof bad_, "%s", THEME_NAMES[i]); } }
    CHECK(okAll, "every theme has readable text on its own background (callsigns 7:1, small print 4.5:1)"); if (!okAll) fprintf(out, "     failing theme: %s\n", bad_);
    CHECK(worstPlane >= 3.0, "every plane colour in every theme stands out from its background (at least 3:1)");
    CHECK(rel_lum(THEMES[5].bg) > 0.8 && rel_lum(THEMES[0].bg) < 0.05, "the paper theme really is a light one and the default really is a dark one");
    int drew = 1; cfg.lat = 13.0827; cfg.lon = 80.2707; cfg.radiusKm = 25; Aircraft one[1]; memset(one, 0, sizeof one); snprintf(one[0].hex, sizeof one[0].hex, "900001"); snprintf(one[0].flight, sizeof one[0].flight, "IGO343"); one[0].lat = 13.1; one[0].lon = 80.3; one[0].alt = 9000; one[0].gs = 280; one[0].track = 45; one[0].hasAlt = one[0].hasGs = one[0].hasTrack = 1; one[0].t0 = 3000;
    AdsbStatus st3; memset(&st3, 0, sizeof st3); st3.ok = 1; st3.count = 1;
    for (int i = 0; i < NTHEMES; i++) { snprintf(cfg.theme, sizeof cfg.theme, "%s", THEME_NAMES[i]); render_setup(dc, 1920, 1080); render_frame(dc, 3005, one, 1, &st3); if (T != &THEMES[i]) drew = 0; }
    CHECK(drew, "every theme can be chosen by name and draws a frame");
    { double worst = 99; for (int i = 0; i < NTHEMES; i++) { snprintf(cfg.theme, sizeof cfg.theme, "%s", THEME_NAMES[i]); render_setup(dc, 1920, 1080); for (int ph = 0; ph < 2; ph++) { double c = contrast(alert_col(ph ? 0.7 : 0.0), T->bg); if (c < worst) worst = c; } }
      CHECK(worst >= 3.0, "the emergency red can be read on every theme, in the bright and the dim half of its blink"); }
    strcpy(cfg.theme, "dark"); }
  { // emergency squawks: a banner, a marker on the plane and its row, and nothing for an ordinary plane or a parked one
    cfg.lat = 13.0827; cfg.lon = 80.2707; cfg.radiusKm = 25; cfg.board = 1; cfg.names = 1; cfg.routes = 0; cfg.labCallsign = cfg.labType = cfg.labAlt = cfg.labSpeed = 1; render_setup(dc, 1920, 1080);
    Aircraft pl[2]; memset(pl, 0, sizeof pl); AdsbStatus st3; memset(&st3, 0, sizeof st3); st3.ok = 1; st3.count = 2; double t0 = 4000;
    snprintf(pl[0].hex, sizeof pl[0].hex, "910001"); snprintf(pl[0].flight, sizeof pl[0].flight, "AIC123"); snprintf(pl[0].type, sizeof pl[0].type, "A20N"); pl[0].lat = 13.15; pl[0].lon = 80.30; pl[0].alt = 12400; pl[0].gs = 288; pl[0].track = 20; pl[0].hasAlt = pl[0].hasGs = pl[0].hasTrack = 1; pl[0].t0 = t0 + 6;
    pl[1] = pl[0]; snprintf(pl[1].hex, sizeof pl[1].hex, "910002"); snprintf(pl[1].flight, sizeof pl[1].flight, "IGO9"); pl[1].lat = 13.02; pl[1].lon = 80.20;
    render_frame(dc, t0 + 6, pl, 2, &st3); CHECK(!grid_has("squawking"), "no emergency banner when nobody squawks an emergency code");
    snprintf(pl[0].squawk, sizeof pl[0].squawk, "7700"); render_frame(dc, t0 + 6.1, pl, 2, &st3);
    CHECK(grid_has("squawking 7700 (emergency)") && grid_has("AIC123"), "a plane squawking 7700 gets a banner naming it and the code");
    CHECK(grid_has("SQK 7700"), "the plane's label and its row on the board carry the code");
    snprintf(pl[0].squawk, sizeof pl[0].squawk, "7600"); render_frame(dc, t0 + 6.2, pl, 2, &st3); CHECK(grid_has("(radio failure)"), "7600 is called radio failure");
    snprintf(pl[0].squawk, sizeof pl[0].squawk, "1200"); render_frame(dc, t0 + 6.3, pl, 2, &st3); CHECK(!grid_has("squawking"), "an ordinary code such as 1200 raises nothing");
    snprintf(pl[0].squawk, sizeof pl[0].squawk, "7700"); pl[0].ground = 1; render_frame(dc, t0 + 6.4, pl, 2, &st3); CHECK(!grid_has("squawking"), "a parked plane with a stuck code is not announced as an emergency"); }
  { // which runway is in use
    cfg.lat = 13.0827; cfg.lon = 80.2707; cfg.radiusKm = 25; cfg.board = 1; cfg.names = 1; cfg.routes = 0; render_setup(dc, 1920, 1080);
    CHECK(focusAp >= 0 && nfr > 0 && !strcmp(WORLD_AIRPORTS[focusAp].iata, "MAA"), "Chennai's airport and its runways are found");
    int okc = 0, tot = 0; for (int i = 0; i < WORLD_NRUNWAYS; i++) { const WorldRunway *r = &WORLD_RUNWAYS[i]; int n = atoi(r->le); if (n < 1 || n > 36) continue;
      double cl = cos(r->lat1 / 1e5 * PI / 180), ux = (r->lon2 - r->lon1) / 1e5 * 111.32 * cl, uy = (r->lat2 - r->lat1) / 1e5 * 110.57, rb = atan2(ux, uy) * 180 / PI; if (rb < 0) rb += 360; tot++; if (angdiff(rb, n * 10.0) < 35) okc++; }
    CHECK(tot > 1000 && okc > tot * 0.95, "runways are listed low end first: flying from the first end to the second matches the first end's number");
    if (focusAp >= 0 && nfr > 0) {
      const WorldRunway *r = fr[0]; double la1 = r->lat1 / 1e5, lo1 = r->lon1 / 1e5, la2 = r->lat2 / 1e5, lo2 = r->lon2 / 1e5, cl = cos(la1 * PI / 180);
      double ux = (lo2 - lo1) * 111.32 * cl, uy = (la2 - la1) * 110.57, len = sqrt(ux * ux + uy * uy); ux /= len; uy /= len; double rb = atan2(ux, uy) * 180 / PI; if (rb < 0) rb += 360;
      Aircraft pl[3]; memset(pl, 0, sizeof pl); AdsbStatus st3; memset(&st3, 0, sizeof st3); st3.ok = 1; double t0 = 5000; char txt[80], want[16];
      for (int i = 0; i < 3; i++) { snprintf(pl[i].hex, sizeof pl[i].hex, "92000%d", i + 1); snprintf(pl[i].flight, sizeof pl[i].flight, "TST%d", i + 1); pl[i].hasAlt = pl[i].hasGs = pl[i].hasTrack = pl[i].hasRate = 1; pl[i].gs = 140; pl[i].t0 = t0 + 5; }
      // 0: an arrival 8 km out on the approach to the first end; 1: a departure that has just climbed past the first end the other way; 2: a plane passing across the approach
      pl[0].lat = la1 - 8 * uy / 110.57; pl[0].lon = lo1 - 8 * ux / (111.32 * cl); pl[0].track = rb; pl[0].alt = 1500; pl[0].rate = -700;
      pl[1].lat = la1 - 3 * uy / 110.57; pl[1].lon = lo1 - 3 * ux / (111.32 * cl); pl[1].track = fmod(rb + 180, 360); pl[1].alt = 1200; pl[1].rate = 1500;
      pl[2].lat = la1 - 5 * uy / 110.57; pl[2].lon = lo1 - 5 * ux / (111.32 * cl); pl[2].track = fmod(rb + 90, 360); pl[2].alt = 1500; pl[2].rate = -700;
      Aircraft cross[1] = { pl[2] }; st3.count = 1; render_frame(dc, t0 + 5, cross, 1, &st3); CHECK(runway_text(t0 + 5, txt, sizeof txt) == 0, "a plane crossing the approach does not make a runway look in use");
      st3.count = 3; render_frame(dc, t0 + 5.1, pl, 3, &st3); runway_text(t0 + 5.1, txt, sizeof txt);
      snprintf(want, sizeof want, "ARR %s", r->le); CHECK(strstr(txt, want) != NULL, "an arrival lined up with a runway names the end it is landing on");
      snprintf(want, sizeof want, "DEP %s", r->he); CHECK(strstr(txt, want) != NULL, "a departure climbing out names the end it took off from");
      CHECK(runway_text(t0 + 5.1 + 1300, txt, sizeof txt) == 0, "a runway counts as in use for twenty minutes, then it is forgotten");
      render_frame(dc, t0 + 5.2, pl, 3, &st3); CHECK(grid_has("runway  ARR"), "the IN VIEW panel shows the runway line"); } }
  render_free(); cfg = save; return bad;
#undef CHECK
}
