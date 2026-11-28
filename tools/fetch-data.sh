#!/bin/bash
# Downloads the public datasets that tools/gen-data.js turns into native/worlddata.c.
# You only need this to refresh the map data; a normal build uses the worlddata.c that is already in the repo.
set -e
cd "$(dirname "$0")"; mkdir -p cache; cd cache
NE=https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson
curl -fLO "$NE/ne_50m_land.geojson"
curl -fLO "$NE/ne_10m_airports.geojson"
curl -fLO "$NE/ne_10m_populated_places_simple.geojson"
curl -fLO https://download.geonames.org/export/dump/cities15000.zip && unzip -o cities15000.zip cities15000.txt
curl -fL -o oa_airports.csv https://davidmegginson.github.io/ourairports-data/airports.csv
curl -fL -o oa_runways.csv https://davidmegginson.github.io/ourairports-data/runways.csv
echo "done. now: node tools/gen-data.js"
