// FlightWall: live aircraft over your city, drawn in text, as a desktop wallpaper. One program: double-click it
// and a wizard installs it; the installed copy runs behind the desktop icons. The way a window gets behind the
// icons on Windows 11 is taken from the author's ConwayClock, where it was worked out and tested on build 26200.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>
#include <wtsapi32.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include "config.h"
#include "adsb.h"
#include "render.h"
#include "install.h"
#include "names.h"
#include "update.h"
#include "route.h"
#include "spotter.h"

static FILE *logfile; static int logEnabled = 1; static char logPath[MAX_PATH], exePath[MAX_PATH], exeDir[MAX_PATH];
static char logPathCopy[MAX_PATH];
static void logmsg(const char *fmt, ...) {
  if (!logEnabled) return;
  if (!logfile) { // opened by the first line written, so a run that logs nothing (the setup window, for one) leaves no empty file behind
    WIN32_FILE_ATTRIBUTE_DATA a; if (GetFileAttributesExA(logPath, GetFileExInfoStandard, &a) && a.nFileSizeLow > 256 * 1024) DeleteFileA(logPath);
    logfile = fopen(logPath, "a"); if (!logfile) return; }
  if (ftell(logfile) > 512 * 1024) { FILE *nf = freopen(logPathCopy, "w", logfile); if (!nf) { logfile = NULL; return; } }   // keeps the log from growing for ever on a PC that is never restarted
  SYSTEMTIME t; GetLocalTime(&t); fprintf(logfile, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond); va_list ap; va_start(ap, fmt); vfprintf(logfile, fmt, ap); va_end(ap); fputc('\n', logfile); fflush(logfile); }

static LONG WINAPI crash_filter(EXCEPTION_POINTERS *e) {   // if it ever dies on someone else's PC, the log says where (module offset: look it up in the build with objdump)
  logmsg("CRASH: exception %08lx at %p (program starts at %p, offset 0x%llx)", (unsigned long)e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, (void *)GetModuleHandleA(NULL), (unsigned long long)((char *)e->ExceptionRecord->ExceptionAddress - (char *)GetModuleHandleA(NULL)));
  return EXCEPTION_EXECUTE_HANDLER; }
