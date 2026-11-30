// The installer and the setup wizard. One program does both jobs: it copies itself into
// %LOCALAPPDATA%\FlightWall, writes the settings, makes shortcuts, and registers itself so it shows up in
// Windows' Installed apps list. Nothing needs administrator rights and nothing is installed system-wide.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "install.h"
#include "config.h"
#include "world.h"
#include "render.h"
#include "update.h"
#include <math.h>

#define APP_NAME "FlightWall"
#define APP_VERSION FW_VERSION
#define UNINST_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\FlightWall"

int fw_make_shortcut(const char *target, const char *args, const char *workdir, const char *desc, const char *linkPath) {
  CoInitialize(NULL); IShellLinkA *sl = NULL; IPersistFile *pf = NULL; int ok = 0;
  if (SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkA, (void **)&sl))) {
    sl->lpVtbl->SetPath(sl, target); if (args && *args) sl->lpVtbl->SetArguments(sl, args);
    if (workdir) sl->lpVtbl->SetWorkingDirectory(sl, workdir); if (desc) sl->lpVtbl->SetDescription(sl, desc); sl->lpVtbl->SetIconLocation(sl, target, 0);
    if (SUCCEEDED(sl->lpVtbl->QueryInterface(sl, &IID_IPersistFile, (void **)&pf))) { wchar_t wp[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, linkPath, -1, wp, MAX_PATH); ok = SUCCEEDED(pf->lpVtbl->Save(pf, wp, TRUE)); pf->lpVtbl->Release(pf); }
    sl->lpVtbl->Release(sl); }
  CoUninitialize(); return ok;
}
void fw_install_dir(char *out, size_t n) { char base[MAX_PATH]; SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, base); snprintf(out, n, "%s\\FlightWall", base); }
static void link_named(int csidl, const char *name, char *out, size_t n) { char base[MAX_PATH]; SHGetFolderPathA(NULL, csidl, NULL, 0, base); snprintf(out, n, "%s\\%s.lnk", base, name); }
static void link_path(int csidl, char *out, size_t n) { link_named(csidl, "FlightWall", out, n); }
// The Start menu entries: found by typing "flightwall" in Start, even when the tray icon is hidden behind the arrow.
static const char *START_LINKS[][3] = { { "FlightWall", "--run", "Live aircraft wallpaper" }, { "Stop FlightWall", "--quit", "Stop the wallpaper (your normal wallpaper comes back)" }, { "Uninstall FlightWall", "--uninstall-ask", "Remove FlightWall and its settings from this PC" } };
void fw_unblock_file(const char *path) { char ads[MAX_PATH + 24]; snprintf(ads, sizeof ads, "%s:Zone.Identifier", path); DeleteFileA(ads); }
int fw_wait_for_window(const char *cls, int ms) { DWORD t0 = GetTickCount(); do { if (FindWindowExA(HWND_MESSAGE, NULL, cls, NULL)) return 1; Sleep(150); } while ((int)(GetTickCount() - t0) < ms); return FindWindowExA(HWND_MESSAGE, NULL, cls, NULL) != NULL; }
int fw_is_installed(void) { char d[MAX_PATH], e[MAX_PATH]; fw_install_dir(d, sizeof d); snprintf(e, sizeof e, "%s\\FlightWall.exe", d); return GetFileAttributesA(e) != INVALID_FILE_ATTRIBUTES; }
int fw_startup_installed(void) { char p[MAX_PATH]; link_path(CSIDL_STARTUP, p, sizeof p); return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }
int fw_startup_set(const char *exe, const char *dir, int on) { char p[MAX_PATH]; link_path(CSIDL_STARTUP, p, sizeof p); if (!on) return DeleteFileA(p) || GetLastError() == ERROR_FILE_NOT_FOUND; return fw_make_shortcut(exe, "--run", dir, "FlightWall", p); }
static void reg_str(HKEY k, const char *name, const char *val) { RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)val, (DWORD)strlen(val) + 1); }
static void reg_dw(HKEY k, const char *name, DWORD v) { RegSetValueExA(k, name, 0, REG_DWORD, (const BYTE *)&v, sizeof v); }
static void stop_running(void) { HANDLE ev = OpenEventA(EVENT_MODIFY_STATE, FALSE, "FlightWallQuit"); if (ev) { SetEvent(ev); CloseHandle(ev); Sleep(900); } }

