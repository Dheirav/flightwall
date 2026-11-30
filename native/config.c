#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
FwConfig cfg; char iniPath[MAX_PATH];
static FILETIME lastWrite;
void cfg_defaults(void) {
  memset(&cfg, 0, sizeof cfg);
  cfg.lat = 51.5074; cfg.lon = -0.1278; strcpy(cfg.place, "London"); cfg.radiusKm = 250; cfg.refreshS = 12; cfg.fps = 8;
  strcpy(cfg.theme, "dark"); cfg.labCallsign = cfg.labType = cfg.labAlt = cfg.labSpeed = 1; cfg.airports = 1; cfg.cities = 1; cfg.trails = 1; cfg.attach = 7; cfg.names = 1; cfg.batterySaver = 1; cfg.board = 1; cfg.emergency = 1; cfg.spotter = 1; cfg.logging = 1;
}
static double getd(const char *k, double d) { char b[64], def[64]; snprintf(def, sizeof def, "%.6f", d); GetPrivateProfileStringA("flightwall", k, def, b, sizeof b, iniPath); return atof(b); }
static int geti(const char *k, int d) { return (int)GetPrivateProfileIntA("flightwall", k, d, iniPath); }
static void stampWrite(void) { WIN32_FILE_ATTRIBUTE_DATA a; if (GetFileAttributesExA(iniPath, GetFileExInfoStandard, &a)) lastWrite = a.ftLastWriteTime; else memset(&lastWrite, 0, sizeof lastWrite); }
// Saved places live in the ini as saved_0 ... saved_7, each "Name|lat|lon|radius_km".
static void load_places(const char *ini) {
  cfg.nPlaces = 0;
  for (int i = 0; i < 8; i++) { char key[16], v[160]; snprintf(key, sizeof key, "saved_%d", i); GetPrivateProfileStringA("flightwall", key, "", v, sizeof v, ini); if (!v[0]) continue;
    char name[40]; double la, lo; int r; if (sscanf(v, "%39[^|]|%lf|%lf|%d", name, &la, &lo, &r) != 4) continue;
    if (!(la >= -85 && la <= 85 && lo >= -180 && lo <= 180) || !name[0]) continue; if (r < 15) r = 15; if (r > 1500) r = 1500;
    int n = cfg.nPlaces++; snprintf(cfg.places[n].name, sizeof cfg.places[n].name, "%s", name); cfg.places[n].lat = la; cfg.places[n].lon = lo; cfg.places[n].radiusKm = r; }
}
void cfg_places_from(const char *ini) { load_places(ini); }
int cfg_place_current(void) { for (int i = 0; i < cfg.nPlaces; i++) if (fabs(cfg.places[i].lat - cfg.lat) < 0.01 && fabs(cfg.places[i].lon - cfg.lon) < 0.01) return i; return -1; }
int cfg_place_save_current(void) {
  int i = cfg_place_current(); if (i < 0) { if (cfg.nPlaces >= 8) return -1; i = cfg.nPlaces++; }
  snprintf(cfg.places[i].name, sizeof cfg.places[i].name, "%s", cfg.place[0] ? cfg.place : "My place"); for (char *c = cfg.places[i].name; *c; c++) if (*c == '|') *c = '/';
  cfg.places[i].lat = cfg.lat; cfg.places[i].lon = cfg.lon; cfg.places[i].radiusKm = cfg.radiusKm; return i; }