static void os_version_text(char *out, size_t n) { typedef LONG (WINAPI *Rtl)(OSVERSIONINFOW *); Rtl f = (Rtl)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion"); OSVERSIONINFOW v = { sizeof v }; if (f && f(&v) == 0) snprintf(out, n, "Windows %lu.%lu build %lu", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber); else snprintf(out, n, "Windows (version unknown)"); }
static HWND hwnd, hostParent; static int g_monX, g_monY, scrW, scrH; static HBITMAP dib; static HDC memdc; static uint32_t *pixels;
static volatile int paused_lock, paused_display, paused_manual, displayChanged, quitRequested;

/* ---- the picture ------------------------------------------------------------------------------------------ */
static void create_dib(int W, int H) {
  if (!memdc) { HDC sdc = GetDC(NULL); memdc = CreateCompatibleDC(sdc); ReleaseDC(NULL, sdc); }
  BITMAPINFO bi = { 0 }; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
  void *bits = NULL; HBITMAP nb = CreateDIBSection(memdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
  if (!nb || !bits) { logmsg("CreateDIBSection %dx%d failed, error %lu", W, H, GetLastError()); if (nb) DeleteObject(nb); return; }
  SelectObject(memdc, nb); if (dib) DeleteObject(dib); dib = nb; pixels = (uint32_t *)bits; scrW = W; scrH = H; render_invalidate();
}
static int cursor_on_desktop(POINT pt);
static int testCursor;   // --cursor x,y in a headless picture: pretend the mouse is there
static double animOffset;   // test hook: shifts the animation clock
static int seqN, seqCurX = -1, seqCurY = -1, curEndX = -1, curEndY = -1; static double seqStep = 0.2;   // test hooks: a run of numbered pictures, with a gliding cursor
static double drawMs; static int drawFrames;   // for the once-a-minute log line
static void redraw(void) {
  static Aircraft ac[MAX_AC]; AdsbStatus st; int n = adsb_snapshot(ac, MAX_AC, &st);
  { static int lastOk = -1, lastCount = -1; static char lastErr[160]; // say in the log when the data starts or stops flowing
    if (st.ok != lastOk || (st.ok && st.count != lastCount && st.seq % 5 == 1) || strcmp(lastErr, st.error)) { if (st.ok) logmsg("data: %d aircraft via %s", st.count, st.source); else logmsg("data: %s", st.error[0] ? st.error : "none yet");
      lastOk = st.ok; lastCount = st.count; strcpy(lastErr, st.error); } }
  if (!testCursor) { // where is the mouse? Only counts when it is over the bare desktop, not over a window, and the wallpaper never gets mouse events itself (it lets clicks through)
    int hx = -1, hy = -1; POINT pt; if (GetCursorPos(&pt)) { int rx = pt.x - g_monX, ry = pt.y - g_monY; if (rx >= 0 && ry >= 0 && rx < scrW && ry < scrH && cursor_on_desktop(pt)) { hx = rx; hy = ry; } } render_set_cursor(hx, hy); }
  render_frame(memdc, fw_now() + animOffset, ac, n, &st); GdiFlush();
  { static int lastHov = -1, logged; int hv = render_hover_aircraft(); if (hv != lastHov) { lastHov = hv; if (hv >= 0 && hv < n && logged < 40) { logged++; logmsg("hover: %s", ac[hv].flight[0] ? ac[hv].flight : ac[hv].hex); } } }   // proof in the log that the mouse is being followed (first 40 only)
  const RECT *rc; int nr = render_dirty(&rc); HDC dc = hwnd ? GetDC(hwnd) : NULL;
  for (int k = 0; k < nr; k++) {
    int l = rc[k].left < 0 ? 0 : rc[k].left, t = rc[k].top < 0 ? 0 : rc[k].top, r = rc[k].right > scrW ? scrW : rc[k].right, b = rc[k].bottom > scrH ? scrH : rc[k].bottom; if (r <= l || b <= t) continue;
    // GDI leaves the alpha byte at zero, and the desktop composes this window with per-pixel alpha, so only the cells just drawn need making opaque.
    for (int y = t; y < b; y++) { uint32_t *p = pixels + (size_t)y * scrW; for (int x = l; x < r; x++) p[x] |= 0xff000000u; }
    if (dc) BitBlt(dc, l, t, r - l, b - t, memdc, l, t, SRCCOPY);
  }
  if (dc) ReleaseDC(hwnd, dc);
}
static void sync_routes(void) { if (cfg.routes) route_start(); else route_stop(); }
static void apply_layout(void) { sync_routes(); render_setup(memdc, scrW, scrH); adsb_start(cfg.lat, cfg.lon, render_query_nm(), cfg.refreshS); logmsg("layout: %dx%d, centre %.4f,%.4f, radius %d km, requesting %d nm", scrW, scrH, cfg.lat, cfg.lon, cfg.radiusKm, render_query_nm()); }

/* ---- the desktop window: attachment strategies from ConwayClock ------------------------------------------------ */
static HWND workerw_result;
// With desktop icons switched off there is no icon layer to sit behind (the shell view is not drawn at all), so the window must sit
// at the bottom of the screen instead. This is what showed up on the developer's own PC.
static int icons_hidden(void) { HWND pm = FindWindowA("Progman", NULL), dv = pm ? FindWindowExA(pm, NULL, "SHELLDLL_DefView", NULL) : NULL, lv = dv ? FindWindowExA(dv, NULL, "SysListView32", NULL) : NULL; return lv && !IsWindowVisible(lv); }
// The shell view that holds the icon list: under Progman on a "raised" desktop (Windows 11 24H2 and later), under a WorkerW on older layouts.
static HWND desktop_defview(void) {
  HWND pm = FindWindowA("Progman", NULL), dv = pm ? FindWindowExA(pm, NULL, "SHELLDLL_DefView", NULL) : NULL; if (dv) return dv;
  for (HWND w = FindWindowExA(NULL, NULL, "WorkerW", NULL); w; w = FindWindowExA(NULL, w, "WorkerW", NULL)) { dv = FindWindowExA(w, NULL, "SHELLDLL_DefView", NULL); if (dv) return dv; }
  return NULL; }
static int icons_hidden_any(void) { HWND dv = desktop_defview(), lv = dv ? FindWindowExA(dv, NULL, "SysListView32", NULL) : NULL; return lv && !IsWindowVisible(lv); }
static int raised_desktop(void) { HWND pm = FindWindowA("Progman", NULL); return pm && (GetWindowLongA(pm, GWL_EXSTYLE) & 0x00200000L) != 0; }   // Windows 11 24H2+: the picture can only show while the icons are hidden (measured on build 26200)
static void set_desktop_icons(int wantHidden) {   // the same switch as right-click, View, Show desktop icons; only when the state is not already the wanted one
  HWND dv = desktop_defview(); if (!dv || icons_hidden_any() == wantHidden) return;
  PostMessageA(dv, WM_COMMAND, 0x7402, 0); logmsg("desktop icons: asked Windows to %s them", wantHidden ? "hide" : "show"); }
static BOOL CALLBACK find_workerw(HWND h, LPARAM lp) { (void)lp; if (FindWindowExA(h, NULL, "SHELLDLL_DefView", NULL)) { workerw_result = FindWindowExA(NULL, h, "WorkerW", NULL); return FALSE; } return TRUE; }
static BOOL CALLBACK child_cb(HWND h, LPARAM lp) {
  (void)lp; char cls[64] = ""; GetClassNameA(h, cls, sizeof cls); RECT r; GetWindowRect(h, &r); LONG ex = GetWindowLongA(h, GWL_EXSTYLE);
  logmsg("  layer %p %-22s (%ld,%ld)-(%ld,%ld) visible=%d exstyle=%08lx%s", (void *)h, cls, r.left, r.top, r.right, r.bottom, IsWindowVisible(h), (unsigned long)ex, h == hwnd ? "   <- FlightWall" : ""); return TRUE; }
static void log_desktop_tree(const char *why) {
  HWND pm = FindWindowA("Progman", NULL); logmsg("desktop layers (%s), top to bottom; Progman exstyle %08lx:", why, (unsigned long)GetWindowLongA(pm, GWL_EXSTYLE));
  EnumChildWindows(pm, child_cb, 0);
  for (HWND w = FindWindowExA(NULL, NULL, "WorkerW", NULL); w; w = FindWindowExA(NULL, w, "WorkerW", NULL)) { RECT r; GetWindowRect(w, &r); logmsg("  top-level WorkerW %p (%ld,%ld)-(%ld,%ld) visible=%d", (void *)w, r.left, r.top, r.right, r.bottom, IsWindowVisible(w)); }
}
static int screen_shows_us(void) {
  // Compare a patch of the screen with what we drew. It only means something where the bare desktop is visible, so try a few
  // places (the middle first) and use the first one that no other window covers.
  int R = 48; int pts[][2] = { { scrW / 2, scrH / 2 }, { scrW / 4, scrH / 2 }, { 3 * scrW / 4, scrH / 2 }, { scrW / 2, scrH / 4 }, { scrW / 2, 3 * scrH / 4 }, { scrW / 5, scrH / 5 } };
  int cx = -1, cy = -1; char lastCls[64] = "";
  for (int i = 0; i < 6 && cx < 0; i++) {
    int x = pts[i][0], y = pts[i][1]; if (x < R || y < R || x > scrW - R || y > scrH - R) continue;
    HWND at = GetAncestor(WindowFromPoint((POINT){ g_monX + x, g_monY + y }), GA_ROOT); char cls[64] = ""; if (at) GetClassNameA(at, cls, sizeof cls); strcpy(lastCls, cls);
    if (!strcmp(cls, "Progman") || !strcmp(cls, "WorkerW")) { cx = x; cy = y; }
  }
  if (cx < 0) { static DWORD lastLog; DWORD t = GetTickCount(); if (t - lastLog > 60000) { lastLog = t; logmsg("screen check skipped: %s covers every sample point", lastCls[0] ? lastCls : "something"); } return -1; }
  int x0 = cx - R, y0 = cy - R;
  HDC sdc = GetDC(NULL), mdc = CreateCompatibleDC(sdc); BITMAPINFO bi = { 0 }; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = 2 * R; bi.bmiHeader.biHeight = -2 * R; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
  uint32_t *cap; HBITMAP bm = CreateDIBSection(mdc, &bi, DIB_RGB_COLORS, (void **)&cap, NULL, 0); SelectObject(mdc, bm);
  BitBlt(mdc, 0, 0, 2 * R, 2 * R, sdc, g_monX + x0, g_monY + y0, SRCCOPY | CAPTUREBLT); GdiFlush();
  int same = 0, total = 4 * R * R;
  for (int y = 0; y < 2 * R; y++) for (int x = 0; x < 2 * R; x++) if ((cap[y * 2 * R + x] & 0xffffff) == (pixels[(size_t)(y0 + y) * scrW + x0 + x] & 0xffffff)) same++;
  logmsg("screen check at (%d,%d): %d%% of the patch matches", cx, cy, same * 100 / total);
  if (same * 10 < total * 7) { // not showing: say what is there instead
    uint32_t a = cap[R * 2 * R + R] & 0xffffff, b = pixels[(size_t)cy * scrW + cx] & 0xffffff;
    long sr = 0, sg = 0, sb = 0, orr = 0, og = 0, ob = 0; for (int i = 0; i < 4 * R * R; i++) { uint32_t c = cap[i]; sr += (c >> 16) & 255; sg += (c >> 8) & 255; sb += c & 255; }
    for (int y = 0; y < 2 * R; y++) for (int x = 0; x < 2 * R; x++) { uint32_t c = pixels[(size_t)(y0 + y) * scrW + x0 + x]; orr += (c >> 16) & 255; og += (c >> 8) & 255; ob += c & 255; }
    int n = 4 * R * R; logmsg("  centre pixel on screen %06x, ours %06x; patch average on screen rgb(%ld,%ld,%ld), ours rgb(%ld,%ld,%ld)", a, b, sr / n, sg / n, sb / n, orr / n, og / n, ob / n);
    log_desktop_tree("picture not showing"); }
  DeleteObject(bm); DeleteDC(mdc); ReleaseDC(NULL, sdc);   // freed last: `cap` points into this bitmap, and the "not showing" report above reads it (it used to be freed first, which crashed exactly when the picture was not visible)
  return same * 10 >= total * 7;
}
static int report_placement(HWND parent) {
  RECT w; GetWindowRect(hwnd, &w); if (!parent) { logmsg("placement: top-level (%ld,%ld)-(%ld,%ld)", w.left, w.top, w.right, w.bottom); return 1; }
  RECT pw; GetWindowRect(parent, &pw); RECT vis = { w.left > pw.left ? w.left : pw.left, w.top > pw.top ? w.top : pw.top, w.right < pw.right ? w.right : pw.right, w.bottom < pw.bottom ? w.bottom : pw.bottom };
  logmsg("placement: window (%ld,%ld)-(%ld,%ld), parent (%ld,%ld)-(%ld,%ld)", w.left, w.top, w.right, w.bottom, pw.left, pw.top, pw.right, pw.bottom);
  if (vis.right <= vis.left || vis.bottom <= vis.top) { logmsg("placement: window is entirely outside its parent (a second monitor?)"); return 0; }
  return 1;
}
static void detach_to_toplevel(void) {
  logmsg("falling back to a top-level window at the bottom of the z-order"); cfg.attach = 9; SetParent(hwnd, NULL); hostParent = NULL;
  SetWindowLongA(hwnd, GWL_STYLE, (GetWindowLongA(hwnd, GWL_STYLE) & ~WS_CHILD) | WS_POPUP);
  SetWindowPos(hwnd, HWND_BOTTOM, g_monX, g_monY, scrW, scrH, SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_FRAMECHANGED); report_placement(NULL);
}
static const int ATTACH_ORDER[] = { 7, 1, 2, 3, 5, 9 };   // 8 (on top of the icons, a diagnostic) is left out on purpose: it shows the picture with icons switched on, but it takes every mouse click, so the icons and the desktop menu would stop working
static void attach_to_desktop(void) {
  HWND progman = FindWindowA("Progman", NULL); DWORD_PTR res; SendMessageTimeoutA(progman, 0x052C, 0xD, 0x1, SMTO_NORMAL, 1000, &res);
  workerw_result = NULL; EnumWindows(find_workerw, 0);
  int raised = (GetWindowLongA(progman, GWL_EXSTYLE) & 0x00200000L) != 0;
  if (workerw_result) { RECT wr; GetWindowRect(workerw_result, &wr); if (wr.right - wr.left < scrW / 2 || wr.bottom - wr.top < scrH / 2) workerw_result = NULL; }
  LONG style = GetWindowLongA(hwnd, GWL_STYLE); SetWindowLongA(hwnd, GWL_STYLE, (style & ~WS_POPUP) | WS_CHILD);
  if (workerw_result && !raised) { SetParent(hwnd, workerw_result); hostParent = workerw_result; logmsg("attached under WorkerW (classic layout)"); }
  else if (cfg.attach == 2 || cfg.attach == 3) { HWND wp = FindWindowExA(progman, NULL, "WorkerW", NULL);
    if (cfg.attach == 3) { SetWindowLongA(hwnd, GWL_EXSTYLE, GetWindowLongA(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED); SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA); }
    SetParent(hwnd, wp ? wp : progman); logmsg("attach %d: child of Progman's WorkerW", cfg.attach); }
  else if (cfg.attach == 7 || cfg.attach == 8) { // Windows 11 24H2 and later: inside the shell view. 7 sits under the icon list; 8 (a diagnostic, from Life Clock) sits on top of it
    HWND defview = FindWindowExA(progman, NULL, "SHELLDLL_DefView", NULL); if (!defview) { logmsg("attach 7: no SHELLDLL_DefView"); return; }
    SetParent(hwnd, defview); hostParent = defview; POINT org = { g_monX, g_monY }; ScreenToClient(defview, &org);
    SetWindowPos(hwnd, cfg.attach == 7 ? HWND_BOTTOM : HWND_TOP, org.x, org.y, scrW, scrH, SWP_NOACTIVATE | SWP_SHOWWINDOW); logmsg("attach %d: child of SHELLDLL_DefView", cfg.attach);
    if (!report_placement(defview)) detach_to_toplevel(); return; }
  else if (cfg.attach == 5 || cfg.attach == 9) { // a top-level window at the bottom of the screen. 5 also lets clicks fall through to the desktop beneath (right-click menu, selecting); 9 is the plain version
    SetWindowLongA(hwnd, GWL_STYLE, style);
    if (cfg.attach == 5) { SetWindowLongA(hwnd, GWL_EXSTYLE, GetWindowLongA(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED | WS_EX_TRANSPARENT); SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA); }
    SetWindowPos(hwnd, HWND_BOTTOM, g_monX, g_monY, scrW, scrH, SWP_NOACTIVATE | SWP_SHOWWINDOW); logmsg("attach %d: top-level at HWND_BOTTOM%s", cfg.attach, cfg.attach == 5 ? ", click-through" : ""); report_placement(NULL); return; }
  else { HWND defview = FindWindowExA(progman, NULL, "SHELLDLL_DefView", NULL), wp = FindWindowExA(progman, NULL, "WorkerW", NULL);
    SetWindowLongA(hwnd, GWL_EXSTYLE, GetWindowLongA(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED); SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA); SetParent(hwnd, progman);
    if (defview) SetWindowPos(hwnd, defview, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); if (wp) SetWindowPos(wp, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    logmsg("attached under Progman (layout 1)"); }
  { HWND par = GetParent(hwnd); POINT org = { g_monX, g_monY }; if (par) ScreenToClient(par, &org); SetWindowPos(hwnd, NULL, org.x, org.y, scrW, scrH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW); if (!report_placement(par)) detach_to_toplevel(); }
}

/* ---- tray, power, covered-desktop detection -------------------------------------------------------------------------- */
#define WM_TRAY (WM_APP + 1)
enum { ID_PAUSE = 1, ID_REFRESH, ID_LOCATION, ID_LOG, ID_STARTUP, ID_UPDATE, ID_UNINSTALL, ID_QUIT, ID_PLACE_SAVE, ID_PLACE_FORGET, ID_SPOT_TODAY, ID_SPOT_FILE, ID_ICONS, ID_LOGGING, ID_PLACE0 = 100, ID_THEME0 = 200 };   // saved place i is ID_PLACE0 + i
#define WM_FW_ICONS (WM_APP + 9)   // wParam 1 = hide the desktop icons, 0 = show them (what the tray item does; also lets a test use it without a menu)
#define WM_FW_THEME (WM_APP + 8)   // wParam = theme index: what a click in "Colour theme" does
#define WM_FW_PLACE (WM_APP + 7)   // wParam = saved place index: what a click in "My places" does (also lets a test switch place without a menu)
static volatile int forceReload, forceLayout, forceLook; static int spotterOn, iconHintPending; static int lockAttach;   // lockAttach (ini: attach_lock=1) is a diagnostic: stay with the chosen attachment method, no automatic switching or fallback   // forceLayout: the tray already changed the place in memory, so the reload cannot tell by comparing
#define WM_TRAY_BALLOON (WM_APP + 2)
static char balloonText[200]; static HWND trayWndG;
static NOTIFYICONDATAA nid; static HICON trayIcon;
static void tray_add(HWND owner) { trayIcon = LoadIconA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(1)); if (!trayIcon) trayIcon = LoadIconA(NULL, IDI_APPLICATION);
  memset(&nid, 0, sizeof nid); nid.cbSize = sizeof nid; nid.hWnd = owner; nid.uID = 1; nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; nid.uCallbackMessage = WM_TRAY; nid.hIcon = trayIcon; strcpy(nid.szTip, "FlightWall"); Shell_NotifyIconA(NIM_ADD, &nid); }
static void tray_remove(void) { Shell_NotifyIconA(NIM_DELETE, &nid); }
static void tray_balloon(const char *text) {   // a Windows notification from the tray icon
  nid.uFlags |= NIF_INFO; nid.dwInfoFlags = NIIF_INFO; snprintf(nid.szInfoTitle, sizeof nid.szInfoTitle, "FlightWall"); snprintf(nid.szInfo, sizeof nid.szInfo, "%s", text); Shell_NotifyIconA(NIM_MODIFY, &nid); nid.uFlags &= ~NIF_INFO;
}
static void icon_hint(void) {   // on a raised desktop FlightWall cannot be seen while the icons show: say so, and let a click on the message fix it
  if (!raised_desktop() || icons_hidden_any()) return; iconHintPending = 1;
  tray_balloon("Your desktop icons are showing. On this version of Windows FlightWall can only appear while they are hidden. Click here to hide them, or use the FlightWall icon menu: Hide desktop icons.");
  logmsg("hint: desktop icons are showing on a raised desktop; told the user how to hide them"); }
static void apply_logging(void) {   // follow the setting; turning the log off also deletes the file that is there
  if (cfg.logging) { logEnabled = 1; return; }
  logEnabled = 0; if (logfile) { fclose(logfile); logfile = NULL; } DeleteFileA(logPath); }
static void check_watch(void) {   // tell the user when a plane they asked about shows up (once per aircraft per half hour)
  static Aircraft ac[MAX_AC]; AdsbStatus st; int n = adsb_snapshot(ac, MAX_AC, &st); if (!st.ok) return;
  static struct { char hex[8]; double at; } seen[64]; static int ns; double now = fw_now();
  for (int i = 0; i < n; i++) {
    if (!watch_matches(cfg.watch, ac[i].flight, ac[i].type, ac[i].hex)) continue;
    int known = 0; for (int k = 0; k < ns; k++) if (!strcmp(seen[k].hex, ac[i].hex) && now - seen[k].at < 1800) { known = 1; break; } if (known) continue;
    int slot = ns < 64 ? ns++ : 0; if (ns == 64) { double oldest = 1e18; for (int k = 0; k < 64; k++) if (seen[k].at < oldest) { oldest = seen[k].at; slot = k; } }
    snprintf(seen[slot].hex, sizeof seen[slot].hex, "%s", ac[i].hex); seen[slot].at = now;
    double d = ac[i].lon - cfg.lon; if (d > 180) d -= 360; if (d < -180) d += 360; double dx = d * 111.32 * cos(cfg.lat * 3.14159265358979 / 180), dy = (ac[i].lat - cfg.lat) * 110.57, km = sqrt(dx * dx + dy * dy);
    const char *al = airline_name(ac[i].flight), *tn = type_name(ac[i].type); char msg[200], alt[40] = "";
    if (ac[i].ground) snprintf(alt, sizeof alt, ", on the ground"); else if (ac[i].hasAlt) snprintf(alt, sizeof alt, ", %d ft", (int)(ac[i].alt + 0.5));
    snprintf(msg, sizeof msg, "%s%s%s%s%s%s, %.0f km away%s", al ? al : "", al ? " " : "", tn ? tn : ac[i].type, ac[i].type[0] || tn ? " " : "", ac[i].flight[0] ? ac[i].flight : ac[i].hex, "", km, alt);
    logmsg("watch: %s", msg); tray_balloon(msg); break; }   // one notification per check, so a flock of matches does not bury the screen
}
static double km_from_home(double lat, double lon) { double d = lon - cfg.lon; if (d > 180) d -= 360; if (d < -180) d += 360; double dx = d * 111.32 * cos(cfg.lat * 3.14159265358979 / 180), dy = (lat - cfg.lat) * 110.57; return sqrt(dx * dx + dy * dy); }
static void check_emergency(void) {   // a plane squawking 7700, 7600 or 7500 near you: one notification per plane and code per half hour
  static Aircraft ac[MAX_AC]; AdsbStatus st; int n = adsb_snapshot(ac, MAX_AC, &st); if (!st.ok) return;
  static struct { char hex[8], sq[6]; double at; } seen[32]; static int ns; double now = fw_now(), limit = cfg.radiusKm * 2.0 < 50 ? 50 : cfg.radiusKm * 2.0;
  for (int i = 0; i < n; i++) {
    if (!squawk_meaning(ac[i].squawk) || ac[i].ground) continue; double km = km_from_home(ac[i].lat, ac[i].lon); if (km > limit) continue;
    int known = 0; for (int k = 0; k < ns; k++) if (!strcmp(seen[k].hex, ac[i].hex) && !strcmp(seen[k].sq, ac[i].squawk) && now - seen[k].at < 1800) { known = 1; break; } if (known) continue;
    int slot = ns < 32 ? ns++ : 0; if (ns == 32) { double oldest = 1e18; for (int k = 0; k < 32; k++) if (seen[k].at < oldest) { oldest = seen[k].at; slot = k; } }
    snprintf(seen[slot].hex, sizeof seen[slot].hex, "%s", ac[i].hex); snprintf(seen[slot].sq, sizeof seen[slot].sq, "%s", ac[i].squawk); seen[slot].at = now;
    char msg[250]; emergency_text(ac[i].flight, ac[i].hex, ac[i].type, ac[i].squawk, km, ac[i].hasAlt, ac[i].alt, msg, sizeof msg);
    logmsg("emergency squawk: %s", msg); tray_balloon(msg); break; }
}
static void spotter_tick(void) {   // feed new data to the daily list, and write it out every five minutes
  static int lastSeq = -1; static double lastFlush; if (!spotterOn) return;
  static Aircraft ac[MAX_AC]; AdsbStatus st; int n = adsb_snapshot(ac, MAX_AC, &st); double now = fw_now();
  if (st.ok && st.seq != lastSeq) { lastSeq = st.seq; spotter_feed(ac, n); }
  if (now - lastFlush > 300) { lastFlush = now; spotter_flush(); }
}
static void spotter_sync(void) {   // follow the setting and the place
  if (cfg.spotter && !spotterOn) { spotter_init(exeDir); spotterOn = 1; } else if (!cfg.spotter && spotterOn) { spotter_flush(); spotterOn = 0; }
  if (spotterOn) spotter_set_home(cfg.lat, cfg.lon, cfg.radiusKm);
}
static void save_cfg_keep_attach(void) {   // the tray changes settings while the program runs: keep the ini's own "attach" (auto), not the strategy in use right now
  int rt = cfg.attach; cfg.attach = (int)GetPrivateProfileIntA("flightwall", "attach", 7, iniPath); cfg_save(); cfg.attach = rt;
}
static void switch_place(int i) { if (i < 0 || i >= cfg.nPlaces) return; cfg_place_apply(i); save_cfg_keep_attach(); forceReload = forceLayout = 1; logmsg("switched to saved place %d: %s", i, cfg.place); }
static void switch_theme(int i) { if (i < 0 || i >= render_theme_count()) return; snprintf(cfg.theme, sizeof cfg.theme, "%s", render_theme_key(i)); save_cfg_keep_attach(); forceReload = forceLook = 1; logmsg("theme: %s", cfg.theme); }
static DWORD WINAPI message_thread(LPVOID p) { MessageBoxA(NULL, (char *)p, "FlightWall: today's sightings", MB_OK | MB_ICONINFORMATION); free(p); return 0; }   // its own thread: a message box must not freeze the wallpaper
static DWORD WINAPI update_thread(LPVOID manual) {   // asks GitHub which release is newest: only when the user chose it, never in secret
  if (!manual) Sleep(30000);
  char tag[40] = "", url[200] = ""; int ok = update_latest(tag, sizeof tag, url, sizeof url); char m[240];
  if (manual) {
    if (!ok) MessageBoxA(NULL, "Could not check for updates right now. GitHub may be unreachable, or no release has been published yet.", "FlightWall", MB_OK | MB_ICONINFORMATION);
    else if (version_newer(tag, FW_VERSION)) { snprintf(m, sizeof m, "FlightWall %s is available (you have %s).\n\nOpen the download page?", tag, FW_VERSION); if (MessageBoxA(NULL, m, "FlightWall", MB_YESNO | MB_ICONINFORMATION) == IDYES) ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL); }
    else { snprintf(m, sizeof m, "You have the latest version (%s).", FW_VERSION); MessageBoxA(NULL, m, "FlightWall", MB_OK | MB_ICONINFORMATION); } }
  else if (ok && version_newer(tag, FW_VERSION)) { snprintf(balloonText, sizeof balloonText, "FlightWall %s is available. Right-click this icon and choose Check for updates.", tag); PostMessageA(trayWndG, WM_TRAY_BALLOON, 0, 0); }
  return 0;
}
static void tray_menu(HWND owner) {
  HMENU m = CreatePopupMenu();
  AppendMenuA(m, MF_STRING, ID_PAUSE, paused_manual ? "Resume" : "Pause (freeze the picture, stop using the internet)"); AppendMenuA(m, MF_STRING, ID_REFRESH, "Refresh now");
  AppendMenuA(m, MF_SEPARATOR, 0, NULL);
  { HMENU pm = CreatePopupMenu(); int cur = cfg_place_current(); char lb[100];
    for (int i = 0; i < cfg.nPlaces; i++) AppendMenuA(pm, MF_STRING | (i == cur ? MF_CHECKED : 0), ID_PLACE0 + i, cfg.places[i].name);
    if (!cfg.nPlaces) AppendMenuA(pm, MF_STRING | MF_GRAYED, 0, "(none saved yet)");
    AppendMenuA(pm, MF_SEPARATOR, 0, NULL); snprintf(lb, sizeof lb, cur >= 0 ? "Update saved place (%.40s)" : "Save this place (%.40s)", cfg.place);
    AppendMenuA(pm, MF_STRING | (cur < 0 && cfg.nPlaces >= 8 ? MF_GRAYED : 0), ID_PLACE_SAVE, lb); if (cur >= 0) AppendMenuA(pm, MF_STRING, ID_PLACE_FORGET, "Forget this place");
    AppendMenuA(m, MF_POPUP, (UINT_PTR)pm, "My places"); }
  { HMENU sm = CreatePopupMenu(); AppendMenuA(sm, MF_STRING | (spotterOn ? 0 : MF_GRAYED), ID_SPOT_TODAY, "Today so far..."); AppendMenuA(sm, MF_STRING | (spotterOn ? 0 : MF_GRAYED), ID_SPOT_FILE, "Open the daily list"); if (!spotterOn) AppendMenuA(sm, MF_STRING | MF_GRAYED, 0, "(switched off in the settings)"); AppendMenuA(m, MF_POPUP, (UINT_PTR)sm, "Sightings"); }
  { HMENU tm = CreatePopupMenu(); int n = render_theme_count(); for (int i = 0; i < n; i++) AppendMenuA(tm, MF_STRING, ID_THEME0 + i, render_theme_label(i)); CheckMenuRadioItem(tm, ID_THEME0, ID_THEME0 + n - 1, ID_THEME0 + render_theme_index(cfg.theme), MF_BYCOMMAND); AppendMenuA(m, MF_POPUP, (UINT_PTR)tm, "Colour theme"); }
  AppendMenuA(m, MF_STRING | (cfg.logging ? MF_CHECKED : 0), ID_LOGGING, "Keep a log file (for troubleshooting)");
  AppendMenuA(m, MF_STRING | (icons_hidden_any() ? MF_CHECKED : 0), ID_ICONS, "Hide desktop icons (needed on recent Windows 11)");
  AppendMenuA(m, MF_STRING, ID_LOCATION, "Change location or look...");
  AppendMenuA(m, MF_STRING | (fw_startup_installed() ? MF_CHECKED : 0), ID_STARTUP, "Start with Windows"); AppendMenuA(m, MF_STRING, ID_UPDATE, "Check for updates..."); AppendMenuA(m, MF_STRING | (cfg.logging ? 0 : MF_GRAYED), ID_LOG, "Open log");
  AppendMenuA(m, MF_SEPARATOR, 0, NULL); AppendMenuA(m, MF_STRING, ID_UNINSTALL, "Uninstall FlightWall..."); AppendMenuA(m, MF_STRING, ID_QUIT, "Quit (back to my normal wallpaper)");
  POINT pt; GetCursorPos(&pt); SetForegroundWindow(owner); int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, owner, NULL); DestroyMenu(m);
  if (cmd == ID_PAUSE) { paused_manual = !paused_manual; logmsg(paused_manual ? "paused from tray" : "resumed from tray"); }
  else if (cmd == ID_REFRESH) adsb_refresh_now();
  else if (cmd == ID_LOCATION) ShellExecuteA(NULL, "open", exePath, "--reconfigure", exeDir, SW_SHOWNORMAL);
  else if (cmd == ID_LOG) ShellExecuteA(NULL, "open", logPath, NULL, exeDir, SW_SHOWNORMAL);
  else if (cmd == ID_STARTUP) fw_startup_set(exePath, exeDir, !fw_startup_installed());
  else if (cmd == ID_UPDATE) { HANDLE t = CreateThread(NULL, 0, update_thread, (LPVOID)1, 0, NULL); if (t) CloseHandle(t); }
  else if (cmd == ID_UNINSTALL) { if (MessageBoxA(owner, "Remove FlightWall and its settings from this PC?", "FlightWall", MB_YESNO | MB_ICONQUESTION) == IDYES) { fw_uninstall(); PostQuitMessage(0); } }
  else if (cmd == ID_QUIT) PostQuitMessage(0);
  else if (cmd >= ID_PLACE0 && cmd < ID_PLACE0 + 8) switch_place(cmd - ID_PLACE0);
  else if (cmd >= ID_THEME0 && cmd < ID_THEME0 + 32) switch_theme(cmd - ID_THEME0);
  else if (cmd == ID_ICONS) set_desktop_icons(!icons_hidden_any());
  else if (cmd == ID_LOGGING) { cfg.logging = !cfg.logging; save_cfg_keep_attach(); apply_logging(); if (cfg.logging) logmsg("log switched on from the tray"); }
  else if (cmd == ID_PLACE_SAVE) { int i = cfg_place_save_current(); if (i >= 0) { save_cfg_keep_attach(); snprintf(balloonText, sizeof balloonText, "Saved %s. Switch places from the FlightWall icon: My places.", cfg.places[i].name); tray_balloon(balloonText); logmsg("saved place %d: %s", i, cfg.places[i].name); } }
  else if (cmd == ID_PLACE_FORGET) { int i = cfg_place_current(); if (i >= 0) { cfg_place_forget(i); save_cfg_keep_attach(); logmsg("forgot saved place"); } }
  else if (cmd == ID_SPOT_TODAY) { spotter_flush(); char *t = malloc(900); if (t) { spotter_summary(t, 900); HANDLE th = CreateThread(NULL, 0, message_thread, t, 0, NULL); if (th) CloseHandle(th); else free(t); } }
  else if (cmd == ID_SPOT_FILE) { spotter_flush(); char p[MAX_PATH]; snprintf(p, sizeof p, "%sspotter.txt", exeDir); if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) MessageBoxA(owner, "Nothing has been written yet: the list starts once the first plane has been seen.", "FlightWall", MB_OK | MB_ICONINFORMATION); else ShellExecuteA(NULL, "open", p, NULL, exeDir, SW_SHOWNORMAL); }
}
static LRESULT CALLBACK trayproc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_FW_ICONS) { set_desktop_icons((int)w); return 0; } if (m == WM_TRAY && l == 0x405 /* NIN_BALLOONUSERCLICK */ && iconHintPending) { iconHintPending = 0; set_desktop_icons(1); return 0; } if (m == WM_FW_PLACE) { switch_place((int)w); return 0; } if (m == WM_FW_THEME) { switch_theme((int)w); return 0; } if (m == WM_TRAY_BALLOON) { tray_balloon(balloonText); return 0; } if (m == WM_TRAY) { if (l == WM_RBUTTONUP || l == WM_LBUTTONUP) tray_menu(h); return 0; } if (m == WM_CLOSE) { PostQuitMessage(0); return 0; } return DefWindowProcA(h, m, w, l); }
static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); BitBlt(dc, 0, 0, scrW, scrH, memdc, 0, 0, SRCCOPY); EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_PRINTCLIENT: BitBlt((HDC)w, 0, 0, scrW, scrH, memdc, 0, 0, SRCCOPY); return 0;
    case WM_WTSSESSION_CHANGE: if (w == WTS_SESSION_LOCK) paused_lock = 1; else if (w == WTS_SESSION_UNLOCK) paused_lock = 0; return 0;
    case WM_POWERBROADCAST: if (w == PBT_APMPOWERSTATUSCHANGE) { return TRUE; } else if (w == PBT_APMRESUMEAUTOMATIC || w == PBT_APMRESUMESUSPEND) { displayChanged = 1; adsb_refresh_now(); logmsg("woke from sleep: re-checking the screen and asking for fresh data"); } else if (w == PBT_POWERSETTINGCHANGE) { POWERBROADCAST_SETTING *s = (POWERBROADCAST_SETTING *)l; if (s->DataLength >= 4) paused_display = (*(DWORD *)s->Data == 0); } return TRUE;
    case WM_CLOSE: PostQuitMessage(0); return 0;
    case WM_DISPLAYCHANGE: case 0x02E0: displayChanged = 1; return 0;
  }
  return DefWindowProcA(h, m, w, l);
}
static HRGN occl_region; static RECT occl_screen; static char coverWhy[200];   // which window finished hiding the desktop, so the log can say why we paused
// Does this window really hide the desktop beneath it? (Not minimised or hidden, not ours, not an overlay host, not see-through.) On success r is its rectangle.
static int hides_desktop(HWND h, RECT *r) {
  if (h == hwnd || !IsWindowVisible(h) || IsIconic(h)) return 0; char cls[64]; GetClassNameA(h, cls, sizeof cls);
  if (!strcmp(cls, "WorkerW")) return 0;
  // Overlay hosts that cover the whole screen but draw almost nothing (NVIDIA GeForce Overlay is always there when its software is installed).
  if (!strcmp(cls, "CEF-OSC-WIDGET") || !strcmp(cls, "NarratorHelperWindow")) return 0;
  int cloaked = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked); if (cloaked) return 0;
  LONG ex = GetWindowLongA(h, GWL_EXSTYLE); if (ex & WS_EX_TRANSPARENT) return 0;
  if (ex & WS_EX_LAYERED) { BYTE al; DWORD f; if (!GetLayeredWindowAttributes(h, NULL, &al, &f) || ((f & LWA_ALPHA) && al < 250) || (f & LWA_COLORKEY)) return 0; }
  if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, r, sizeof *r))) GetWindowRect(h, r); return r->right - r->left >= 8 && r->bottom - r->top >= 8;
}
static BOOL CALLBACK occl_cb(HWND h, LPARAM lp) {
  (void)lp; char cls[64]; GetClassNameA(h, cls, sizeof cls); if (!strcmp(cls, "Progman")) return FALSE;   // everything below the desktop window is beneath the wallpaper
  RECT r; if (!hides_desktop(h, &r)) return TRUE; if (!strcmp(cls, "FlightWallWallpaper")) return TRUE;
  HRGN wr = CreateRectRgnIndirect(&r); CombineRgn(occl_region, occl_region, wr, RGN_DIFF); DeleteObject(wr); RECT box; int left = GetRgnBox(occl_region, &box) != NULLREGION;
  if (!left) { snprintf(coverWhy, sizeof coverWhy, "%s %ldx%ld at %ld,%ld", cls, r.right - r.left, r.bottom - r.top, r.left, r.top); }   // the window TYPE only: its title (a browser tab, an email subject) is private and is never written to the log
  return left;
}
static POINT hoverPt; static int hoverHit;
static BOOL CALLBACK point_cb(HWND h, LPARAM lp) { (void)lp; char cls[64]; GetClassNameA(h, cls, sizeof cls); if (!strcmp(cls, "Progman")) return FALSE; RECT r; if (hides_desktop(h, &r) && PtInRect(&r, hoverPt)) { hoverHit = 1; return FALSE; } return TRUE; }
static int cursor_on_desktop(POINT pt) { hoverPt = pt; hoverHit = 0; EnumWindows(point_cb, 0); return !hoverHit; }   // true when no window is in the way of the cursor, so the wallpaper is what it is pointing at
static int desktop_covered(void) {   // is every pixel of our monitor hidden behind other windows? then there is no point drawing
  occl_screen.left = g_monX; occl_screen.top = g_monY; occl_screen.right = g_monX + scrW; occl_screen.bottom = g_monY + scrH;
  coverWhy[0] = 0; occl_region = CreateRectRgnIndirect(&occl_screen); EnumWindows(occl_cb, 0); RECT box; int empty = GetRgnBox(occl_region, &box) == NULLREGION; DeleteObject(occl_region);
  // Not asking SHQueryUserNotificationState: it keeps saying "full-screen app" for a few seconds after the window has gone, which froze the wallpaper on an uncovered desktop. The window test above already catches real full-screen windows.
  return empty;
}
static HPOWERNOTIFY powerNotify;
static void unregister_notifications(void) { if (hwnd) WTSUnRegisterSessionNotification(hwnd); if (powerNotify) { UnregisterPowerSettingNotification(powerNotify); powerNotify = NULL; } }
static void register_notifications(void) { WTSRegisterSessionNotification(hwnd, NOTIFY_FOR_THIS_SESSION);
  GUID g = { 0x6fe69556, 0x704a, 0x47a0, { 0x8f, 0x24, 0xc2, 0x8d, 0x93, 0x6f, 0xda, 0x47 } }; powerNotify = RegisterPowerSettingNotification(hwnd, &g, DEVICE_NOTIFY_WINDOW_HANDLE); }