int fw_install(const char *srcExe, int startup, int startmenu) {
  char dir[MAX_PATH], exe[MAX_PATH], ini[MAX_PATH], link[MAX_PATH]; fw_install_dir(dir, sizeof dir); CreateDirectoryA(dir, NULL);
  snprintf(exe, sizeof exe, "%s\\FlightWall.exe", dir); snprintf(ini, sizeof ini, "%s\\flightwall.ini", dir);
  stop_running();
  if (_stricmp(srcExe, exe)) { // an older copy may still be shutting down, and Windows will not overwrite a program that is open: keep trying for a few seconds
    int copied = 0; for (int i = 0; i < 30 && !copied; i++) { copied = CopyFileA(srcExe, exe, FALSE); if (!copied) Sleep(300); } if (!copied) return 0; fw_unblock_file(exe); }   // the person chose to run this setup, so the copy it makes is not a fresh download: without this Windows asks (or blocks) again at the first launch
  if (cfg.nPlaces == 0 && GetFileAttributesA(ini) != INVALID_FILE_ATTRIBUTES) cfg_places_from(ini);   // reinstalling over an old copy keeps its saved places
  { char saved[MAX_PATH]; strcpy(saved, iniPath); strcpy(iniPath, ini); int ok = cfg_save(); strcpy(iniPath, saved); if (!ok) return 0; }
  if (startmenu) for (int i = 0; i < 3; i++) { link_named(CSIDL_PROGRAMS, START_LINKS[i][0], link, sizeof link); fw_make_shortcut(exe, START_LINKS[i][1], dir, START_LINKS[i][2], link); }
  fw_startup_set(exe, dir, startup);
  { HKEY k; if (RegCreateKeyExA(HKEY_CURRENT_USER, UNINST_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL) == ERROR_SUCCESS) {
      char icon[MAX_PATH + 4], un[MAX_PATH + 16]; snprintf(icon, sizeof icon, "%s,0", exe); snprintf(un, sizeof un, "\"%s\" --uninstall", exe);
      reg_str(k, "DisplayName", "FlightWall (live aircraft wallpaper)"); reg_str(k, "DisplayVersion", APP_VERSION); reg_str(k, "Publisher", "FlightWall"); reg_str(k, "InstallLocation", dir);
      reg_str(k, "DisplayIcon", icon); reg_str(k, "UninstallString", un); reg_dw(k, "NoModify", 1); reg_dw(k, "NoRepair", 1); reg_dw(k, "EstimatedSize", 2200); RegCloseKey(k); } }
  return 1;
}
int fw_uninstall(void) {
  char dir[MAX_PATH], link[MAX_PATH], cur[MAX_PATH]; fw_install_dir(dir, sizeof dir); stop_running();
  for (int i = 0; i < 3; i++) { link_named(CSIDL_PROGRAMS, START_LINKS[i][0], link, sizeof link); DeleteFileA(link); } link_path(CSIDL_STARTUP, link, sizeof link); DeleteFileA(link);
  RegDeleteKeyA(HKEY_CURRENT_USER, UNINST_KEY); GetModuleFileNameA(NULL, cur, MAX_PATH);
  char cmd[MAX_PATH * 2];   // the folder cannot be deleted while this program is still running from it, so a hidden command does it a few seconds later
  snprintf(cmd, sizeof cmd, "/c timeout /t 3 /nobreak >nul & rmdir /s /q \"%s\"", dir); ShellExecuteA(NULL, "open", "cmd.exe", cmd, NULL, SW_HIDE); return 1;
}

