#pragma once
#include <stddef.h>
// Plain-English names for the codes on the screen. Both return NULL when the code is not in the table, and the caller shows the raw code.
const char *airline_name(const char *callsign);   // "IGO589" -> "IndiGo": the first three letters of an airline callsign are its ICAO code
const char *type_name(const char *icao_type);     // "A21N" -> "A321neo"
int watch_matches(const char *list, const char *flight, const char *type, const char *hex);   // does an aircraft match a comma-separated list of callsign starts, types or hex codes?
int emergency_text(const char *flight, const char *hex, const char *type, const char *squawk, double km, int hasAlt, double altFt, char *out, size_t n);   // the notification wording; 0 (and out empty) when the code is not an emergency one
const char *squawk_meaning(const char *squawk);   // "7700" -> "emergency", "7600" -> "radio failure", "7500" -> "hijack code"; NULL for every other code
