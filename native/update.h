#pragma once
#include <stddef.h>
#define FW_VERSION "1.3.0"
#define FW_RELEASES_URL "https://github.com/Dheirav/flightwall/releases"
// Asks GitHub which release is newest. Returns 1 and fills tag and url on success; 0 if GitHub could not be reached or has no release
// to show (a private repository answers 404). Only the program's own repository is contacted, nothing about the PC is sent.
int update_latest(char *tag, size_t tn, char *url, size_t un);
int version_newer(const char *a, const char *b);   // is version a (like "v1.4.0") newer than b ("1.3.0")?
