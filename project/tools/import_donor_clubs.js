// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
'use strict';
// Modified for UFG Android, 2026-10-16. Data conversion only; no Unity code is executed.
const fs=require('fs'),path=require('path'),crypto=require('crypto'),zlib=require('zlib');
const [donor,assets,logos]=process.argv.slice(2);if(!logos)throw Error('Usage: donorRoot assetsRoot downloadedFootballLogosRoot');
const source=fs.readFileSync(path.join(donor,'Assets/Scripts/CareerManager.cs'),'utf8');
const league={LALIGA:4,PREMIER_LEAGUE:1,BUNDESLIGA:2,LIGUE_1:5};
const old={ARS:2,FCB:3,BAY:4,BVB:5,MUN:6,RMA:8,AJA:1,PSV:7};
const names={BAY:'FC Bayern München',BMG:'Borussia Mönchengladbach',BHA:'Brighton & Hove Albion',CEL:'RC Celta de Vigo',ATM:'Atlético de Madrid',B04:'Bayer 04 Leverkusen',SVW:'SV Werder Bremen',FCU:'1. FC Union Berlin',TSG:'TSG 1899 Hoffenheim',OM:'Olympique de Marseille',OL:'Olympique Lyonnais',SRFC:'Stade Rennais FC',TFC:'Toulouse FC',SDR:'Stade de Reims',RCSA:'RC Strasbourg Alsace',AJA:'AFC Ajax',PSV:'PSV Eindhoven'};
const logoNames={RMA:'Real Madrid',FCB:'FC Barcelona',ATM:'Atlético de Madrid',ATH:'Athletic Bilbao',RSO:'Real Sociedad',BET:'Real Betis Balompié',VIL:'Villarreal CF',VAL:'Valencia CF',SEV:'Sevilla FC',OSA:'CA Osasuna',GET:'Getafe CF',CEL:'Celta de Vigo',MCI:'Manchester City',ARS:'Arsenal FC',LIV:'Liverpool FC',CHE:'Chelsea FC',MUN:'Manchester United',TOT:'Tottenham Hotspur',AVL:'Aston Villa',NEW:'Newcastle United',BHA:'Brighton & Hove Albion',WHU:'West Ham United',FUL:'Fulham FC',EVE:'Everton FC',BAY:'Bayern Munich',B04:'Bayer 04 Leverkusen',BVB:'Borussia Dortmund',RBL:'RB Leipzig',SGE:'Eintracht Frankfurt',VFB:'VfB Stuttgart',WOB:'VfL Wolfsburg',SCF:'SC Freiburg',TSG:'TSG 1899 Hoffenheim',FCU:'1.FC Union Berlin',SVW:'SV Werder Bremen',BMG:'Borussia Mönchengladbach',PSG:'Paris Saint-Germain',ASM:'AS Monaco',OM:'Olympique Marseille',LOSC:'LOSC Lille',OL:'Olympique Lyon',SRFC:'Stade Rennais FC',RCL:'RC Lens',OGCN:'OGC Nice',TFC:'FC Toulouse',SDR:'Stade Reims',RCSA:'RC Strasbourg Alsace',MHSC:'Montpellier HSC',AJA:'Ajax Amsterdam',PSV:'PSV Eindhoven'};
const secondary={FCB:'#A50044',ATM:'#FFFFFF',ATH:'#FFFFFF',BET:'#FFFFFF',SEV:'#FFFFFF',MCI:'#FFFFFF',ARS:'#FFFFFF',LIV:'#FFFFFF',CHE:'#FFFFFF',MUN:'#FFFFFF',TOT:'#FFFFFF',AVL:'#7A263A',NEW:'#FFFFFF',BHA:'#FFFFFF',WHU:'#1BB1E7',FUL:'#FFFFFF',EVE:'#FFFFFF',BAY:'#FFFFFF',B04:'#000000',BVB:'#000000',RBL:'#FFFFFF',SGE:'#FFFFFF',VFB:'#FFFFFF',WOB:'#FFFFFF',SCF:'#D71920',TSG:'#FFFFFF',FCU:'#F6DE00',SVW:'#FFFFFF',BMG:'#16994B',PSG:'#DA291C',ASM:'#FFFFFF',OM:'#FFFFFF',LOSC:'#FFFFFF',OL:'#FFFFFF',RCL:'#FFD700',RCSA:'#FFFFFF',MHSC:'#EF7D00',RMA:'#B7A269',AJA:'#FFFFFF',PSV:'#FFFFFF'};
const clubs=[];
for(const m of source.matchAll(/\w+\.clubs\.Add\(CreateClub\(([^\n]+)\)\);/g)){
 const a=[...m[1].matchAll(/"([^"\n]*)"|FormationType\.(\w+)|\b(\d+)\b/g)].map(t=>t[1]??t[2]??+t[3]);
 if(!league[a[3]])continue;if(a.length!==29)throw Error('Unexpected donor club signature '+a[0]+': '+a.length);
 const roster=[];const order=[10,9,7,8,6,4,5,3,2,1,0],roles=['GK','RB','CB','CB','LB','DM','CM','AM','RM','CF','LM'];
 for(let s=0;s<11;s++)roster.push({slot:s,name:a[7+order[s]*2],role:roles[s],age:s===0?28:25,rating:a[8+order[s]*2]});
 const subRoles=['GK','CB','CB','RB','DM','CM','AM','LM','RM','CF','CF'];
 const subNames=['Запасной вратарь','Запасной защитник 1','Запасной защитник 2','Запасной крайний защитник','Запасной опорник','Запасной полузащитник','Запасной плеймейкер','Запасной левый вингер','Запасной правый вингер','Запасной нападающий 1','Запасной нападающий 2'];
 for(let s=0;s<11;s++)roster.push({slot:11+s,name:a[0]+' '+subNames[s],role:subRoles[s],age:22+s%8,rating:Math.max(74,Math.min(84,a[10]-6-s%4))});
 clubs.push({code:a[0],existingID:old[a[0]]||0,league:league[a[3]],name:names[a[0]]||a[1],short:a[2],primary:a[5],secondary:secondary[a[0]]||'#FFFFFF',formation:a[6],roster});
}
if(clubs.length!==48||new Set(clubs.map(c=>c.code)).size!==48)throw Error('Expected 48 distinct domestic donor clubs');
for(const c of [{code:'AJA',existingID:1,league:3,name:'AFC Ajax',short:'AJA',primary:'#D2122E',secondary:'#FFFFFF',roster:[]},{code:'PSV',existingID:7,league:3,name:'PSV Eindhoven',short:'PSV',primary:'#ED1C24',secondary:'#FFFFFF',roster:[]}])clubs.push(c);
function walk(dir){return fs.readdirSync(dir,{withFileTypes:true}).flatMap(e=>e.isDirectory()?walk(path.join(dir,e.name)):[path.join(dir,e.name)]);}
const files=walk(path.join(logos,'logos')).concat(walk(path.join(logos,'history')).sort().reverse());
const crestDir=path.join(assets,'databases/default/images_teams/ufg15');fs.mkdirSync(crestDir,{recursive:true});
const sha=b=>crypto.createHash('sha256').update(b).digest('hex'),provenance=[];
const rgb=h=>[1,3,5].map(i=>parseInt(h.slice(i,i+2),16));
function png(color){
 const crc=b=>{let v=0xffffffff;for(const c of b){v^=c;for(let i=0;i<8;i++)v=(v>>>1)^((v&1)?0xedb88320:0);}return (v^0xffffffff)>>>0;};
 const chunk=(tag,data)=>{const t=Buffer.from(tag),size=Buffer.alloc(4),sum=Buffer.alloc(4);size.writeUInt32BE(data.length);sum.writeUInt32BE(crc(Buffer.concat([t,data])));return Buffer.concat([size,t,data,sum]);};
 const n=512,header=Buffer.alloc(13);header.writeUInt32BE(n);header.writeUInt32BE(n,4);header[8]=8;header[9]=6;
 const rows=Buffer.alloc(n*(1+n*4));for(let y=0;y<n;y++)for(let x=0;x<n;x++){
  const o=y*(1+n*4)+1+x*4,fold=.94+.035*Math.sin(x*.041)*Math.sin(y*.037);
  for(let c=0;c<3;c++)rows[o+c]=Math.max(0,Math.min(255,Math.round(color[c]*fold)));rows[o+3]=255;
 }
 return Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',header),chunk('IDAT',zlib.deflateSync(rows)),chunk('IEND',Buffer.alloc(0))]);
}
const positions=[[-1,0],[-.75,-.85],[-.9,-.28],[-.9,.28],[-.75,.85],[-.3,.2],[-.15,-.3],[.35,0],[.65,-.9],[1,0],[.65,.9]];
const rows=[],players=[];
for(const c of clubs){
 const file=files.find(f=>path.basename(f)===logoNames[c.code]+'.png');if(!file)throw Error('Missing downloaded crest '+c.code);
 const bytes=fs.readFileSync(file);fs.writeFileSync(path.join(crestDir,c.code+'.png'),bytes);
 const relative=path.relative(logos,file).replaceAll('\\','/');provenance.push({club:c.code,path:'databases/default/images_teams/ufg15/'+c.code+'.png',source:'https://github.com/luukhopman/football-logos/blob/2a3978f0b4730645c205d855a4bda54c161183e9/'+relative,sha256:sha(bytes),rights:'Club trademarks/artwork remain with their respective rights holders; repository does not supply a licence for the crests.'});
 const kit='images_teams/ufg15/'+c.code;
 if(!c.existingID)for(let k=1;k<=2;k++)fs.writeFileSync(path.join(crestDir,c.code+'_kit_0'+k+'.png'),png(rgb(k===1?c.primary:c.secondary)));
 const formation=positions.map((p,i)=>'<p'+(i+1)+'><position>'+p.join(',')+'</position><role>'+c.roster[i]?.role+'</role></p'+(i+1)+'>').join('');
 rows.push([c.code,c.existingID,c.league,c.name,c.short,rgb(c.primary).join(','),rgb(c.secondary).join(','),'images_teams/ufg15/'+c.code+'.png',kit,c.roster.length?formation:''].join('\t'));
 for(const p of c.roster)players.push([c.code,p.slot,p.name,p.role,p.age,p.rating].join('\t'));
}
const out=path.join(assets,'media/donor');fs.writeFileSync(path.join(out,'clubs.tsv'),rows.join('\n')+'\n');fs.writeFileSync(path.join(out,'club_players.tsv'),players.join('\n')+'\n');
fs.writeFileSync(path.join(out,'clubs.json'),JSON.stringify({schema:1,source:'User-supplied Unity donor CareerManager.cs domestic CreateClub data',sourceSHA256:sha(Buffer.from(source)),clubs,crests:provenance},null,2));
console.log('PASS 48 domestic donor clubs + 2 preserved Dutch clubs; 50 original crest files and 84 native-compatible colour kits (not official licensed shirt replicas).');