/* ---- the wizard window --------------------------------------------------------------------------------------------- */
enum { ID_BACK = 100, ID_NEXT, ID_UNINST, ID_SEARCH, ID_LIST, ID_LAT, ID_LON, ID_RADIUS, ID_THEME, ID_FONT, ID_CALL, ID_TYPE, ID_ALT, ID_SPEED, ID_AIRP, ID_CITY, ID_TRAIL, ID_STARTUP, ID_MENU, ID_SUMMARY, ID_MONITOR, ID_MONLBL, ID_NAMES, ID_BATT, ID_UPD, ID_WATCH, ID_PREVIEW, ID_INSTALLINFO, ID_ROUTES, ID_BOARD, ID_EMERG, ID_SPOT };
#define NPAGES 5
static HWND win, hBack, hNext, hUninst, pageCtl[NPAGES][24]; static int pageN[NPAGES];
static HFONT fNormal, fTitle, fBig; static int dpi = 96, page, wmode, selPlace = -1, programmatic, matches[400], nmatch, *byPop, nmon;
static HBITMAP previewBmp;
int fw_wizard_offscreen;   // test mode (--offscreen): the window sits off the screen, never takes focus, and installs, saves and uninstalls nothing
static char srcExe[MAX_PATH]; static int radii[] = { 25, 40, 100, 250, 500, 1000 }, fonts[] = { 0, 12, 16, 20 };
#define SS(px) MulDiv(px, dpi, 96)
static HWND mk(int pg, const char *cls, const char *text, DWORD style, int x, int y, int w, int h, int id, HFONT f) {
  HWND c = CreateWindowExA(0, cls, text, WS_CHILD | style, SS(x), SS(y), SS(w), SS(h), win, (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);
  SendMessageA(c, WM_SETFONT, (WPARAM)(f ? f : fNormal), TRUE); pageCtl[pg][pageN[pg]++] = c; return c;
}
static HWND ctl(int id) { return GetDlgItem(win, id); }
static int checked(int id) { return SendMessageA(ctl(id), BM_GETCHECK, 0, 0) == BST_CHECKED; }
static void setcheck(int id, int v) { SendMessageA(ctl(id), BM_SETCHECK, v ? BST_CHECKED : BST_UNCHECKED, 0); }
static int lower(const char *s, char *out, int n) { int i = 0; for (; s[i] && i < n - 1; i++) out[i] = (char)tolower((unsigned char)s[i]); out[i] = 0; return i; }

static const char *label_name(int i) { return WORLD_LABEL_NAMES + WORLD_LABELS[i].off; }
static int cmp_pop(const void *a, const void *b) { return WORLD_LABELS[*(const int *)b].pop - WORLD_LABELS[*(const int *)a].pop; }
static void fill_list(void) {   // every place of 15,000 people or more (GeoNames), biggest first
  if (!byPop) { byPop = malloc(sizeof(int) * WORLD_NLABELS); if (!byPop) return; for (int i = 0; i < WORLD_NLABELS; i++) byPop[i] = i; qsort(byPop, WORLD_NLABELS, sizeof(int), cmp_pop); }
  char q[80], t[160], full[200]; GetWindowTextA(ctl(ID_SEARCH), t, sizeof t); lower(t, q, sizeof q); HWND lb = ctl(ID_LIST);
  SendMessageA(lb, LB_RESETCONTENT, 0, 0); nmatch = 0; int qlen = (int)strlen(q);
  for (int pass = 0; pass < 2 && nmatch < 400; pass++)
    for (int k = 0; k < WORLD_NLABELS && nmatch < 400; k++) {
      int i = byPop[k]; const WorldLabel *p = &WORLD_LABELS[i]; char nm[100], both[200]; lower(label_name(i), nm, sizeof nm); snprintf(full, sizeof full, "%s, %s", label_name(i), p->cc); lower(full, both, sizeof both);
      int hit;
      if (!qlen) hit = pass == 0 && p->pop >= 4000000; else if (pass == 0) hit = !strncmp(nm, q, qlen); else hit = strstr(both, q) && strncmp(nm, q, qlen);
      if (!hit) continue;
      char shown[220]; if (p->pop >= 1000000) snprintf(shown, sizeof shown, "%s   (%.1f million)", full, p->pop / 1e6); else snprintf(shown, sizeof shown, "%s   (%d thousand)", full, p->pop / 1000);
      int at = (int)SendMessageA(lb, LB_ADDSTRING, 0, (LPARAM)shown); SendMessageA(lb, LB_SETITEMDATA, at, i); matches[nmatch++] = i;
    }
}
static void set_summary(void) {
  char b[200]; if (selPlace >= 0) snprintf(b, sizeof b, "Selected: %s, %s", label_name(selPlace), WORLD_LABELS[selPlace].cc); else snprintf(b, sizeof b, "Pick a city from the list, or type coordinates below.");
  SetWindowTextA(ctl(ID_SUMMARY), b);
}
static void pick_place(int idx) {
  selPlace = idx; char b[40]; programmatic = 1;
  snprintf(b, sizeof b, "%.4f", WORLD_LABELS[idx].lat / 1e4); SetWindowTextA(ctl(ID_LAT), b); snprintf(b, sizeof b, "%.4f", WORLD_LABELS[idx].lon / 1e4); SetWindowTextA(ctl(ID_LON), b);
  programmatic = 0; set_summary();
}
static int read_where(void) {
  char a[40], b[40]; GetWindowTextA(ctl(ID_LAT), a, sizeof a); GetWindowTextA(ctl(ID_LON), b, sizeof b); char *e1, *e2; double la = strtod(a, &e1), lo = strtod(b, &e2);
  if (!a[0] || !b[0] || *e1 || *e2 || la < -85 || la > 85 || lo < -180 || lo > 180) { MessageBoxA(win, "Please pick a city from the list, or type a latitude (-85 to 85) and a longitude (-180 to 180).", APP_NAME, MB_OK | MB_ICONINFORMATION); return 0; }
  cfg.lat = la; cfg.lon = lo;
  if (selPlace >= 0) snprintf(cfg.place, sizeof cfg.place, "%s", label_name(selPlace)); else snprintf(cfg.place, sizeof cfg.place, "%.2f, %.2f", la, lo);
  int ri = (int)SendMessageA(ctl(ID_RADIUS), CB_GETCURSEL, 0, 0); cfg.radiusKm = radii[ri < 0 ? 3 : ri];
  if (nmon > 1) { int mi = (int)SendMessageA(ctl(ID_MONITOR), CB_GETCURSEL, 0, 0); cfg.monitor = mi < 0 ? 0 : mi; } return 1;
}
static void read_look(void) {
  int t = (int)SendMessageA(ctl(ID_THEME), CB_GETCURSEL, 0, 0); snprintf(cfg.theme, sizeof cfg.theme, "%s", render_theme_key(t < 0 ? 0 : t));
  int f = (int)SendMessageA(ctl(ID_FONT), CB_GETCURSEL, 0, 0); cfg.fontPx = fonts[f < 0 ? 0 : f];
  cfg.labCallsign = checked(ID_CALL); cfg.labType = checked(ID_TYPE); cfg.labAlt = checked(ID_ALT); cfg.labSpeed = checked(ID_SPEED); cfg.airports = checked(ID_AIRP); cfg.cities = checked(ID_CITY); cfg.trails = checked(ID_TRAIL);
  cfg.board = checked(ID_BOARD); cfg.routes = checked(ID_ROUTES); cfg.names = checked(ID_NAMES); cfg.batterySaver = checked(ID_BATT); cfg.updateCheck = checked(ID_UPD); cfg.emergency = checked(ID_EMERG); cfg.spotter = checked(ID_SPOT);
  { char wt[160]; GetWindowTextA(ctl(ID_WATCH), wt, sizeof wt); char *s = wt; while (*s == ' ') s++; snprintf(cfg.watch, sizeof cfg.watch, "%s", s); }
}
static int firstPage(void) { return wmode == 1 ? 1 : 0; }
static int lastPage(void) { return wmode == 1 ? 3 : 4; }
static void render_preview(void) {   // a small picture of the map with the chosen look, drawn by the same code as the wallpaper, with made-up planes
  RECT rc; GetWindowRect(ctl(ID_PREVIEW), &rc); int W = rc.right - rc.left, H = rc.bottom - rc.top; if (W < 50 || H < 50) return;
  FwConfig save = cfg; cfg.fontPx = 9 * dpi / 96; if (cfg.fontPx < 8) cfg.fontPx = 8;
  HDC sdc = GetDC(NULL), mdc = CreateCompatibleDC(sdc); BITMAPINFO bi = { 0 }; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
  void *bits = NULL; HBITMAP bmp = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0); ReleaseDC(NULL, sdc);
  if (bmp && bits) {
    HGDIOBJ old = SelectObject(mdc, bmp); render_setup(mdc, W, H);
    static const struct { double fx, fy, trk, alt, gs; const char *call, *type; int ground; } S[] = { { 0.50, -0.30, 70, 3500, 210, "IGO123", "A21N", 0 }, { -0.45, 0.25, 250, 24000, 440, "AIC456", "B788", 0 }, { 0.15, 0.45, 20, 9000, 320, "UAE789", "B77W", 0 }, { -0.20, -0.45, 160, 36000, 480, "SIA321", "A359", 0 } };
    Aircraft ac[4]; memset(ac, 0, sizeof ac); double kmv = cfg.radiusKm * 0.85, cl = cos(cfg.lat * 3.14159265358979 / 180); if (cl < 0.05) cl = 0.05; double t0 = fw_now();
    for (int i = 0; i < 4; i++) { snprintf(ac[i].hex, sizeof ac[i].hex, "pv%04d", i); snprintf(ac[i].flight, sizeof ac[i].flight, "%s", S[i].call); snprintf(ac[i].type, sizeof ac[i].type, "%s", S[i].type);
      ac[i].lat = cfg.lat + S[i].fy * kmv / 110.57; ac[i].lon = cfg.lon + S[i].fx * kmv * 1.6 / (111.32 * cl); ac[i].alt = S[i].alt; ac[i].gs = S[i].gs; ac[i].track = S[i].trk; ac[i].t0 = t0; ac[i].hasAlt = ac[i].hasGs = ac[i].hasTrack = 1; }
    AdsbStatus st; memset(&st, 0, sizeof st); st.ok = 1; st.count = 4; st.seq = 1; snprintf(st.source, sizeof st.source, "preview");
    render_frame(mdc, t0, ac, 4, &st); render_frame(mdc, t0 + 3, ac, 4, &st); GdiFlush();   // twice: the first sight of a plane shows its label decoding out of noise
    for (int y = 0; y < H; y++) { uint32_t *p = (uint32_t *)bits + (size_t)y * W; for (int x = 0; x < W; x++) p[x] |= 0xff000000u; }
    SelectObject(mdc, old); render_free();
    HBITMAP prev = (HBITMAP)SendMessageA(ctl(ID_PREVIEW), STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)bmp); if (prev) DeleteObject(prev); previewBmp = bmp;
  } else if (bmp) DeleteObject(bmp);
  DeleteDC(mdc); cfg = save;
}
static void show_page(int p) {
  page = p;
  for (int i = 0; i < NPAGES; i++) for (int k = 0; k < pageN[i]; k++) ShowWindow(pageCtl[i][k], i == p ? SW_SHOW : SW_HIDE);
  if (p == 1 && nmon < 2) { ShowWindow(ctl(ID_MONITOR), SW_HIDE); ShowWindow(ctl(ID_MONLBL), SW_HIDE); }   // nothing to choose with one screen
  if (p == 3 && wmode == 1) { int ids[] = { ID_STARTUP, ID_MENU, ID_INSTALLINFO }; for (int i = 0; i < 3; i++) ShowWindow(ctl(ids[i]), SW_HIDE); SetWindowTextA(ctl(0x4001), "How it will look"); }
  ShowWindow(hBack, p > firstPage() && p < 4 ? SW_SHOW : SW_HIDE); ShowWindow(hUninst, p == 0 && fw_is_installed() ? SW_SHOW : SW_HIDE);
  if (p == 3) { char b[300]; snprintf(b, sizeof b, "Place: %s. Looking about %d km around it, %s theme. The planes in this picture are made up; yours will be real.", cfg.place, cfg.radiusKm, cfg.theme); SetWindowTextA(ctl(0x4000), b); render_preview(); }
  const char *nt = p == 4 ? "Finish" : (wmode == 1 && p == 3) ? "Save" : p == 3 ? "Install" : "Next"; SetWindowTextA(hNext, nt);
  InvalidateRect(win, NULL, TRUE);
}
static void do_install(void) {
  if (fw_wizard_offscreen) { show_page(4); return; }
  read_look(); int ok = fw_install(srcExe, checked(ID_STARTUP), checked(ID_MENU));
  if (!ok) { MessageBoxA(win, "Could not copy the program into place. Is another copy open? Close it and try again.", APP_NAME, MB_OK | MB_ICONERROR); return; }
  char dir[MAX_PATH], exe[MAX_PATH]; fw_install_dir(dir, sizeof dir); snprintf(exe, sizeof exe, "%s\\FlightWall.exe", dir); 
  SetCursor(LoadCursor(NULL, IDC_WAIT)); HINSTANCE r = ShellExecuteA(NULL, "open", exe, "--run", dir, SW_SHOWNORMAL);
  int started = (INT_PTR)r > 32 && fw_wait_for_window("FlightWallTray", 12000);   // do not say "running" unless the icon near the clock really exists
  SetCursor(LoadCursor(NULL, IDC_ARROW));
  if (!started) { char msg[1000]; snprintf(msg, sizeof msg, "FlightWall is installed, but it did not start: there is no icon near the clock yet.\n\nThe usual reason is Windows Security (or another antivirus) blocking the new file. Please:\n  1. Open Windows Security > Virus & threat protection > Protection history and look for FlightWall. If it was blocked, choose Restore (or Allow).\n  2. Then start it again: press the Windows key, type flightwall and open FlightWall.\n\nIf nothing is listed there, send the file flightwall.log from this folder to whoever gave you the program:\n%s\n\nOpen that folder now?", dir);
    if (MessageBoxA(win, msg, APP_NAME, MB_YESNO | MB_ICONWARNING) == IDYES) ShellExecuteA(NULL, "open", dir, NULL, NULL, SW_SHOWNORMAL); }
  show_page(4); if (!started) SetWindowTextA(ctl(0x4002), "FlightWall is installed, but not running yet");
}
static void go_next(void) {
  if (page == 1 && !read_where()) return;
  if (page == 2) read_look();
  if (page == 3 && wmode == 1) { if (fw_wizard_offscreen) { DestroyWindow(win); return; } cfg_save(); MessageBoxA(win, "Saved. The wallpaper updates within a couple of seconds.", APP_NAME, MB_OK | MB_ICONINFORMATION); DestroyWindow(win); return; }
  if (page == 3) { do_install(); return; }
  if (page == 4) { DestroyWindow(win); return; }
  show_page(page + 1);
}
static LRESULT CALLBACK wproc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_COMMAND: { int id = LOWORD(w), code = HIWORD(w);
      if (id == ID_NEXT) { go_next(); return 0; }
      if (id == ID_BACK) { show_page(page - 1); return 0; }
      if (id == IDCANCEL) { DestroyWindow(h); return 0; }
      if (id == ID_UNINST) { if (!fw_wizard_offscreen && MessageBoxA(h, "Remove FlightWall, its settings and its shortcuts from this PC?", APP_NAME, MB_YESNO | MB_ICONQUESTION) == IDYES) { fw_uninstall(); MessageBoxA(h, "FlightWall has been removed.", APP_NAME, MB_OK | MB_ICONINFORMATION); DestroyWindow(h); } return 0; }
      if (id == ID_SEARCH && code == EN_CHANGE && !programmatic) { fill_list(); return 0; }
      if (id == ID_LIST && code == LBN_SELCHANGE) { int s = (int)SendMessageA(ctl(ID_LIST), LB_GETCURSEL, 0, 0); if (s >= 0) pick_place((int)SendMessageA(ctl(ID_LIST), LB_GETITEMDATA, s, 0)); return 0; }
      if ((id == ID_LAT || id == ID_LON) && code == EN_CHANGE && !programmatic) { selPlace = -1; set_summary(); return 0; }
      return 0; }
    case WM_CTLCOLORSTATIC: SetBkMode((HDC)w, TRANSPARENT); return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_TIMER: DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
  }
  return DefWindowProcA(h, m, w, l);
}
static void select_combo(int id, int idx) { SendMessageA(ctl(id), CB_SETCURSEL, idx, 0); }

