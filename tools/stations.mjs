// Run with Node 22 and the raw input folder described in third_party/stations/README.md.
import fs from 'node:fs';
import readline from 'node:readline';
import path from 'node:path';
const dir=process.argv[2];
const data=k=>fs.readFileSync(path.join(dir,k+'.dat'),'utf8');
const csv=k=>data(k).trim().split(/\r?\n/).slice(1).map(l=>l.split(/,(?=(?:[^"]*"[^"]*")*[^"]*$)/).map(v=>v.replace(/^"|"$/g,'')));
const stations=new Map();
function add(key,lat,lon,...values){
  if(!Number.isFinite(+lat)||!Number.isFinite(+lon)||Math.abs(lat)>90||Math.abs(lon)>180||!(+lat||+lon))return;
  const bucket=key+':'+Math.floor(lat/4)+':'+Math.floor(lon/4);
  const line=[(+lat).toFixed(5),(+lon).toFixed(5),...values].map(x=>String(x??'').replace(/[\t\r\n]/g,' ').trim()).join('\t')+'\n';
  stations.set(bucket,(stations.get(bucket)||'')+line);
}
for(const r of JSON.parse(data('ham'))){
  if(r.operational&&r.callsign&&r.frequency>0)add('h',r.latitude,r.longitude,r.callsign,r.frequency,r.offset,r.encode,r.mode,r.city);
}
const tx=data('tx');
for(const r of JSON.parse(tx.slice(tx.indexOf('['),tx.lastIndexOf(']')+1)))add('w',r.lat,r.lon,r.callsign,r.freq,r.siteloc,r.power,r.sitestate);
const run=new Map(),freq=new Map();
for(const r of csv('run'))if(+r[7]===0&&+r[3]>(run.get(r[2])?.length||0))run.set(r[2],{length:+r[3],dir:r[8]+' / '+r[14]});
for(const r of csv('freq')){
  const rank=['TWR','CTAF','UNICOM','ATIS','AFIS','APP'].indexOf(r[3]);
  if(rank>=0 && rank<(freq.get(r[2])?.rank??9))freq.set(r[2],{rank,f:r[3]+' '+r[5]});
}
for(const r of csv('airports')){
  if(!r[2].endsWith('_airport'))continue;
  const rw=run.get(r[1]),f=freq.get(r[1]);
  if(!rw && !f && !r[12])continue;
  add('a',r[4],r[5],r[12]||r[1],r[3],r[6],rw?.dir,rw?.length,f?.f);
}
for await(const l of readline.createInterface({input:fs.createReadStream(path.join(dir,'US.txt')),crlfDelay:Infinity})){
  const r=l.split('\t'),tower=/\b(Fire Tower|Fire Lookout|Lookout Tower|Lookout Station)\b/i.test(r[1]);
  if(!tower && !['MT','PK'].includes(r[7]))continue;
  add(tower?'l':'p',r[4],r[5],r[1],r[10],r[15]||(+r[16]>-9999?r[16]:''));
}
for(const [k,lat,lon,name] of csv('country'))add('c',lat,lon,k,name);
for(const r of JSON.parse(data('tides')).stations)if(r.tidal)add('t',r.lat,r.lng,r.id,r.name);
let land=[];
for(const polygon of JSON.parse(data('natearth')).features){
  for(const ring of polygon.geometry.coordinates){
    const line=ring.map(([x,y])=>[Math.round(x*10),Math.round(y*10)].join(' ')).join('\t');
    land.push(line);
  }
}
stations.set('e:0:0',land.join('\n')+'\n');
fs.writeFileSync(path.join(dir,'catalog.tsv'),[...stations].sort().map(([key,lines])=>'#'+key+'\n'+lines).join(''));
console.log(stations.size+' occupied station tiles');
