#pragma once
#include <stddef.h>
#include <windows.h>
// Install, uninstall and the setup wizard (wizard.c).
int fw_make_shortcut(const char *target, const char *args, const char *workdir, const char *desc, const char *linkPath);
void fw_install_dir(char *out, size_t n);
int fw_is_installed(void);
int fw_install(const char *srcExe, int startup, int startmenu);   // copies the program and the settings into place and writes the Installed apps entry
int fw_uninstall(void);
int wizard_run(int mode, const char *exePath, int startPage, int autoCloseSec);   // mode 0: first-time setup / reinstall, 1: change location and look only
int fw_startup_installed(void);
int fw_startup_set(const char *exe, const char *dir, int on);
int fw_list_monitors(RECT *out, int max);   // the screens, primary first: the order the settings file's monitor number counts in
int fw_selftest(const char *outPath);       // run the built-in checks, write the report to outPath, return 0 if all passed
void fw_unblock_file(const char *path);                  // remove the "downloaded from the internet" mark Windows keeps on a copied file (the installed copy would otherwise be treated as a new download)
int fw_wait_for_window(const char *cls, int ms);         // wait up to ms for a message-only window of that class (the running wallpaper's tray window); 1 if it appeared
extern int fw_wizard_offscreen;
