# Offline HUD maps

The Windows resource compiler embeds `world.bin` in the portable EXE. No map service, external runtime files or Python install are needed to run the widget or build it from this checkout.

## Data and credits

- [GeoNames](https://www.geonames.org/) provides the [cities15000 data](https://download.geonames.org/export/dump/cities15000.zip) under [Creative Commons Attribution 4.0](https://creativecommons.org/licenses/by/4.0/). The HUD uses 34,294 place names from this snapshot. We uppercased the primary names, ranked places by population and administrative role, rounded coordinates and grouped the results into tiles. The adapted place data retains this attribution and license. GeoNames provides the data as is, without guarantees of accuracy or completeness.
- [Natural Earth 1:10m land](https://www.naturalearthdata.com/downloads/10m-physical-vectors/10m-land/) supplies [public domain](https://www.naturalearthdata.com/about/terms-of-use/) coastline geometry. The generator dissolves internal polygon seams, simplifies shorelines at two resolutions and clips land to each tile.

## Optional data refresh

Download [ne_10m_land.zip](https://naturalearth.s3.amazonaws.com/10m_physical/ne_10m_land.zip) and [cities15000.zip](https://download.geonames.org/export/dump/cities15000.zip) into `build/map-inputs`. Leave the archives intact. The bundled snapshot was built with Python 3.12 and Shapely 2.1.2. From the repository root, run the following in PowerShell.

```powershell
python -m venv build/map-tools
.\build\map-tools\Scripts\python.exe -m pip install shapely==2.1.2
.\build\map-tools\Scripts\python.exe tools/build_atlas.py build/map-inputs
.\build.ps1 -Test
```

GeoNames updates its archive periodically. The SHA-256 values of the input archives for this snapshot are listed below.

| File | SHA-256 |
| --- | --- |
| ne_10m_land.zip | `E547D749445EAA0964ABA76738090EC88F5E63C4585122170F98C67A7EA922DC` |
| cities15000.zip | `4EFE97FB61CBDD968EBCDA787FC310D3EEB799C4F0EDF1D271BFAB1F7613B2F4` |

## Binary format

The `HUD1` header precedes 7,201 little-endian 32-bit offsets for 120 × 60 three-degree tiles in row order from the southwest. Offsets are relative to the end of the index. Identical consecutive offsets represent an empty ocean tile. Each nonempty tile starts with two 16-bit byte lengths, followed by the fine and coarse polygon rings and the city records.

Each ring has a 16-bit vertex count and pairs of signed, zigzag-encoded coordinate deltas in units of 1/4096 degree, measured from the tile origin. The high bit of the first byte indicates that the value continues in a second byte. Each city record stores two unsigned 16-bit coordinates followed by priority, UTF-8 byte count and the name itself. Priority and name length each occupy one byte. See [the generator](../../tools/build_atlas.py) and [the renderer](../../src/map.cpp).
