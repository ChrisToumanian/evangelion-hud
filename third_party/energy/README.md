# Offline power plants

Global Energy Observatory, Google, KTH Royal Institute of Technology in Stockholm, Enipedia, World Resources Institute. 2021. [Global Power Plant Database](https://www.wri.org/research/global-database-power-plants). Licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

The HUD uses a reduced snapshot from the [archived WRI repository](https://github.com/wri/global-power-plant-database). It keeps 21,337 plants of at least 10 MW, their names, coordinates, rated capacity and primary fuel. The catalog reflects historical records. Some plants have closed or changed capacity and newer plants may be missing.

To rebuild `plants.bin`, download the [pinned CSV](https://raw.githubusercontent.com/wri/global-power-plant-database/7a91cfbb2a4e272597acbc00506d61fc1ec73b3d/output_database/global_power_plant_database.csv), then run the following from the project root.

```powershell
node tools/pack-plants.mjs path/to/global_power_plant_database.csv
```

The generator checks the input SHA-256 and writes little-endian float32 latitude, longitude and MW, a fuel index, a one-byte name length and UTF-8 name bytes for each plant. The Windows resource compiler embeds the result in the executable. Normal builds use the checked-in catalog and need no CSV download or Node.js.
