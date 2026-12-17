// From the repository root run node tools/pack-plants.mjs path/to/global_power_plant_database.csv
import { createHash } from 'node:crypto'
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs'

// WRI Global Power Plant Database v1.3.0, CC BY 4.0. See third_party/energy/README.md.
const input = readFileSync(process.argv[2])
if (createHash('sha256').update(input).digest('hex') !== '4b1f93e0fd93664f18684d9b05d0a52ed9658c6a8cf0d21ff2520791379ba7fc')
  throw Error('Expected the pinned WRI CSV')
const fuels = ['Solar','Wind','Hydro','Gas','Nuclear','Coal','Oil','Biomass','Geothermal','Waste','Storage']
const records = []
for (const line of input.toString('utf8').split(/\r?\n/).slice(1)) {
  if (!line) continue
  const fields = Array.from(line.matchAll(/(?:^|,)("(?:[^"]|"")*"|[^,]*)/g),
    m => m[1].replace(/^"|"$/g,'').replaceAll('""','"'))
  const [,,name,,mw,lat,lon,fuel] = fields
  if (!name || !(Math.abs(lat) <= 90 && Math.abs(lon) <= 180 && Number(mw) >= 0)) throw Error(line)
  if (+mw < 10) continue
  const bytes = Buffer.from(name)
  if (bytes.length > 255) throw Error(name)
  const row = Buffer.alloc(14)
  row.writeFloatLE(+lat,0)
  row.writeFloatLE(+lon,4)
  row.writeFloatLE(+mw,8)
  row[12] = fuels.indexOf(fuel) // 255 for other
  row[13] = bytes.length
  records.push(row,bytes)
}
mkdirSync('third_party/energy',{recursive:true})
writeFileSync('third_party/energy/plants.bin',Buffer.concat(records))
console.log(records.length / 2,'power plants')
