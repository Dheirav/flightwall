#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
FwConfig cfg; char iniPath[MAX_PATH];
static FILETIME lastWrite;
void cfg_defaults(void) {
  memset(&cfg, 0, sizeof cfg);
  cfg.lat = 51.5074; cfg.lon = -0.1278; strcpy(cfg.place, "London"); cfg.radiusKm = 250; cfg.refreshS = 12; cfg.fps = 8;
  strcpy(cfg.theme, "dark"); cfg.labCallsign = cfg.labType = cfg.labAlt = cfg.labSpeed = 1; cfg.airports = 1; cfg.cities = 1; cfg.trails = 1; cfg.attach = 7; cfg.names = 1; cfg.batterySaver = 1; cfg.board = 1;
}
static double getd(const char *k, double d) { char b[64], def[64]; snprintf(def, sizeof def, "%.6f", d); GetPrivateProfileStringA("flightwall", k, def, b, sizeof b, iniPath); return atof(b); }
static int geti(const char *k, int d) { return (int)GetPrivateProfileIntA("flightwall", k, d, iniPath); }
static void stampWrite(void) { WIN32_FILE_ATTRIBUTE_DATA a; if (GetFileAttributesExA(iniPath, GetFileExInfoStandard, &a)) lastWrite = a.ftLastWriteTime; else memset(&lastWrite, 0, sizeof lastWrite); }
void cfg_load(void) {
  cfg_defaults();
  char probe[64]; GetPrivateProfileStringA("flightwall", "lat", "", probe, sizeof probe, iniPath); cfg.configured = probe[0] != 0;
  cfg.lat = getd("lat", cfg.lat); cfg.lon = getd("lon", cfg.lon);
  GetPrivateProfileStringA("flightwall", "place", cfg.place, cfg.place, sizeof cfg.place, iniPath);
  cfg.radiusKm = geti("radius_km", cfg.radiusKm); cfg.refreshS = geti("refresh", cfg.refreshS); cfg.fps = geti("version", 1) >= 2 ? geti("fps", cfg.fps) : cfg.fps;   // settings written before the animated version kept 2 fps: ignore that cfg.fontPx = geti("font_px", cfg.fontPx);
  GetPrivateProfileStringA("flightwall", "theme", cfg.theme, cfg.theme, sizeof cfg.theme, iniPath);
  cfg.labCallsign = geti("label_callsign", 1); cfg.labType = geti("label_type", 1); cfg.labAlt = geti("label_altitude", 1); cfg.labSpeed = geti("label_speed", 1);
  cfg.board = geti("board", 1); cfg.routes = geti("show_routes", 0); cfg.names = geti("names", 1); cfg.batterySaver = geti("battery_saver", 1); cfg.updateCheck = geti("update_check", 0); GetPrivateProfileStringA("flightwall", "watch", "", cfg.watch, sizeof cfg.watch, iniPath);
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
  wri("airports", cfg.airports); wri("cities", cfg.cities); wri("trails", cfg.trails); wri("monitor", cfg.monitor); wri("attach", cfg.attach);
  cfg.configured = 1; stampWrite(); return GetFileAttributesA(iniPath) != INVALID_FILE_ATTRIBUTES;
}
int cfg_changed(void) {
  WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExA(iniPath, GetFileExInfoStandard, &a)) return 0;
  return CompareFileTime(&a.ftLastWriteTime, &lastWrite) != 0;
}