static BOOL CALLBACK monproc(HMONITOR h, HDC dc, LPRECT r, LPARAM lp) { (void)dc; (void)r; struct { RECT *r; int *n; HMONITOR prim; } *c = (void *)lp; if (h == c->prim || *c->n >= 8) return TRUE; MONITORINFO mi = { sizeof mi }; GetMonitorInfoA(h, &mi); c->r[(*c->n)++] = mi.rcMonitor; return TRUE; }
int fw_list_monitors(RECT *out, int max) {   // primary first, then the others in the order Windows lists them
  int nm = 0; HMONITOR prim = MonitorFromPoint((POINT){ 0, 0 }, MONITOR_DEFAULTTOPRIMARY); MONITORINFO mi = { sizeof mi }; GetMonitorInfoA(prim, &mi); out[nm++] = mi.rcMonitor;
  struct { RECT *r; int *n; HMONITOR prim; } ctx = { out, &nm, prim }; if (max >= 8) EnumDisplayMonitors(NULL, NULL, monproc, (LPARAM)&ctx); return nm;
}
static void pick_monitor(int *mx, int *my, int *w, int *h) {
  RECT mons[8]; int nm = fw_list_monitors(mons, 8);
  int idx = cfg.monitor; if (idx < 0 || idx >= nm) idx = 0; *mx = mons[idx].left; *my = mons[idx].top; *w = mons[idx].right - mons[idx].left; *h = mons[idx].bottom - mons[idx].top;
}
static int battNow;   // running on battery with the saver on: draw fewer frames
static int on_battery(void) { SYSTEM_POWER_STATUS s; return GetSystemPowerStatus(&s) && s.ACLineStatus == 0; }
static DWORD base_ms(void) { int f = cfg.fps; if (battNow && f > 4) f = 4; return 1000 / f; }
static volatile int wakeCheck; static volatile DWORD wakeAt;
static void CALLBACK on_window_event(HWINEVENTHOOK h, DWORD ev, HWND w, LONG idObj, LONG idChild, DWORD thr, DWORD t) { (void)h; (void)ev; (void)w; (void)idObj; (void)idChild; (void)thr; (void)t; wakeCheck = 1; wakeAt = GetTickCount(); }
static void pump(void) { MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) quitRequested = 1; TranslateMessage(&m); DispatchMessageA(&m); } }