void cfg_place_forget(int i) { if (i < 0 || i >= cfg.nPlaces) return; for (int k = i; k + 1 < cfg.nPlaces; k++) cfg.places[k] = cfg.places[k + 1]; cfg.nPlaces--; }
void cfg_place_apply(int i) { if (i < 0 || i >= cfg.nPlaces) return; cfg.lat = cfg.places[i].lat; cfg.lon = cfg.places[i].lon; cfg.radiusKm = cfg.places[i].radiusKm; snprintf(cfg.place, sizeof cfg.place, "%s", cfg.places[i].name); }
void cfg_load(void) {
  cfg_defaults();
  char probe[64]; GetPrivateProfileStringA("flightwall", "lat", "", probe, sizeof probe, iniPath); cfg.configured = probe[0] != 0;
  cfg.lat = getd("lat", cfg.lat); cfg.lon = getd("lon", cfg.lon);
  GetPrivateProfileStringA("flightwall", "place", cfg.place, cfg.place, sizeof cfg.place, iniPath);
  cfg.radiusKm = geti("radius_km", cfg.radiusKm); cfg.refreshS = geti("refresh", cfg.refreshS); cfg.fps = geti("version", 1) >= 2 ? geti("fps", cfg.fps) : cfg.fps;   // settings written before the animated version kept 2 fps: ignore that
  cfg.fontPx = geti("font_px", cfg.fontPx);   // (this line used to sit inside the comment above, so the saved text size was never read back)
  GetPrivateProfileStringA("flightwall", "theme", cfg.theme, cfg.theme, sizeof cfg.theme, iniPath);
  cfg.labCallsign = geti("label_callsign", 1); cfg.labType = geti("label_type", 1); cfg.labAlt = geti("label_altitude", 1); cfg.labSpeed = geti("label_speed", 1);
  cfg.board = geti("board", 1); cfg.routes = geti("show_routes", 0); cfg.names = geti("names", 1); cfg.batterySaver = geti("battery_saver", 1); cfg.updateCheck = geti("update_check", 0); GetPrivateProfileStringA("flightwall", "watch", "", cfg.watch, sizeof cfg.watch, iniPath);
  cfg.logging = geti("logging", 1); cfg.emergency = geti("emergency_alert", 1); cfg.spotter = geti("spotter_log", 1); load_places(iniPath);
  cfg.airports = geti("airports", 1); cfg.cities = geti("cities", 1); cfg.trails = geti("trails", 1); cfg.monitor = geti("monitor", 0); cfg.attach = geti("attach", 7);
  // Keep every value in a range the program is happy with, whatever was typed into the file.
  if (cfg.lat < -85) cfg.lat = -85; if (cfg.lat > 85) cfg.lat = 85; if (cfg.lon < -180) cfg.lon = -180; if (cfg.lon > 180) cfg.lon = 180;
  if (cfg.radiusKm < 15) cfg.radiusKm = 15; if (cfg.radiusKm > 1500) cfg.radiusKm = 1500;
  if (cfg.refreshS < 8) cfg.refreshS = 8; if (cfg.refreshS > 120) cfg.refreshS = 120;   // the free feeds ask for politeness: never faster than 8 s
  if (cfg.fps < 1) cfg.fps = 1; if (cfg.fps > 15) cfg.fps = 15;
  if (cfg.fontPx != 0 && (cfg.fontPx < 8 || cfg.fontPx > 48)) cfg.fontPx = 0;
  stampWrite();
}
static void wr(const char *k, const char *v) { WritePrivateProfileStringA("flightwall", k, v, iniPath); }
static void wri(const char *k, int v) { char b[32]; snprintf(b, sizeof b, "%d", v); wr(k, b); }
int cfg_save(void) {
  char b[64];
  snprintf(b, sizeof b, "%.5f", cfg.lat); wr("lat", b); snprintf(b, sizeof b, "%.5f", cfg.lon); wr("lon", b);
  wri("version", 2); wr("place", cfg.place); wri("radius_km", cfg.radiusKm); wri("refresh", cfg.refreshS); wri("fps", cfg.fps); wri("font_px", cfg.fontPx); wr("theme", cfg.theme);
  wri("label_callsign", cfg.labCallsign); wri("label_type", cfg.labType); wri("label_altitude", cfg.labAlt); wri("label_speed", cfg.labSpeed);
  wri("board", cfg.board); wri("show_routes", cfg.routes); wri("names", cfg.names); wri("battery_saver", cfg.batterySaver); wri("update_check", cfg.updateCheck); wr("watch", cfg.watch);
  wri("logging", cfg.logging); wri("emergency_alert", cfg.emergency); wri("spotter_log", cfg.spotter);
  for (int i = 0; i < 8; i++) { char key[16], v[160]; snprintf(key, sizeof key, "saved_%d", i); if (i < cfg.nPlaces) { snprintf(v, sizeof v, "%s|%.5f|%.5f|%d", cfg.places[i].name, cfg.places[i].lat, cfg.places[i].lon, cfg.places[i].radiusKm); wr(key, v); } else wr(key, NULL); }
  wri("airports", cfg.airports); wri("cities", cfg.cities); wri("trails", cfg.trails); wri("monitor", cfg.monitor); wri("attach", cfg.attach);
  cfg.configured = 1; stampWrite(); return GetFileAttributesA(iniPath) != INVALID_FILE_ATTRIBUTES;
}
int cfg_changed(void) {
  WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExA(iniPath, GetFileExInfoStandard, &a)) return 0;
  return CompareFileTime(&a.ftLastWriteTime, &lastWrite) != 0;
}
