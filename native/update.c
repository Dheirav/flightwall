#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "update.h"
#include "adsb.h"
static void parse_ver(const char *s, int v[3]) { v[0] = v[1] = v[2] = 0; if (*s == 'v' || *s == 'V') s++; for (int i = 0; i < 3 && *s; i++) { v[i] = atoi(s); while (*s && *s != '.') s++; if (*s == '.') s++; } }
int version_newer(const char *a, const char *b) { int x[3], y[3]; parse_ver(a, x); parse_ver(b, y); for (int i = 0; i < 3; i++) { if (x[i] != y[i]) return x[i] > y[i]; } return 0; }
static int field(const char *json, const char *key, char *out, size_t n) {   // first "key":"value" in the text
  char pat[40]; snprintf(pat, sizeof pat, "\"%s\"", key); const char *p = strstr(json, pat); if (!p) return 0; p += strlen(pat);
  while (*p == ' ' || *p == ':') p++; if (*p != '"') return 0; p++; size_t i = 0; while (*p && *p != '"' && i + 1 < n) out[i++] = *p++; out[i] = 0; return i > 0;
}
int update_latest(char *tag, size_t tn, char *url, size_t un) {
  char *buf; int len, status; if (!fw_http_get(L"api.github.com", L"/repos/Dheirav/flightwall/releases/latest", &buf, &len, &status)) return 0;
  int ok = field(buf, "tag_name", tag, tn); char u[200] = "";
  // The page address comes from the network, so only an address inside this project's own releases is ever handed on to open.
  if (!field(buf, "html_url", u, sizeof u) || strncmp(u, "https://github.com/Dheirav/flightwall/", 38)) snprintf(u, sizeof u, "%s", FW_RELEASES_URL);
  snprintf(url, un, "%s", u); free(buf); return ok;
}