static void recreate_window(void) {   // tear down the desktop window and attach a fresh one with whatever cfg.attach now says
  unregister_notifications(); if (IsWindow(hwnd)) DestroyWindow(hwnd);
  hwnd = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, "FlightWallWallpaper", "FlightWall", WS_POPUP, g_monX, g_monY, scrW, scrH, NULL, NULL, GetModuleHandleA(NULL), NULL);
  register_notifications(); hostParent = NULL; attach_to_desktop(); render_invalidate(); redraw();
}

/* ---- headless: save one frame as a picture (for testing, and for the wizard's own checks) ------------------------------ */
static int write_bmp(const char *path) {
  FILE *f = fopen(path, "wb"); if (!f) return 0; BITMAPFILEHEADER fh = { 0 }; BITMAPINFOHEADER ih = { 0 };
  fh.bfType = 0x4d42; fh.bfOffBits = 54; fh.bfSize = 54 + (DWORD)((size_t)scrW * scrH * 4); ih.biSize = 40; ih.biWidth = scrW; ih.biHeight = -scrH; ih.biPlanes = 1; ih.biBitCount = 32;
  fwrite(&fh, 14, 1, f); fwrite(&ih, 40, 1, f); fwrite(pixels, 4, (size_t)scrW * scrH, f); fclose(f); return 1;
}