int wizard_run(int mode, const char *exePath, int startPage, int autoCloseSec) {
  wmode = mode; strcpy(srcExe, exePath); typedef BOOL (WINAPI *SetCtx)(HANDLE); SetCtx setctx = (SetCtx)GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDpiAwarenessContext"); if (setctx) setctx((HANDLE)-4); else SetProcessDPIAware();
  typedef UINT (WINAPI *GDFS)(void); GDFS g = (GDFS)GetProcAddress(GetModuleHandleA("user32.dll"), "GetDpiForSystem"); if (g) dpi = (int)g();
  fNormal = CreateFontA(-SS(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
  fTitle = CreateFontA(-SS(15), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
  fBig = CreateFontA(-SS(30), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
  WNDCLASSA wc = { 0 }; wc.lpfnWndProc = wproc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "FlightWallWizard"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hIcon = LoadIconA(wc.hInstance, MAKEINTRESOURCEA(1)); RegisterClassA(&wc);
  int CW = 580, CH = 500; RECT r = { 0, 0, SS(CW), SS(CH) }; AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE);
  win = CreateWindowExA(0, wc.lpszClassName, mode == 1 ? "FlightWall settings" : "FlightWall setup", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                        fw_wizard_offscreen ? -32000 : CW_USEDEFAULT, fw_wizard_offscreen ? -32000 : CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, wc.hInstance, NULL);
  const int X = 28, Wd = CW - 2 * X;
  // page 0: welcome
  mk(0, "STATIC", "FlightWall", SS_LEFT, X, 26, Wd, 44, 0, fBig);
  mk(0, "STATIC", "See the planes flying over your city, drawn in text, as your desktop wallpaper.", SS_LEFT, X, 78, Wd, 40, 0, fTitle);
  mk(0, "STATIC", "-  The planes come live from free community receivers (adsb.fi, with adsb.lol as backup).", SS_LEFT, X, 136, Wd, 22, 0, 0);
  mk(0, "STATIC", "-  Only the map area you pick is sent: a point and a distance. Nothing about you or this PC. (If you turn on route lookups, the callsigns of planes on screen also go to adsbdb.com.)", SS_LEFT, X, 164, Wd, 40, 0, 0);
  mk(0, "STATIC", "-  Sits behind your icons (hide them on recent Windows 11); pauses when a window covers it.", SS_LEFT, X, 208, Wd, 22, 0, 0);
  mk(0, "STATIC", "-  Installs for your account only. No administrator needed, nothing system-wide.", SS_LEFT, X, 236, Wd, 22, 0, 0);
  mk(0, "STATIC", "-  Only one animated wallpaper can be on screen. If you use Lively, Wallpaper Engine or similar, switch it off first.", SS_LEFT, X, 264, Wd, 40, 0, 0);
  mk(0, "STATIC", fw_is_installed() ? "FlightWall is already installed on this PC. Press Next to change it, or Uninstall to remove it." : "It takes about a minute: pick your city, pick a look, install.", SS_LEFT, X, 312, Wd, 40, 0, fTitle);
  mk(0, "STATIC", "For decoration only, not for navigation: positions can be late or missing.\nPlanes: adsb.fi (https://adsb.fi, personal non-commercial use), adsb.lol (ODbL). Routes (optional): adsbdb.com. Maps: Natural Earth, OurAirports, GeoNames (CC BY 4.0).", SS_LEFT, X, 364, Wd, 62, 0, 0);
  // page 1: where
  mk(1, "STATIC", "Where are you?", SS_LEFT, X, 20, Wd, 24, 0, fTitle);
  mk(1, "STATIC", "Type the name of your city:", SS_LEFT, X, 52, Wd, 20, 0, 0);
  mk(1, "EDIT", "", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, X, 76, Wd, 26, ID_SEARCH, 0);
  mk(1, "LISTBOX", "", WS_BORDER | WS_VSCROLL | LBS_NOTIFY | WS_TABSTOP, X, 110, Wd, 132, ID_LIST, 0);
  mk(1, "STATIC", "", SS_LEFT, X, 248, Wd, 20, ID_SUMMARY, fTitle);
  mk(1, "STATIC", "Or type coordinates (latitude, longitude):", SS_LEFT, X, 278, Wd, 20, 0, 0);
  mk(1, "EDIT", "", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, X, 302, 120, 26, ID_LAT, 0);
  mk(1, "EDIT", "", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, X + 132, 302, 120, 26, ID_LON, 0);
  mk(1, "STATIC", "How far should it look?", SS_LEFT, X, 344, 200, 20, 0, 0);
  mk(1, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, X, 368, 300, 200, ID_RADIUS, 0);
  mk(1, "STATIC", "Which screen?", SS_LEFT, X + 320, 344, 200, 20, ID_MONLBL, 0);
  mk(1, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, X + 320, 368, 204, 200, ID_MONITOR, 0);
  // page 2: look
  mk(2, "STATIC", "How should it look?", SS_LEFT, X, 16, Wd, 24, 0, fTitle);
  mk(2, "STATIC", "Colour theme", SS_LEFT, X, 48, 160, 20, 0, 0);
  mk(2, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, X, 70, 240, 200, ID_THEME, 0);
  mk(2, "STATIC", "Text size", SS_LEFT, X + 270, 48, 160, 20, 0, 0);
  mk(2, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, X + 270, 70, 240, 200, ID_FONT, 0);
  mk(2, "STATIC", "Write beside each plane:", SS_LEFT, X, 112, Wd, 20, 0, 0);
  mk(2, "BUTTON", "Callsign (for example IGO343L)", BS_AUTOCHECKBOX | WS_TABSTOP, X, 134, 250, 22, ID_CALL, 0);
  mk(2, "BUTTON", "Aircraft type (A320, B738)", BS_AUTOCHECKBOX | WS_TABSTOP, X + 270, 134, 250, 22, ID_TYPE, 0);
  mk(2, "BUTTON", "Altitude (flight level)", BS_AUTOCHECKBOX | WS_TABSTOP, X, 158, 250, 22, ID_ALT, 0);
  mk(2, "BUTTON", "Speed (knots)", BS_AUTOCHECKBOX | WS_TABSTOP, X + 270, 158, 250, 22, ID_SPEED, 0);
  mk(2, "STATIC", "Also show on the map:", SS_LEFT, X, 198, Wd, 20, 0, 0);
  mk(2, "BUTTON", "Airport codes and runways", BS_AUTOCHECKBOX | WS_TABSTOP, X, 220, 250, 22, ID_AIRP, 0);
  mk(2, "BUTTON", "Names of nearby cities", BS_AUTOCHECKBOX | WS_TABSTOP, X + 270, 220, 250, 22, ID_CITY, 0);
  mk(2, "BUTTON", "Short trails behind each plane", BS_AUTOCHECKBOX | WS_TABSTOP, X, 244, 250, 22, ID_TRAIL, 0);
  mk(2, "BUTTON", "Airline and aircraft name (nearest plane)", BS_AUTOCHECKBOX | WS_TABSTOP, X + 270, 244, 254, 22, ID_NAMES, 0);
  mk(2, "BUTTON", "From and to routes (asks adsbdb.com)", BS_AUTOCHECKBOX | WS_TABSTOP, X, 270, 258, 22, ID_ROUTES, 0);
  mk(2, "BUTTON", "Flight list on the right side", BS_AUTOCHECKBOX | WS_TABSTOP, X + 270, 270, 254, 22, ID_BOARD, 0);
  mk(2, "STATIC", "Other:", SS_LEFT, X, 298, Wd, 20, 0, 0);
  mk(2, "BUTTON", "Use less power on battery (fewer frames)", BS_AUTOCHECKBOX | WS_TABSTOP, X, 320, 250, 22, ID_BATT, 0);
  mk(2, "BUTTON", "Tell me about new versions (asks GitHub)", BS_AUTOCHECKBOX | WS_TABSTOP, X + 270, 320, 254, 22, ID_UPD, 0);
  mk(2, "BUTTON", "Alert me about emergency squawks", BS_AUTOCHECKBOX | WS_TABSTOP, X, 344, 250, 22, ID_EMERG, 0);
  mk(2, "BUTTON", "Keep a daily list of what I see", BS_AUTOCHECKBOX | WS_TABSTOP, X + 270, 344, 254, 22, ID_SPOT, 0);
  mk(2, "STATIC", "Notify me when these appear: callsign starts or aircraft types, separated by commas (for example IGO, B744)", SS_LEFT, X, 372, Wd, 32, 0, 0);
  mk(2, "EDIT", "", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, X, 408, Wd, 26, ID_WATCH, 0);
  // page 3: install (or, when only changing settings, just the preview)
  mk(3, "STATIC", "Ready to install", SS_LEFT, X, 14, Wd, 24, 0x4001, fTitle);
  mk(3, "STATIC", "", SS_BITMAP, X, 44, Wd, 190, ID_PREVIEW, 0);
  mk(3, "STATIC", "", SS_LEFT, X, 242, Wd, 36, 0x4000, 0);
  mk(3, "BUTTON", "Start FlightWall when I sign in to Windows", BS_AUTOCHECKBOX | WS_TABSTOP, X, 288, Wd, 24, ID_STARTUP, 0);
  mk(3, "BUTTON", "Add FlightWall to the Start menu", BS_AUTOCHECKBOX | WS_TABSTOP, X, 316, Wd, 24, ID_MENU, 0);
  mk(3, "STATIC", "To change the city later, right-click the FlightWall icon near the clock. To remove it, use that menu or Settings > Apps. You can also just delete the file you downloaded once it is installed.", SS_LEFT, X, 354, Wd, 52, ID_INSTALLINFO, 0);
  // page 4: done
  mk(4, "STATIC", "FlightWall is running", SS_LEFT, X, 26, Wd, 40, 0x4002, fBig);
  mk(4, "STATIC", "Look at your desktop: the planes appear in a few seconds.", SS_LEFT, X, 96, Wd, 50, 0, fTitle);
  mk(4, "STATIC", "On recent Windows 11 the planes only show while your desktop icons are hidden. If they are showing, FlightWall tells you, and a click on its message hides them. Right-click the small FlightWall icon near the clock to hide or show the icons, pause, change the city or look, or quit.", SS_LEFT, X, 160, Wd, 50, 0, 0);
  hBack = CreateWindowExA(0, "BUTTON", "Back", WS_CHILD | BS_PUSHBUTTON | WS_TABSTOP, SS(CW - 3 * 100 - 2 * 12 - X), SS(CH - 56), SS(100), SS(30), win, (HMENU)ID_BACK, wc.hInstance, NULL);
  hNext = CreateWindowExA(0, "BUTTON", "Next", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP, SS(CW - 2 * 100 - 12 - X), SS(CH - 56), SS(100), SS(30), win, (HMENU)ID_NEXT, wc.hInstance, NULL);
  HWND hCancel = CreateWindowExA(0, "BUTTON", "Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP, SS(CW - 100 - X), SS(CH - 56), SS(100), SS(30), win, (HMENU)IDCANCEL, wc.hInstance, NULL);
  hUninst = CreateWindowExA(0, "BUTTON", "Uninstall", WS_CHILD | BS_PUSHBUTTON | WS_TABSTOP, SS(X), SS(CH - 56), SS(100), SS(30), win, (HMENU)ID_UNINST, wc.hInstance, NULL);
  HWND all[] = { hBack, hNext, hCancel, hUninst }; for (int i = 0; i < 4; i++) SendMessageA(all[i], WM_SETFONT, (WPARAM)fNormal, TRUE);

  const char *rl[] = { "One city, close: about 25 km (airport runways readable)", "One city: about 40 km (planes visibly move)", "Close: about 100 km (watch planes line up and land)", "Medium: about 250 km (a good mix)", "Wide: about 500 km (the whole region)", "Very wide: about 1000 km" };
  for (int i = 0; i < 6; i++) SendMessageA(ctl(ID_RADIUS), CB_ADDSTRING, 0, (LPARAM)rl[i]);
  for (int i = 0; i < render_theme_count(); i++) SendMessageA(ctl(ID_THEME), CB_ADDSTRING, 0, (LPARAM)render_theme_label(i));
  const char *fl[] = { "Automatic (fits your screen)", "Small", "Medium", "Large" }; for (int i = 0; i < 4; i++) SendMessageA(ctl(ID_FONT), CB_ADDSTRING, 0, (LPARAM)fl[i]);
  { int ri = 3; for (int i = 0; i < 6; i++) if (radii[i] == cfg.radiusKm) ri = i; select_combo(ID_RADIUS, ri);
    select_combo(ID_THEME, render_theme_index(cfg.theme));
    int fi = 0; for (int i = 0; i < 4; i++) if (fonts[i] == cfg.fontPx) fi = i; select_combo(ID_FONT, fi); }
  setcheck(ID_CALL, cfg.labCallsign); setcheck(ID_TYPE, cfg.labType); setcheck(ID_ALT, cfg.labAlt); setcheck(ID_SPEED, cfg.labSpeed); setcheck(ID_AIRP, cfg.airports); setcheck(ID_CITY, cfg.cities); setcheck(ID_TRAIL, cfg.trails);
  setcheck(ID_BOARD, cfg.board); setcheck(ID_ROUTES, cfg.routes); setcheck(ID_NAMES, cfg.names); setcheck(ID_BATT, cfg.batterySaver); setcheck(ID_UPD, cfg.updateCheck); setcheck(ID_EMERG, cfg.emergency); setcheck(ID_SPOT, cfg.spotter); SetWindowTextA(ctl(ID_WATCH), cfg.watch);
  { RECT mons[8]; nmon = fw_list_monitors(mons, 8); for (int i = 0; i < nmon; i++) { char b[80]; snprintf(b, sizeof b, "Screen %d%s (%dx%d)", i + 1, i == 0 ? ", main" : "", (int)(mons[i].right - mons[i].left), (int)(mons[i].bottom - mons[i].top)); SendMessageA(ctl(ID_MONITOR), CB_ADDSTRING, 0, (LPARAM)b); } select_combo(ID_MONITOR, cfg.monitor < nmon ? cfg.monitor : 0); }
  setcheck(ID_STARTUP, 0); setcheck(ID_MENU, 1);   // starting with Windows is opt-in: it is the thing security software likes least
  if (cfg.configured) { char b[40]; programmatic = 1; snprintf(b, sizeof b, "%.4f", cfg.lat); SetWindowTextA(ctl(ID_LAT), b); snprintf(b, sizeof b, "%.4f", cfg.lon); SetWindowTextA(ctl(ID_LON), b); programmatic = 0; }
  fill_list(); set_summary();
  show_page(startPage > 0 && startPage <= lastPage() ? startPage : firstPage());
  ShowWindow(win, fw_wizard_offscreen ? SW_SHOWNOACTIVATE : SW_SHOW); UpdateWindow(win);
  if (autoCloseSec > 0) SetTimer(win, 1, autoCloseSec * 1000, NULL);
  MSG msg; while (GetMessageA(&msg, NULL, 0, 0)) { if (!IsDialogMessageA(win, &msg)) { TranslateMessage(&msg); DispatchMessageA(&msg); } }
  return 0;
}
