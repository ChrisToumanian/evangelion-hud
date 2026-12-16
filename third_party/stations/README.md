# Embedded station data

The HUD includes a compact snapshot prepared on December 16, 2026. The runtime reads nearby four-degree tiles from resource 4. Windows Cabinet decompresses individual tiles in memory. No station service runs on the desktop.

| Input | Origin and use |
| --- | --- |
| [ham.dat](https://hearham.com/api/repeaters/v1) | Operational repeaters from [HearHam](https://hearham.com/), including user-contributed data. |
| [tx.dat](https://www.weather.gov/source/nwr/JS/ccl-data.js) | [NOAA Weather Radio](https://www.weather.gov/nwr/) transmitters. |
| [airports.dat](https://davidmegginson.github.io/ourairports-data/airports.csv) | [OurAirports](https://ourairports.com/data/) airport coordinates and names, public domain. |
| [run.dat](https://davidmegginson.github.io/ourairports-data/runways.csv) | OurAirports longest open runway by airport. |
| [freq.dat](https://davidmegginson.github.io/ourairports-data/airport-frequencies.csv) | OurAirports selected tower, advisory or information frequency. |
| [US.zip](https://download.geonames.org/export/dump/US.zip) | Extract US.txt from [GeoNames](https://www.geonames.org/), licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). US peaks and named lookout sites are filtered and rounded. Elevations include digital elevation model estimates. |
| [tides.dat](https://api.tidesandcurrents.noaa.gov/mdapi/prod/webapi/stations.json?type=waterlevels) | [NOAA CO-OPS](https://tidesandcurrents.noaa.gov/) tidal gauge locations. |
| [natearth.dat](https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_110m_land.geojson) | [Natural Earth](https://www.naturalearthdata.com/) public domain 1:110m land outlines rounded to tenths of a degree. |
| [country.dat](https://raw.githubusercontent.com/google/dspl/master/samples/google/canonical/countries.csv) | Google DSPL country centers for national outage markers. |

## Rebuilding the catalog

Save the linked inputs with the names above in a local directory such as `build/stations`. Extract `US.txt` there and run these commands from the repository root with Node.js 22 and MinGW-w64 installed.

```powershell
node tools/stations.mjs build/stations
g++ -O2 tools/pack-stations.cpp -lcabinet -o build/pack-stations.exe
./build/pack-stations.exe build/stations/catalog.tsv third_party/stations/catalog.bin
```

The prep script filters and joins station records before packing. Inputs change over time. The catalog is an offline reference and cannot verify licenses, operating hours, tower access, station status or the availability of an airport service.

## Geomagnetic model

`wmm.inc` contains the 90 numerical coefficient rows of the [NOAA and British Geological Survey World Magnetic Model 2025](https://www.ncei.noaa.gov/products/world-magnetic-model). The source [coefficient file](https://raw.githubusercontent.com/boxpet/pygeomag/main/pygeomag/wmm/WMM_2025.COF) is mirrored by pygeomag. The calculation uses sea-level coordinates and appears only during the model's 2025–2029 validity period. It is an estimate for the selected city.

The separate [Astronomy Engine](https://github.com/cosinekitty/astronomy) C source and header carry the [MIT license](../astronomy/LICENSE). Its copyright and license are also embedded in the executable as resource 5.
