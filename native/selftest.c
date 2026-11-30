#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "adsb.h"
#include "config.h"
#include "render.h"
#include "names.h"
#include "update.h"
#include "route.h"
#include "spotter.h"
#include "install.h"
/* The checks that have caught real bugs here (an empty sky read as a failed reply, the 180 degree line, settings out of range) plus
 * the small lookups. `FlightWall.exe --selftest out.txt` writes one line per check and exits 0 only if all passed; the automatic
 * build runs it on a Windows machine on every push. */
static int bad;
#define CHECK(c, what) do { if (!(c)) { fprintf(out, "FAIL %s\n", what); bad++; } else fprintf(out, "ok   %s\n", what); } while (0)
int fw_selftest(const char *outPath) {
  FILE *out = fopen(outPath, "w"); if (!out) return 1; bad = 0; Aircraft a[8]; int n;
  { const char *e1 = "{\"ac\":[\n]\n,\"msg\":\"No error\"}"; n = adsb_parse(e1, (int)strlen(e1), a, 8, 100.0); } CHECK(n == 0, "an empty sky (ac) is zero planes, not an error");
  const char *e2 = "{\"aircraft\":[],\"total\":0}"; n = adsb_parse(e2, (int)strlen(e2), a, 8, 100.0); CHECK(n == 0, "an empty sky (aircraft) is zero planes, not an error");
  const char *one = "{\"aircraft\":[{\"hex\":\"abc123\",\"flight\":\"IGO589  \",\"t\":\"A21N\",\"alt_baro\":3950,\"gs\":252.1,\"track\":41.5,\"baro_rate\":-800,\"lat\":13.1,\"lon\":80.2,\"seen_pos\":1.5}]}";
  n = adsb_parse(one, (int)strlen(one), a, 8, 100.0); CHECK(n == 1, "one plane is read"); CHECK(n == 1 && !strcmp(a[0].flight, "IGO589"), "the callsign loses its padding");
  CHECK(n == 1 && a[0].hasAlt && a[0].alt == 3950 && a[0].hasRate && a[0].rate == -800 && !a[0].ground, "height and climb rate are read");
  const char *gr = "{\"ac\":[{\"hex\":\"d00d01\",\"alt_baro\":\"ground\",\"lat\":13.0,\"lon\":80.2}]}"; n = adsb_parse(gr, (int)strlen(gr), a, 8, 100.0); CHECK(n == 1 && a[0].ground, "a plane on the ground is marked as such");
  const char *np = "{\"ac\":[{\"hex\":\"zz\"}]}"; n = adsb_parse(np, (int)strlen(np), a, 8, 100.0); CHECK(n == 0, "a plane with no position is skipped");
  const char *nk = "{\"foo\":1}"; n = adsb_parse(nk, (int)strlen(nk), a, 8, 100.0); CHECK(n == -1, "a reply with no plane list is an error");
  const char *tr = "{\"ac\":[{\"hex\":\"ab"; n = adsb_parse(tr, (int)strlen(tr), a, 8, 100.0); CHECK(n <= 0, "a cut-off reply does not crash");
  CHECK(airline_name("IGO589") && !strcmp(airline_name("IGO589"), "IndiGo"), "IGO is IndiGo"); CHECK(!airline_name("N123AB"), "a private aircraft has no airline"); CHECK(!airline_name("XYZ9"), "an unknown airline code gives nothing");
  CHECK(type_name("A21N") && !strcmp(type_name("A21N"), "A321neo"), "A21N is the A321neo"); CHECK(!type_name("ZZZZ"), "an unknown aircraft type gives nothing");
  CHECK(watch_matches("IGO,B744", "IGO589", "A21N", "8015d2"), "a callsign start matches"); CHECK(watch_matches("b744", "BAW1", "B744", "400000"), "a type matches, in any case");
  CHECK(!watch_matches("B744", "IGO589", "A21N", "8015d2"), "a different type does not match"); CHECK(!watch_matches("", "IGO589", "A21N", "8015d2"), "an empty list matches nothing");
  CHECK(watch_matches("8015D2", "IGO589", "A21N", "8015d2"), "a hex code matches");
  CHECK(version_newer("v1.4.0", "1.3.0") && !version_newer("v1.3.0", "1.3.0") && !version_newer("1.2.9", "1.3.0") && version_newer("1.10.0", "1.9.0"), "version numbers compare as numbers");
  { char tmp[MAX_PATH], ini[MAX_PATH]; GetTempPathA(sizeof tmp, tmp); snprintf(ini, sizeof ini, "%sfw_selftest.ini", tmp); FILE *f = fopen(ini, "w");
    if (f) { fputs("[flightwall]\nversion=2\nlat=999\nlon=-999\nradius_km=1\nfps=999\nrefresh=1\n", f); fclose(f); char keep[MAX_PATH]; strcpy(keep, iniPath); strcpy(iniPath, ini); cfg_load();
      CHECK(cfg.lat == 85 && cfg.lon == -180, "an impossible place is pulled back into range"); CHECK(cfg.radiusKm == 15, "a tiny radius is raised to the smallest allowed");
      CHECK(cfg.fps == 15 && cfg.refreshS == 8, "frame rate is capped and data requests are never faster than every 8 seconds"); strcpy(iniPath, keep); DeleteFileA(ini); cfg_load(); } else CHECK(0, "could not write the temporary settings file"); }
  { // routes: parse what adsbdb really answers, drop what cannot be right, and turn an out-and-back callsign the right way round
    const char *js = "{\"response\":{\"flightroute\":{\"callsign\":\"SIA511\",\"airline\":{\"name\":\"Singapore Airlines\",\"icao\":\"SIA\"},\"origin\":{\"country_iso_name\":\"IN\",\"elevation\":3000,\"iata_code\":\"BLR\",\"icao_code\":\"VOBL\",\"latitude\":13.1979,\"longitude\":77.7063,\"municipality\":\"Bangalore\",\"name\":\"Kempegowda International Airport\"},\"destination\":{\"country_iso_name\":\"SG\",\"elevation\":22,\"iata_code\":\"SIN\",\"icao_code\":\"WSSS\",\"latitude\":1.35019,\"longitude\":103.994,\"municipality\":\"Singapore\",\"name\":\"Singapore Changi Airport\"}}}}";
    RouteInfo ri, ro; int ok = route_parse(js, &ri); CHECK(ok && !strcmp(ri.from.iata, "BLR") && !strcmp(ri.to.iata, "SIN") && !strcmp(ri.from.city, "Bangalore"), "a real adsbdb answer is read");
    CHECK(ok && ri.to.lat > 1.3 && ri.to.lat < 1.4 && ri.to.lon > 103.9, "airport positions are read");
    CHECK(!route_parse("{\"response\":\"unknown callsign\"}", &ro), "an unknown callsign gives no route");
    const char *uni = "{\"origin\":{\"iata_code\":\"ZRH\",\"latitude\":47.4,\"longitude\":8.5,\"municipality\":\"Z\xc3\xbcrich\"},\"destination\":{\"iata_code\":\"LHR\",\"latitude\":51.4,\"longitude\":-0.4,\"municipality\":\"London\"}}";
    CHECK(route_parse(uni, &ro) && !strcmp(ro.from.city, "Zrich"), "non-English letters are dropped rather than drawn as junk");
    CHECK(ok && route_shown(&ri, 13.0, 80.3, 90, 1, 0, &ro) && !strcmp(ro.from.iata, "BLR"), "a plane heading towards the destination keeps the route as it is");
    CHECK(ok && route_shown(&ri, 13.0, 80.3, 270, 1, 0, &ro) && !strcmp(ro.from.iata, "SIN") && !strcmp(ro.to.iata, "BLR"), "a plane heading the other way gets the route turned round");
    CHECK(ok && route_shown(&ri, 12.99, 80.17, 270, 1, 1, &ro) && !strcmp(ro.from.iata, "BLR"), "a plane on the ground is never turned round");
    CHECK(ok && !route_shown(&ri, 51.5, -0.4, 90, 1, 0, &ro), "a route that cannot be right for where the plane is gets hidden");
  }
  { // squawk codes: read from the feed, and only the three real emergency codes mean anything
    const char *js = "{\"ac\":[{\"hex\":\"abc123\",\"flight\":\"AIC1   \",\"squawk\":\"7700\",\"lat\":13.1,\"lon\":80.2,\"alt_baro\":3000},{\"hex\":\"abc124\",\"lat\":13.2,\"lon\":80.3,\"squawk\":\"1200\"},{\"hex\":\"abc125\",\"lat\":13.3,\"lon\":80.4}]}";
    Aircraft a[4]; int n = adsb_parse(js, (int)strlen(js), a, 4, 100.0);
    CHECK(n == 3 && !strcmp(a[0].squawk, "7700") && !strcmp(a[1].squawk, "1200") && a[2].squawk[0] == 0, "squawk codes are read from the feed, and a plane without one has an empty code");
    CHECK(!strcmp(squawk_meaning("7700"), "emergency") && !strcmp(squawk_meaning("7600"), "radio failure") && !strcmp(squawk_meaning("7500"), "hijack code"), "7700, 7600 and 7500 are named");
    CHECK(!squawk_meaning("1200") && !squawk_meaning("") && !squawk_meaning(NULL) && !squawk_meaning("7701"), "every other code, an empty one, or none at all means nothing");
  }
  { char m[300]; int ok = emergency_text("AIC123", "800001", "A20N", "7700", 12.4, 1, 3800.2, m, sizeof m);
    CHECK(ok && strstr(m, "AIC123 (Air India A320neo) is squawking 7700 (emergency), 12 km away, 3800 ft") && strstr(m, "set by mistake") && strlen(m) < 256, "the emergency notification names the plane, the code, the distance and the height, and fits in a notification");
    CHECK(emergency_text("XYZ9", "800002", "", "7500", 3, 0, 0, m, sizeof m) && strstr(m, "XYZ9 is squawking 7500 (hijack code), 3 km away.") != NULL, "an unknown airline and type are left out rather than guessed");
    CHECK(!emergency_text("AIC123", "800001", "A20N", "1200", 1, 0, 0, m, sizeof m) && m[0] == 0, "an ordinary code makes no notification text"); }
  { int n = render_theme_count(), unique = 1, named = 1; for (int i = 0; i < n; i++) { if (!render_theme_key(i)[0] || !render_theme_label(i)[0]) named = 0; for (int k = 0; k < i; k++) if (!strcmp(render_theme_key(i), render_theme_key(k))) unique = 0; }
    CHECK(n >= 9 && unique && named && !render_theme_key(-1)[0] && !render_theme_label(n)[0], "every theme has a stored name and a readable name, none repeated, and out-of-range asks give nothing");
    CHECK(render_theme_index("paper") == 5 && render_theme_index("PAPER") == 5 && render_theme_index("nonsense") == 0 && render_theme_index(NULL) == 0, "a stored theme name finds its place in the list, and an unknown one means the default"); }
  { // the installer: a copied file loses the internet mark, and "did it start?" can tell a running wallpaper from none
    char f[MAX_PATH]; GetTempPathA(sizeof f, f); strcat(f, "fw-motw-test.bin"); char ads[MAX_PATH + 24]; snprintf(ads, sizeof ads, "%s:Zone.Identifier", f);
    HANDLE h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); if (h != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(h, "x", 1, &w, NULL); CloseHandle(h); }
    h = CreateFileA(ads, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); int had = 0; if (h != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(h, "[ZoneTransfer]\r\nZoneId=3\r\n", 26, &w, NULL); CloseHandle(h); had = GetFileAttributesA(ads) != INVALID_FILE_ATTRIBUTES; }
    CHECK(had, "(set-up) a test file can be given the internet mark"); fw_unblock_file(f);
    CHECK(GetFileAttributesA(ads) == INVALID_FILE_ATTRIBUTES && GetFileAttributesA(f) != INVALID_FILE_ATTRIBUTES, "unblocking removes the internet mark and leaves the file itself alone"); DeleteFileA(f);
    CHECK(!fw_wait_for_window("FlightWallNoSuchWindow", 300), "waiting for a window that never appears gives up and says so");
    WNDCLASSA wc = { 0 }; wc.lpfnWndProc = DefWindowProcA; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "FlightWallSelfTestWin"; RegisterClassA(&wc);
    HWND w2 = CreateWindowExA(0, wc.lpszClassName, "", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL);
    CHECK(w2 && fw_wait_for_window("FlightWallSelfTestWin", 1000), "a window that exists is found at once"); if (w2) DestroyWindow(w2); }
  { // saved places and the new settings, through a real file
    char keep[MAX_PATH], ini[MAX_PATH]; strcpy(keep, iniPath); GetTempPathA(sizeof ini, ini); strcat(ini, "fw-places-test.ini"); DeleteFileA(ini); strcpy(iniPath, ini);
    cfg_defaults(); CHECK(cfg.emergency == 1 && cfg.spotter == 1 && cfg.logging == 1, "emergency alerts, the daily list and the log are on unless switched off");
    cfg.lat = 13.0827; cfg.lon = 80.2707; strcpy(cfg.place, "Chennai"); cfg.radiusKm = 25; int i0 = cfg_place_save_current();
    cfg.lat = 12.9716; cfg.lon = 77.5946; strcpy(cfg.place, "Bengaluru"); cfg.radiusKm = 100; int i1 = cfg_place_save_current(); int again = cfg_place_save_current();
    CHECK(i0 == 0 && i1 == 1 && again == 1 && cfg.nPlaces == 2, "saving the current place adds it once, and saving it again does not duplicate it");
    cfg.fontPx = 16; cfg.emergency = 0; cfg.spotter = 0; cfg.logging = 0; int saved = cfg_save(); cfg_defaults(); cfg_load();
    CHECK(saved && cfg.nPlaces == 2 && !strcmp(cfg.places[1].name, "Bengaluru") && cfg.places[1].radiusKm == 100 && fabs(cfg.places[0].lat - 13.0827) < 1e-4, "saved places survive being written to the settings file and read back");
    CHECK(cfg.fontPx == 16 && cfg.emergency == 0 && cfg.spotter == 0 && cfg.logging == 0, "the text size (this was never read back before) and the switches, including the log, survive a restart");
    cfg_place_apply(0); CHECK(!strcmp(cfg.place, "Chennai") && fabs(cfg.lat - 13.0827) < 1e-4 && cfg.radiusKm == 25 && cfg_place_current() == 0, "switching to a saved place sets the place, the position and the radius");
    cfg_place_forget(0); CHECK(cfg.nPlaces == 1 && !strcmp(cfg.places[0].name, "Bengaluru") && cfg_place_current() == -1, "forgetting a place closes the gap");
    cfg.lat = 1; cfg.lon = 1; strcpy(cfg.place, "A|B"); cfg_place_save_current(); CHECK(!strchr(cfg.places[cfg_place_current()].name, '|'), "a bar in a place name cannot break the settings file");
    for (int k = 0; k < 12; k++) { cfg.lat = 10 + k; cfg.lon = 20 + k; snprintf(cfg.place, sizeof cfg.place, "P%d", k); cfg_place_save_current(); }
    cfg.lat = 60; cfg.lon = 60; strcpy(cfg.place, "Ninth"); int ninth = cfg_place_save_current(); CHECK(cfg.nPlaces == 8 && ninth == -1, "the list keeps at most eight places and says so when it is full");
    cfg_save(); WritePrivateProfileStringA("flightwall", "saved_6", "Bad|95|10|25", ini); WritePrivateProfileStringA("flightwall", "saved_7", "garbage", ini); cfg_defaults(); cfg_load();
    CHECK(cfg.nPlaces == 6, "a saved place with an impossible position, or one that is not readable, is ignored");
    strcpy(iniPath, keep); DeleteFileA(ini); cfg_load(); }
  { // the daily list: counts what is in the circle and in the air, counts a plane once, survives a restart, and starts a new line each day
    char dir[MAX_PATH]; GetTempPathA(sizeof dir, dir); strcat(dir, "fw-spotter-test"); CreateDirectoryA(dir, NULL); char f1[MAX_PATH], f2[MAX_PATH]; snprintf(f1, sizeof f1, "%s\\spotter.txt", dir); snprintf(f2, sizeof f2, "%s\\spotter-today.dat", dir); DeleteFileA(f1); DeleteFileA(f2);
    Aircraft p[4]; memset(p, 0, sizeof p);
    snprintf(p[0].hex, sizeof p[0].hex, "A00001"); snprintf(p[0].flight, sizeof p[0].flight, "IGO6572"); snprintf(p[0].type, sizeof p[0].type, "A21N"); p[0].lat = 13.10; p[0].lon = 80.30; p[0].alt = 3000; p[0].gs = 200; p[0].hasAlt = p[0].hasGs = 1;
    p[1] = p[0]; snprintf(p[1].hex, sizeof p[1].hex, "A00002"); snprintf(p[1].flight, sizeof p[1].flight, "AIC4SC"); snprintf(p[1].type, sizeof p[1].type, "A20N"); p[1].lat = 13.05; p[1].lon = 80.20; p[1].alt = 17500; p[1].gs = 361;
    p[2] = p[0]; snprintf(p[2].hex, sizeof p[2].hex, "A00003"); p[2].ground = 1; p[3] = p[0]; snprintf(p[3].hex, sizeof p[3].hex, "A00004"); p[3].lat = 20; p[3].lon = 90;
    long day1 = 1764417600L; spotter_set_clock(day1); spotter_init(dir); spotter_set_home(13.0827, 80.2707, 25); spotter_feed(p, 4);
    CHECK(spotter_count() == 2, "the list counts planes in the air inside the circle (not parked ones, not far ones)");
    spotter_feed(p, 4); CHECK(spotter_count() == 2, "the same plane seen again is not counted again");
    char sum[900]; spotter_summary(sum, sizeof sum); CHECK(strstr(sum, "2 aircraft") && strstr(sum, "FL175") && strstr(sum, "361 kt"), "the summary names the totals, the highest and the fastest");
    CHECK(spotter_flush() && GetFileAttributesA(f1) != INVALID_FILE_ATTRIBUTES, "the list is written to a text file next to the program");
    spotter_init(dir); spotter_set_home(13.0827, 80.2707, 25); spotter_feed(p, 4); CHECK(spotter_count() == 2, "after a restart the same day's planes are not counted twice");
    spotter_set_clock(day1 + 2 * 86400L); spotter_feed(p, 1); CHECK(spotter_count() == 1, "a new day starts a new count"); spotter_flush();
    { FILE *f = fopen(f1, "r"); int lines = 0, two = 0, one = 0; char l[500]; while (f && fgets(l, sizeof l, f)) { lines++; if (strstr(l, "2 aircraft")) two++; if (strstr(l, "1 aircraft")) one++; } if (f) fclose(f);
      CHECK(lines == 2 && two == 1 && one == 1, "the file keeps one line per day, yesterday's as it ended and today's as it is"); }
    spotter_set_clock(0); DeleteFileA(f1); DeleteFileA(f2); RemoveDirectoryA(dir); }
  { HDC dc = CreateCompatibleDC(NULL); bad += render_selftest(dc, out); DeleteDC(dc); }
  fprintf(out, "%s: %d failed\n", bad ? "FAILED" : "PASSED", bad); fclose(out); return bad ? 1 : 0;
}
