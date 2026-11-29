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
  { HDC dc = CreateCompatibleDC(NULL); bad += render_selftest(dc, out); DeleteDC(dc); }
  fprintf(out, "%s: %d failed\n", bad ? "FAILED" : "PASSED", bad); fclose(out); return bad ? 1 : 0;
}
