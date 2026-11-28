#pragma once
#include <stdint.h>
// World data carried inside the program (see tools/gen-data.js). Positions in WORLD_LAND_PTS are
// 16-bit: x = (lon + 180) / 360 * 65535, y = (lat + 90) / 180 * 65535.
typedef struct { int start, count; uint16_t x0, y0, x1, y1; } WorldRing;
typedef struct { const char *name, *country; float lat, lon; int pop; } WorldPlace;
typedef struct { const char *iata, *name; float lat, lon; int major; } WorldAirport;
extern const uint16_t WORLD_LAND_PTS[]; extern const int WORLD_LAND_NPTS;
extern const WorldRing WORLD_LAND_RINGS[]; extern const int WORLD_LAND_NRINGS;
extern const WorldPlace WORLD_PLACES[]; extern const int WORLD_NPLACES;
extern const WorldAirport WORLD_AIRPORTS[]; extern const int WORLD_NAIRPORTS;
// Fine place names for the map labels (GeoNames, every place over 15,000 people). lat and lon are degrees times 10000; off is an offset into WORLD_LABEL_NAMES.
typedef struct { uint32_t off; int32_t lat, lon, pop; char cc[3]; } WorldLabel;   // cc: two-letter country code
extern const WorldLabel WORLD_LABELS[]; extern const int WORLD_NLABELS; extern const char WORLD_LABEL_NAMES[];
// Runways (lat and lon are degrees times 100000), grouped under the airport's IATA code.
typedef struct { char iata[4]; int32_t lat1, lon1, lat2, lon2; char le[4], he[4]; } WorldRunway;
extern const WorldRunway WORLD_RUNWAYS[]; extern const int WORLD_NRUNWAYS;
