# Offline HUD maps

The Windows resource compiler embeds `world.bin`, `context.bin` and `borders.bin` in the portable EXE. No map service, external runtime files or Python install are needed to run the widget or build it from this checkout.

## Data and credits

- [GeoNames](https://www.geonames.org/) provides the [cities15000 data](https://download.geonames.org/export/dump/cities15000.zip) under [Creative Commons Attribution 4.0](https://creativecommons.org/licenses/by/4.0/). The HUD uses 34,294 place names from this snapshot. We uppercased the primary names, ranked places by population and administrative role, rounded coordinates and grouped the results into tiles. The adapted place data retains this attribution and license. GeoNames provides the data as is, without guarantees of accuracy or completeness.
- [Natural Earth 1:10m land](https://www.naturalearthdata.com/downloads/10m-physical-vectors/10m-land/) supplies [public domain](https://www.naturalearthdata.com/about/terms-of-use/) coastline geometry. The generator dissolves internal polygon seams, simplifies shorelines at two resolutions and clips land to each tile.
- The [Natural Earth roads](https://www.naturalearthdata.com/downloads/10m-cultural-vectors/roads/), [shaded relief](https://www.naturalearthdata.com/downloads/10m-raster-data/10m-shaded-relief/) and [elevation points](https://www.naturalearthdata.com/downloads/10m-physical-vectors/10m-physical-labels/) are public domain. The context layer keeps a selection of main roads, four levels of hillshade and named mountains. Roads are generalized and coverage varies by region.
- [Natural Earth 1:10m cultural vectors](https://www.naturalearthdata.com/downloads/10m-cultural-vectors/) supply generalized country and first-level administrative boundaries, names and label positions. We simplify and tile these public domain layers for display. The boundaries reflect the source snapshot and are approximate.
- The [station catalog](../stations/README.md) supplies [OurAirports](https://ourairports.com/data/) airport codes, plus US peaks and fire lookouts from GeoNames under CC BY 4.0. Airport labels favor longer runways and summit labels favor higher elevations. Some lookout sites are historical.

## Optional data refresh

Download [ne_10m_land.zip](https://naturalearth.s3.amazonaws.com/10m_physical/ne_10m_land.zip) and [cities15000.zip](https://download.geonames.org/export/dump/cities15000.zip) into `build/map-inputs`. Leave the archives intact. The bundled snapshot was built with Python 3.12 and Shapely 2.1.2. From the repository root, run the following in PowerShell.

```powershell
python -m venv build/map-tools
.\build\map-tools\Scripts\python.exe -m pip install shapely==2.1.2
.\build\map-tools\Scripts\python.exe tools/build_atlas.py build/map-inputs
.\build.ps1 -Test
```

To regenerate the optional background detail, extract [SR_HR.zip](https://naturalearth.s3.amazonaws.com/10m_raster/SR_HR.zip), [ne_10m_roads.zip](https://naturalearth.s3.amazonaws.com/10m_cultural/ne_10m_roads.zip) and [ne_10m_geography_regions_elevation_points.zip](https://naturalearth.s3.amazonaws.com/10m_physical/ne_10m_geography_regions_elevation_points.zip) into the same input folder. Place `SR_HR.tif` and the two pairs of `.dbf` and `.shp` files directly in that folder. With Node.js 22, run `node tools/pack-map-context.mjs build/map-inputs` from the repository root before building. No npm packages are needed.

To rebuild the borders, save these four ZIPs in `build/map-inputs` without extracting them. The [generator](../../tools/build_borders.py) uses the same coordinate grid as the coastlines.

- [Country boundaries](https://naturalearth.s3.amazonaws.com/10m_cultural/ne_10m_admin_0_boundary_lines_land.zip)
- [Country labels](https://naturalearth.s3.amazonaws.com/10m_cultural/ne_10m_admin_0_countries.zip)
- [State and province boundaries](https://naturalearth.s3.amazonaws.com/10m_cultural/ne_10m_admin_1_states_provinces_lines.zip)
- [State and province labels](https://naturalearth.s3.amazonaws.com/10m_cultural/ne_10m_admin_1_states_provinces.zip)

```powershell
.\build\map-tools\Scripts\python.exe -m pip install pyshp==2.3.1
.\build\map-tools\Scripts\python.exe tools/build_borders.py build/map-inputs
```

GeoNames updates its archive periodically. The SHA-256 values of the input archives for this snapshot are listed below.

| File | SHA-256 |
| --- | --- |
| ne_10m_land.zip | `E547D749445EAA0964ABA76738090EC88F5E63C4585122170F98C67A7EA922DC` |
| cities15000.zip | `4EFE97FB61CBDD968EBCDA787FC310D3EEB799C4F0EDF1D271BFAB1F7613B2F4` |
| SR_HR.zip | `B2619FFF2FC73C17152983C066ADFAA25C4B626916B822BAD2FAE8BCD9BE41A5` |
| ne_10m_roads.zip | `880B235383A1E1CCF33F4EA6F82B6755A2FFBCE07E3974E412B43E88FE954AE9` |
| ne_10m_geography_regions_elevation_points.zip | `C7465B5DF43045C3B639AB26CE61128273C2391B597074077A55F06FE63E1C99` |
| ne_10m_admin_0_boundary_lines_land.zip | `16EAD035F539C8B6C23650C5845D86AD3556553E7456BDF9B4730210F26AACBE` |
| ne_10m_admin_0_countries.zip | `CE1AC7036499A0EDD641FBC093CD209A98F96A49D2ECA8480AAACAD35138A7F6` |
| ne_10m_admin_1_states_provinces_lines.zip | `86ACD56CE6C0E47F5FA79725591533B5766F26D6ED1437B086F2B8D4028FE456` |
| ne_10m_admin_1_states_provinces.zip | `EFC59726337323058F9446210ADC96673179CD344E053666EE3D28CB58BA2B05` |

## Binary format

The `ADM1` index uses the same offsets and deltas as `HUD1`. Three 16-bit byte counts precede open paths for country borders, major state lines and local divisions. The remaining records follow the city format, with the high bit of the rank marking country labels.

The `HUD1` header precedes 7,201 little-endian 32-bit offsets for 120 × 60 three-degree tiles in row order from the southwest. Offsets are relative to the end of the index. Identical consecutive offsets represent an empty ocean tile. Each nonempty tile starts with two 16-bit byte lengths, followed by the fine and coarse polygon rings and the city records.

Each ring has a 16-bit vertex count and pairs of signed, zigzag-encoded coordinate deltas in units of 1/4096 degree, measured from the tile origin. The high bit of the first byte indicates that the value continues in a second byte. Each city record stores two unsigned 16-bit coordinates followed by priority, UTF-8 byte count and the name itself. Priority and name length each occupy one byte. See [the generator](../../tools/build_atlas.py) and [the renderer](../../src/map.cpp).

The [context generator](../../tools/pack-map-context.mjs) writes a separate `GEO1` index with the same tile layout. A nonempty tile begins with a 16-bit byte length and a hillshade grid of 30 or 60 samples per side packed into two bits per sample with zero runs. A 16-bit count precedes the summit records with coordinates, elevation in meters and UTF-8 names. Road polylines follow, each with a 16-bit vertex count whose high bit identifies principal routes. Coordinates are in units of 1/2048 of a tile. Road vertices use zigzag deltas. The [renderer](../../src/map-context.inc) decodes only tiles near the current view.
