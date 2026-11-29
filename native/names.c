#include "names.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>
/* Written by hand from the public ICAO designators (these are facts, not anyone's database), so there is no data licence to carry.
 * Only common ones are here; anything else falls back to the code itself. Kept sorted by nothing in particular, searched linearly:
 * it is looked at for one aircraft per frame at most. */
static const struct { const char *code, *name; } AIRLINES[] = {
  // India and its neighbours
  { "IGO", "IndiGo" }, { "AIC", "Air India" }, { "AXB", "Air India Express" }, { "VTI", "Vistara" }, { "SEJ", "SpiceJet" }, { "AKJ", "Akasa Air" },
  { "BDA", "Blue Dart" }, { "ALK", "SriLankan" }, { "PIA", "Pakistan Intl" }, { "BBC", "Biman Bangladesh" }, { "UBG", "US-Bangla" }, { "RNA", "Nepal Airlines" },
  // South-east and east Asia
  { "SIA", "Singapore Airlines" }, { "SQC", "Singapore Cargo" }, { "TGW", "Scoot" }, { "MAS", "Malaysia Airlines" }, { "AXM", "AirAsia" }, { "XAX", "AirAsia X" },
  { "AIQ", "Thai AirAsia" }, { "THA", "Thai Airways" }, { "HVN", "Vietnam Airlines" }, { "VJC", "VietJet" }, { "GIA", "Garuda Indonesia" }, { "LNI", "Lion Air" },
  { "PAL", "Philippine Airlines" }, { "CEB", "Cebu Pacific" }, { "CPA", "Cathay Pacific" }, { "HKE", "HK Express" }, { "CCA", "Air China" }, { "CES", "China Eastern" },
  { "CSN", "China Southern" }, { "CHH", "Hainan Airlines" }, { "CSZ", "Shenzhen Airlines" }, { "JAL", "Japan Airlines" }, { "ANA", "All Nippon" }, { "APJ", "Peach" },
  { "KAL", "Korean Air" }, { "AAR", "Asiana" }, { "JNA", "Jin Air" }, { "EVA", "EVA Air" }, { "CAL", "China Airlines" },
  // Middle East and Africa
  { "UAE", "Emirates" }, { "ETD", "Etihad" }, { "QTR", "Qatar Airways" }, { "FDB", "flydubai" }, { "ABY", "Air Arabia" }, { "GFA", "Gulf Air" }, { "OMA", "Oman Air" },
  { "SVA", "Saudia" }, { "KNE", "flynas" }, { "KAC", "Kuwait Airways" }, { "JZR", "Jazeera" }, { "RJA", "Royal Jordanian" }, { "MEA", "Middle East Airlines" },
  { "ELY", "El Al" }, { "THY", "Turkish Airlines" }, { "PGT", "Pegasus" }, { "ETH", "Ethiopian" }, { "SAA", "South African" }, { "MSR", "EgyptAir" },
  { "RAM", "Royal Air Maroc" }, { "KQA", "Kenya Airways" },
  // Europe
  { "BAW", "British Airways" }, { "VIR", "Virgin Atlantic" }, { "EZY", "easyJet" }, { "RYR", "Ryanair" }, { "DLH", "Lufthansa" }, { "AFR", "Air France" },
  { "KLM", "KLM" }, { "IBE", "Iberia" }, { "VLG", "Vueling" }, { "TAP", "TAP Air Portugal" }, { "SWR", "Swiss" }, { "AUA", "Austrian" }, { "BEL", "Brussels Airlines" },
  { "EIN", "Aer Lingus" }, { "FIN", "Finnair" }, { "SAS", "SAS" }, { "NAX", "Norwegian" }, { "ITY", "ITA Airways" }, { "LOT", "LOT Polish" }, { "AEE", "Aegean" },
  { "TRA", "Transavia" }, { "WZZ", "Wizz Air" }, { "EWG", "Eurowings" }, { "ICE", "Icelandair" }, { "AFL", "Aeroflot" },
  // Americas
  { "AAL", "American" }, { "DAL", "Delta" }, { "UAL", "United" }, { "SWA", "Southwest" }, { "JBU", "JetBlue" }, { "ASA", "Alaska" }, { "NKS", "Spirit" }, { "FFT", "Frontier" },
  { "ACA", "Air Canada" }, { "WJA", "WestJet" }, { "AMX", "Aeromexico" }, { "AVA", "Avianca" }, { "LAN", "LATAM" }, { "TAM", "LATAM Brasil" }, { "GLO", "Gol" },
  { "AZU", "Azul" }, { "CMP", "Copa" }, { "ARG", "Aerolineas Argentinas" },
  // Oceania
  { "QFA", "Qantas" }, { "VOZ", "Virgin Australia" }, { "JST", "Jetstar" }, { "ANZ", "Air New Zealand" }, { "FJI", "Fiji Airways" },
  // Cargo
  { "FDX", "FedEx" }, { "UPS", "UPS" }, { "CLX", "Cargolux" }, { "GTI", "Atlas Air" }, { "CKS", "Kalitta Air" }, { "NCA", "Nippon Cargo" }, { "CAO", "Air China Cargo" },
};
static const struct { const char *code, *name; } TYPES[] = {
  { "A318", "Airbus A318" }, { "A319", "Airbus A319" }, { "A320", "Airbus A320" }, { "A321", "Airbus A321" }, { "A19N", "A319neo" }, { "A20N", "A320neo" }, { "A21N", "A321neo" },
  { "A306", "A300-600" }, { "A310", "A310" }, { "A332", "A330-200" }, { "A333", "A330-300" }, { "A338", "A330-800" }, { "A339", "A330-900" }, { "A343", "A340-300" },
  { "A345", "A340-500" }, { "A346", "A340-600" }, { "A359", "A350-900" }, { "A35K", "A350-1000" }, { "A388", "A380-800" }, { "BCS1", "A220-100" }, { "BCS3", "A220-300" },
  { "B712", "Boeing 717" }, { "B732", "737-200" }, { "B733", "737-300" }, { "B734", "737-400" }, { "B735", "737-500" }, { "B736", "737-600" }, { "B737", "737-700" },
  { "B738", "737-800" }, { "B739", "737-900" }, { "B37M", "737 MAX 7" }, { "B38M", "737 MAX 8" }, { "B39M", "737 MAX 9" }, { "B3XM", "737 MAX 10" }, { "B744", "747-400" },
  { "B748", "747-8" }, { "B752", "757-200" }, { "B753", "757-300" }, { "B762", "767-200" }, { "B763", "767-300" }, { "B764", "767-400" }, { "B772", "777-200" },
  { "B77L", "777-200LR" }, { "B773", "777-300" }, { "B77W", "777-300ER" }, { "B778", "777-8" }, { "B779", "777-9" }, { "B788", "787-8" }, { "B789", "787-9" }, { "B78X", "787-10" },
  { "MD11", "MD-11" }, { "MD82", "MD-82" }, { "MD83", "MD-83" }, { "MD88", "MD-88" }, { "DC10", "DC-10" },
  { "E170", "Embraer 170" }, { "E75L", "Embraer 175" }, { "E75S", "Embraer 175" }, { "E190", "Embraer 190" }, { "E195", "Embraer 195" }, { "E290", "Embraer E190-E2" }, { "E295", "Embraer E195-E2" },
  { "AT43", "ATR 42" }, { "AT45", "ATR 42-500" }, { "AT72", "ATR 72" }, { "AT75", "ATR 72-500" }, { "AT76", "ATR 72-600" }, { "DH8A", "Dash 8-100" }, { "DH8B", "Dash 8-200" },
  { "DH8C", "Dash 8-300" }, { "DH8D", "Dash 8 Q400" }, { "SF34", "Saab 340" }, { "SB20", "Saab 2000" }, { "CRJ1", "CRJ-100" }, { "CRJ2", "CRJ-200" }, { "CRJ7", "CRJ-700" },
  { "CRJ9", "CRJ-900" }, { "CRJX", "CRJ-1000" },
  { "C172", "Cessna 172" }, { "C182", "Cessna 182" }, { "C208", "Cessna Caravan" }, { "C25A", "Citation CJ2" }, { "C25B", "Citation CJ3" }, { "C510", "Citation Mustang" },
  { "C525", "Citation CJ" }, { "C550", "Citation II" }, { "C560", "Citation V" }, { "C56X", "Citation Excel" }, { "C680", "Citation Sovereign" }, { "C750", "Citation X" },
  { "GLF4", "Gulfstream IV" }, { "GLF5", "Gulfstream V" }, { "GLF6", "Gulfstream G650" }, { "GL5T", "Bombardier Global 5000" }, { "GL6T", "Bombardier Global 6000" },
  { "GLEX", "Bombardier Global Express" }, { "CL60", "Challenger 600" }, { "FA7X", "Falcon 7X" }, { "FA8X", "Falcon 8X" }, { "F900", "Falcon 900" }, { "F2TH", "Falcon 2000" },
  { "LJ35", "Learjet 35" }, { "LJ45", "Learjet 45" }, { "LJ60", "Learjet 60" }, { "LJ75", "Learjet 75" }, { "E55P", "Phenom 300" }, { "E50P", "Phenom 100" }, { "H25B", "Hawker 800" },
  { "PC12", "Pilatus PC-12" }, { "PC24", "Pilatus PC-24" }, { "BE20", "King Air 200" }, { "B350", "King Air 350" }, { "BE9L", "King Air 90" }, { "TBM9", "TBM 900" },
  { "SR22", "Cirrus SR22" }, { "PA28", "Piper Cherokee" }, { "C130", "C-130 Hercules" }, { "C17", "C-17 Globemaster" }, { "A400", "A400M Atlas" }, { "IL76", "Ilyushin Il-76" },
};
const char *airline_name(const char *callsign) {
  if (!callsign || strlen(callsign) < 4 || !isdigit((unsigned char)callsign[3])) return NULL;   // airline callsigns are three letters then a flight number
  for (size_t i = 0; i < sizeof AIRLINES / sizeof AIRLINES[0]; i++) if (!strncmp(callsign, AIRLINES[i].code, 3)) return AIRLINES[i].name;
  return NULL;
}
const char *type_name(const char *t) {
  if (!t || !*t) return NULL;
  for (size_t i = 0; i < sizeof TYPES / sizeof TYPES[0]; i++) if (!strcmp(t, TYPES[i].code)) return TYPES[i].name;
  return NULL;
}
int watch_matches(const char *list, const char *flight, const char *type, const char *hex) {
  if (!list || !*list) return 0; char tok[24]; const char *p = list;
  while (*p) {
    while (*p == ',' || *p == ' ') p++; size_t n = 0; while (*p && *p != ',' && n + 1 < sizeof tok) tok[n++] = *p++; while (*p && *p != ',') p++; while (n && tok[n - 1] == ' ') n--; tok[n] = 0;
    if (!n) continue;
    if (flight && !_strnicmp(flight, tok, n)) return 1;            // a callsign start: "IGO" means every IndiGo flight, "IGO589" one flight
    if (type && !_stricmp(type, tok)) return 1;                    // an exact aircraft type: "B744"
    if (hex && !_stricmp(hex, tok)) return 1;                      // one particular airframe
  }
  return 0;
}
const char *squawk_meaning(const char *sq) {   // the three codes a pilot sets to tell air traffic control something is wrong
  if (!sq) return NULL;
  if (!strcmp(sq, "7700")) return "emergency"; if (!strcmp(sq, "7600")) return "radio failure"; if (!strcmp(sq, "7500")) return "hijack code";
  return NULL;
}
int emergency_text(const char *flight, const char *hex, const char *type, const char *squawk, double km, int hasAlt, double altFt, char *out, size_t n) {
  out[0] = 0; const char *what = squawk_meaning(squawk); if (!what) return 0;
  const char *al = airline_name(flight), *tn = type_name(type); char who[100], alt[24] = "";
  snprintf(who, sizeof who, "%s", flight && flight[0] ? flight : hex);
  if (al || tn) { size_t L = strlen(who); snprintf(who + L, sizeof who - L, " (%s%s%s)", al ? al : "", al && tn ? " " : "", tn ? tn : ""); }
  if (hasAlt) snprintf(alt, sizeof alt, ", %d ft", (int)(altFt + 0.5));
  snprintf(out, n, "%s is squawking %s (%s), %.0f km away%s. The code is sometimes set by mistake.", who, squawk, what, km, alt); return 1;
}