int main(int argc, char **argv) {
  int benchN = 0;
  const char *frameOut = NULL, *fixture = NULL, *fetchOut = NULL; int routesForced = 0, W = 1920, H = 1080, wizardMode = -1, wizardPage = 0, autoClose = 0, doRun = 0, doQuit = 0;
  GetModuleFileNameA(NULL, exePath, MAX_PATH); strcpy(exeDir, exePath); { char *s = strrchr(exeDir, '\\'); if (s) s[1] = 0; }
  snprintf(iniPath, sizeof iniPath, "%sflightwall.ini", exeDir); snprintf(logPath, sizeof logPath, "%sflightwall.log", exeDir);
  strcpy(logPathCopy, logPath); SetUnhandledExceptionFilter(crash_filter); cfg_load(); logEnabled = cfg.logging;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--frame") && i + 1 < argc) frameOut = argv[++i];
    else if (!strcmp(argv[i], "--fixture") && i + 1 < argc) fixture = argv[++i];
    else if (!strcmp(argv[i], "--fetchtest") && i + 1 < argc) fetchOut = argv[++i];
    else if (!strcmp(argv[i], "--size") && i + 1 < argc) sscanf(argv[++i], "%dx%d", &W, &H);
    else if (!strcmp(argv[i], "--lat") && i + 1 < argc) cfg.lat = atof(argv[++i]);
    else if (!strcmp(argv[i], "--lon") && i + 1 < argc) cfg.lon = atof(argv[++i]);
    else if (!strcmp(argv[i], "--radius") && i + 1 < argc) cfg.radiusKm = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--place") && i + 1 < argc) { strncpy(cfg.place, argv[++i], sizeof cfg.place - 1); }
    else if (!strcmp(argv[i], "--theme") && i + 1 < argc) { strncpy(cfg.theme, argv[++i], sizeof cfg.theme - 1); }
    else if (!strcmp(argv[i], "--font") && i + 1 < argc) cfg.fontPx = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--t") && i + 1 < argc) animOffset = atof(argv[++i]);
    else if (!strcmp(argv[i], "--seq") && i + 1 < argc) seqN = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--step") && i + 1 < argc) seqStep = atof(argv[++i]);
    else if (!strcmp(argv[i], "--cursor-end") && i + 1 < argc) { sscanf(argv[++i], "%d,%d", &curEndX, &curEndY); }
    else if (!strcmp(argv[i], "--bench") && i + 1 < argc) benchN = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--wizard")) wizardMode = 0;
    else if (!strcmp(argv[i], "--reconfigure")) wizardMode = 1;
    else if (!strcmp(argv[i], "--page") && i + 1 < argc) wizardPage = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--autoclose") && i + 1 < argc) autoClose = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--updatecheck") && i + 1 < argc) { char tag[40] = "", url[200] = ""; int ok = update_latest(tag, sizeof tag, url, sizeof url); FILE *f = fopen(argv[++i], "w"); if (f) { fprintf(f, "ok=%d tag=%s newer_than_%s=%d url=%s\n", ok, tag, FW_VERSION, ok && version_newer(tag, FW_VERSION), url); fclose(f); } return ok ? 0 : 1; }
    else if (!strcmp(argv[i], "--routes")) routesForced = 1;
    else if (!strcmp(argv[i], "--cursor") && i + 1 < argc) { int cx = -1, cy = -1; sscanf(argv[++i], "%d,%d", &cx, &cy); render_set_cursor(cx, cy); seqCurX = cx; seqCurY = cy; testCursor = 1; }
    else if (!strcmp(argv[i], "--offscreen")) fw_wizard_offscreen = 1;
    else if (!strcmp(argv[i], "--crashtest")) { logmsg("crash test: about to fail on purpose"); *(volatile int *)0 = 1; }   // test hook: proves the crash line reaches the log
    else if (!strcmp(argv[i], "--selftest") && i + 1 < argc) return fw_selftest(argv[++i]);
    else if (!strcmp(argv[i], "--run")) doRun = 1;
    else if (!strcmp(argv[i], "--quit")) doQuit = 1;
    else if (!strcmp(argv[i], "--uninstall-ask")) { // what the Start menu entry runs: ask first, then remove everything
      if (MessageBoxA(NULL, "Remove FlightWall and its settings from this PC?", "FlightWall", MB_YESNO | MB_ICONQUESTION | MB_SETFOREGROUND) != IDYES) return 0; return fw_uninstall() ? 0 : 1; }
    else if (!strcmp(argv[i], "--uninstall")) { int ok = fw_uninstall(); return ok ? 0 : 1; }
    else if (!strcmp(argv[i], "--install")) { // silent install with the settings already in flightwall.ini next to this program; --startup / --startmenu add the shortcuts
      int su = 0, sm = 0; for (int j = 1; j < argc; j++) { if (!strcmp(argv[j], "--startup")) su = 1; if (!strcmp(argv[j], "--startmenu")) sm = 1; }
      int ok = fw_install(exePath, su, sm); logmsg("silent install: %d", ok); return ok ? 0 : 1; }
  }
  if (doQuit) { HANDLE ev = OpenEventA(EVENT_MODIFY_STATE, FALSE, "FlightWallQuit"); if (ev) { SetEvent(ev); CloseHandle(ev); return 0; } return 1; }

  if (fetchOut) { // a network check: ask the feed once and write what came back
    Aircraft *ac = malloc(sizeof(Aircraft) * MAX_AC); AdsbStatus st; adsb_start(cfg.lat, cfg.lon, 135, 8);
    for (int i = 0; i < 160; i++) { Sleep(100); int n = adsb_snapshot(ac, MAX_AC, &st); if (st.ok) { (void)n; break; } }
    adsb_snapshot(ac, MAX_AC, &st); FILE *f = fopen(fetchOut, "w"); if (f) { fprintf(f, "ok=%d count=%d source=%s error=%s\n", st.ok, st.count, st.source, st.error);
      for (int i = 0; i < st.count && i < 5; i++) fprintf(f, "%s %s %s alt=%.0f gs=%.0f trk=%.0f lat=%.3f lon=%.3f\n", ac[i].hex, ac[i].flight, ac[i].type, ac[i].alt, ac[i].gs, ac[i].track, ac[i].lat, ac[i].lon); fclose(f); }
    adsb_stop(); return st.ok ? 0 : 1; }

  if (routesForced) cfg.routes = 1;
  if (frameOut) { // headless: render one frame into a picture
    HDC sdc = GetDC(NULL); memdc = CreateCompatibleDC(sdc); ReleaseDC(NULL, sdc); create_dib(W, H); render_setup(memdc, W, H);
    static Aircraft ac[MAX_AC]; AdsbStatus st; memset(&st, 0, sizeof st); int n = 0;
    if (fixture) { n = adsb_load_fixture(fixture, ac, MAX_AC); st.ok = n >= 0; st.count = n < 0 ? 0 : n; strcpy(st.source, "fixture"); st.seq = 1; if (n < 0) { n = 0; strcpy(st.error, "fixture unreadable"); } }
    else { adsb_start(cfg.lat, cfg.lon, render_query_nm(), 8); for (int i = 0; i < 160; i++) { Sleep(100); adsb_snapshot(ac, MAX_AC, &st); if (st.ok) break; } n = adsb_snapshot(ac, MAX_AC, &st); adsb_stop(); }
    if (cfg.routes) route_start();
    render_frame(memdc, fw_now(), ac, n, &st); if (cfg.routes) { Sleep(4000 + 1300 * (n > 6 ? 6 : n)); }   // first sight of every plane (with routes on, wait for the lookups too), so the second picture shows them settled
    if (benchN) { // time what an animated wallpaper really does each frame: build the picture, draw what changed, make it opaque, count the pixels touched
      double t0 = fw_now(), base = fw_now() + 5.0; long px = 0, rects = 0;
      for (int i = 0; i < benchN; i++) { render_frame(memdc, base + i * 0.125, ac, n, &st); GdiFlush(); const RECT *rc; int nr = render_dirty(&rc); rects += nr;
        for (int k = 0; k < nr; k++) { int l = rc[k].left < 0 ? 0 : rc[k].left, t = rc[k].top < 0 ? 0 : rc[k].top, r = rc[k].right > W ? W : rc[k].right, b = rc[k].bottom > H ? H : rc[k].bottom;
          for (int y = t; y < b; y++) for (int x = l; x < r; x++) pixels[(size_t)y * W + x] |= 0xff000000u; if (r > l && b > t) px += (long)(r - l) * (b - t); } }
      double ms = (fw_now() - t0) * 1000 / benchN; char out[MAX_PATH]; snprintf(out, sizeof out, "%s.txt", frameOut); FILE *bf = fopen(out, "w");
      if (bf) { fprintf(bf, "frames=%d\nms_per_frame=%.3f\navg_dirty_rects=%.1f\navg_dirty_pixels=%ld of %d\ncpu_at_8fps_percent=%.2f\ncpu_at_15fps_percent=%.2f\n", benchN, ms, (double)rects / benchN, px / benchN, W * H, ms * 8 / 10.0, ms * 15 / 10.0); fclose(bf); } }
    if (seqN > 0) { // a run of numbered pictures (frameOut-000.bmp, ...) from this one process; the cursor glides from --cursor to --cursor-end, then stays
      double t0 = fw_now() + animOffset; int sx = -1, sy = -1; { /* start comes from --cursor */ sx = seqCurX; sy = seqCurY; } int okAll = 1;
      for (int f = 0; f < seqN; f++) { if (curEndX >= 0 && sx >= 0) { double u = seqN > 1 ? (double)f / ((seqN - 1) * 0.45) : 1; if (u > 1) u = 1;   // arrives after about half the run and stays, so the hover card has time on screen
           render_set_cursor((int)(sx + (curEndX - sx) * u), (int)(sy + (curEndY - sy) * u)); }
        render_frame(memdc, t0 + f * seqStep, ac, n, &st); GdiFlush(); for (size_t i = 0, N = (size_t)W * H; i < N; i++) pixels[i] |= 0xff000000u;
        char name[MAX_PATH]; snprintf(name, sizeof name, "%s-%03d.bmp", frameOut, f); okAll &= write_bmp(name); }
      return okAll ? 0 : 1; }
    render_frame(memdc, fw_now() + animOffset, ac, n, &st); GdiFlush(); for (size_t i = 0, N = (size_t)W * H; i < N; i++) pixels[i] |= 0xff000000u;
    int ok = write_bmp(frameOut); logmsg("frame %s: %d aircraft, %dx%d, written=%d", frameOut, n, W, H, ok); return ok ? 0 : 1; }

  // Decide what a plain double-click should do: set up, or run.
  char inst[MAX_PATH]; fw_install_dir(inst, sizeof inst); int inInstallDir = !_strnicmp(exePath, inst, strlen(inst));
  if (wizardMode >= 0 || (!doRun && !(inInstallDir && cfg.configured))) return wizard_run(wizardMode < 0 ? 0 : wizardMode, exePath, wizardPage, autoClose);
  if (!cfg.configured) return wizard_run(0, exePath, 0, 0);

  HANDLE mutex = CreateMutexA(NULL, TRUE, "FlightWallWallpaper"); if (GetLastError() == ERROR_ALREADY_EXISTS) { logmsg("already running"); return 2; }
  HANDLE quitEv = CreateEventA(NULL, TRUE, FALSE, "FlightWallQuit");
  typedef BOOL (WINAPI *SetCtx)(HANDLE); SetCtx setctx = (SetCtx)GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDpiAwarenessContext"); if (setctx) setctx((HANDLE)-4); else SetProcessDPIAware();
  int monX, monY, MW, MH; pick_monitor(&monX, &monY, &MW, &MH); g_monX = monX; g_monY = monY; { char os[80]; os_version_text(os, sizeof os); logmsg("FlightWall %s starting on %s", FW_VERSION, os); } logmsg("start: monitor %dx%d at (%d,%d)", MW, MH, monX, monY); spotter_sync();
  WNDCLASSA wc = { 0 }; wc.lpfnWndProc = wndproc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "FlightWallWallpaper"; wc.hIcon = LoadIconA(wc.hInstance, MAKEINTRESOURCEA(1)); RegisterClassA(&wc);
  hwnd = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName, "FlightWall", WS_POPUP, monX, monY, MW, MH, NULL, NULL, wc.hInstance, NULL);
  create_dib(MW, MH); apply_layout();
  lockAttach = (int)GetPrivateProfileIntA("flightwall", "attach_lock", 0, iniPath); int autoAttach = cfg.attach == 7 && !lockAttach, lastHidden = icons_hidden(); if (autoAttach) cfg.attach = lastHidden ? 5 : 7;
  logmsg("desktop icons hidden: %d; attaching with strategy %d", lastHidden, cfg.attach);
  redraw(); attach_to_desktop(); log_desktop_tree("after attaching"); render_invalidate(); redraw();
  WNDCLASSA tc = { 0 }; tc.lpfnWndProc = trayproc; tc.hInstance = wc.hInstance; tc.lpszClassName = "FlightWallTray"; RegisterClassA(&tc);
  HWND trayWnd = CreateWindowExA(0, tc.lpszClassName, "", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL); trayWndG = trayWnd; tray_add(trayWnd); icon_hint();
  if (cfg.updateCheck) { HANDLE t = CreateThread(NULL, 0, update_thread, (LPVOID)0, 0, NULL); if (t) CloseHandle(t); }
  register_notifications();
  // Windows tells us the instant windows are minimised (Win+D) or the foreground changes, so the wallpaper wakes at once instead of at its next look.
  SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL, on_window_event, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
  SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND, NULL, on_window_event, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

  battNow = cfg.batterySaver && on_battery(); DWORD baseMs = base_ms(), frameMs = baseMs, lastWatch = 0, lastSpot = 0, lastBatt = 0, lastOccl = 0, lastIni = 0, visibleSince = 0, recheckAt = 0; int paused = 0, attachVerified = 0, attachTry = 0; double ema = 0;
  for (;;) {
    DWORD r = MsgWaitForMultipleObjects(1, &quitEv, FALSE, paused ? 200 : frameMs, QS_ALLINPUT); if (r == WAIT_OBJECT_0) break;
    pump(); if (quitRequested) break; DWORD now = GetTickCount();
    if (now - lastOccl > 1000 && (!IsWindow(hwnd) || (hostParent && !IsWindow(hostParent)))) { // Explorer restarted: wait for it to rebuild the desktop, then attach again
      HWND pm = FindWindowA("Progman", NULL); if (!pm || !FindWindowExA(pm, NULL, "SHELLDLL_DefView", NULL)) { lastOccl = now; continue; }
      logmsg("desktop window gone: recreating"); recreate_window(); lastOccl = now; attachVerified = 0; attachTry = 0; visibleSince = 0; continue; }
    if (now - lastIni > 2000) { lastIni = now;
      if (cfg_changed() || forceReload) { forceReload = 0; int relayout = forceLayout, relook = forceLook; forceLayout = forceLook = 0; FwConfig old = cfg; int keep = cfg.attach; cfg_load(); apply_logging(); logmsg("settings changed"); spotter_sync(); autoAttach = cfg.attach == 7 && !lockAttach; cfg.attach = autoAttach ? keep : cfg.attach;
        if (relayout || old.lat != cfg.lat || old.lon != cfg.lon || old.radiusKm != cfg.radiusKm || old.fontPx != cfg.fontPx) apply_layout();
        else if (relook || strcmp(old.theme, cfg.theme)) { render_setup(memdc, scrW, scrH); logmsg("look changed: theme %s (the data feed is left alone)", cfg.theme); }   // a new theme only repaints: no new request to the plane service
        sync_routes(); battNow = cfg.batterySaver && on_battery(); baseMs = base_ms(); frameMs = baseMs; render_invalidate(); redraw(); }
      if (autoAttach && icons_hidden() != lastHidden) { lastHidden = !lastHidden; cfg.attach = lastHidden ? 5 : 7; logmsg("desktop icons are now %s: re-attaching with strategy %d", lastHidden ? "hidden" : "shown", cfg.attach);
        recreate_window(); attachVerified = 0; attachTry = 0; visibleSince = 0; if (!lastHidden) icon_hint(); else iconHintPending = 0; } }
    if (wakeCheck || now - lastOccl > (paused ? 200 : 500)) { wakeCheck = 0; lastOccl = now; int p = paused_lock || paused_display || paused_manual || desktop_covered(); if (p != paused) { paused = p; route_set_paused(paused); adsb_set_paused(paused && !(cfg.watch[0] && !paused_lock && !paused_display && !paused_manual)); if (paused) logmsg("paused (%s)", paused_lock ? "session locked" : paused_display ? "display off" : paused_manual ? "paused from the tray menu" : coverWhy[0] ? coverWhy : "full-screen app"); else { DWORD lag = wakeAt ? GetTickCount() - wakeAt : 0; logmsg("resumed (%lu ms after Windows reported the change)", (unsigned long)lag); wakeAt = 0; render_invalidate(); } } }
    if (now - lastBatt > 5000) { lastBatt = now; int nb = cfg.batterySaver && on_battery(); if (nb != battNow) { battNow = nb; baseMs = base_ms(); frameMs = baseMs; logmsg(nb ? "on battery: drawing at most 4 frames a second" : "on mains power: back to %d frames a second", cfg.fps); } }
    if (cfg.watch[0] && now - lastWatch > 3000) { lastWatch = now; check_watch(); }
    if (now - lastSpot > 3000) { lastSpot = now; if (!paused) { if (cfg.emergency) check_emergency(); } spotter_tick(); }
    if (displayChanged) { displayChanged = 0; int mx, my, w, h; pick_monitor(&mx, &my, &w, &h);
      if (mx != g_monX || my != g_monY || w != scrW || h != scrH) { g_monX = mx; g_monY = my; create_dib(w, h); POINT org = { mx, my }; HWND par = GetParent(hwnd); if (par) ScreenToClient(par, &org);
        SetWindowPos(hwnd, NULL, org.x, org.y, w, h, SWP_NOZORDER | SWP_NOACTIVATE); apply_layout(); redraw(); } }
    if (paused) { visibleSince = 0; continue; }
    { double t0 = fw_now(); redraw(); double ms = (fw_now() - t0) * 1000; ema = ema * 0.9 + ms * 0.1; drawMs += ms; drawFrames++;
      static DWORD lastRep; if (now - lastRep > 60000) { if (lastRep) logmsg("last minute: %d frames, drawing %.2f ms each (%.1f%% of one core), %d fps target", drawFrames, drawMs / (drawFrames ? drawFrames : 1), drawMs / 600.0, drawFrames, 1000 / baseMs); lastRep = now; drawMs = 0; drawFrames = 0; }   // if drawing ever takes a big share of the frame, slow down rather than hog the CPU
      DWORD need = (DWORD)(ema * 3.5); frameMs = need > baseMs ? (need > 250 ? 250 : need) : baseMs; }
    if (!visibleSince) visibleSince = now;
    if (recheckAt && now >= recheckAt) { recheckAt = 0; attachVerified = 0; attachTry = 0; }
    if (!attachVerified && now - visibleSince > 2500) { // the desktop has been visible a while: is our picture really on it?
      int v = screen_shows_us();
      if (v < 0) visibleSince = now + 7500; else if (v) { attachVerified = 1; logmsg("attachment verified (strategy %d)", cfg.attach); }
      else if (lockAttach) { attachVerified = 1; logmsg("attach locked: staying with strategy %d although the picture is not visible", cfg.attach); }
      else { int next = -1; HWND pmw = FindWindowA("Progman", NULL); int raisedDesk = pmw && (GetWindowLongA(pmw, GWL_EXSTYLE) & 0x00200000L);   // such a desktop never shows children of Progman, so 1, 2 and 3 would only waste a few seconds each
        while (attachTry < (int)(sizeof ATTACH_ORDER / sizeof ATTACH_ORDER[0])) { int c = ATTACH_ORDER[attachTry++]; if (c == cfg.attach) continue; if (raisedDesk && (c == 1 || c == 2 || c == 3)) continue; next = c; break; }
        if (next < 0) { attachVerified = 1; attachTry = 0; logmsg("no strategy verified; back to the default, will re-check in 5 minutes"); recheckAt = now + 300000; cfg.attach = lastHidden ? 5 : 7; recreate_window(); }
        else { logmsg("not visible with strategy %d; trying %d", cfg.attach, next); cfg.attach = next; recreate_window(); visibleSince = now; } } }
  }
  if (spotterOn) spotter_flush();
  adsb_stop(); route_stop(); tray_remove(); render_free(); logmsg("quit"); if (mutex) CloseHandle(mutex); return 0;
}
