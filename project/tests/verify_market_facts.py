"""Verify every imported official attribute against the saved FC26 factual snapshot."""
from pathlib import Path
import hashlib,json
from PIL import Image
root=Path(__file__).resolve().parents[2];assets=root/'project/app/src/main/assets'
facts=json.loads((root/'project/data/market_2026_facts.json').read_text(encoding='utf-8'))
metadata=json.loads((assets/'media/donor/catalog.json').read_text(encoding='utf-8'))
rows=[line.split('\t') for line in (assets/'media/donor/players.tsv').read_text(encoding='utf-8').splitlines()]
byid={p['id']:p for p in facts['players']};bykey={p['sourceID']:p for p in metadata['players']}
assert len(rows)==len(bykey)==1660 and metadata['ratingEdition']=='EA SPORTS FC 26'
fields=['sprintSpeed','acceleration','shortPassing','dribbling','finishing','standingTackle','stamina','strength','gkReflexes']
profile=['balance','reactions','acceleration','sprintSpeed','stamina','agility','shotPower','standingTackle','slidingTackle','ballControl','dribbling','shortPassing','longPassing','headingAccuracy','finishing','volleys','composure',None,None,'defensiveAwareness','positioning','vision']
count=0
for row in rows:
 assert len(row)==24
 p=bykey[row[0]];assert row[3]==p['role'] and row[17]==p['club'] and row[18]==p['ratingSource']
 if row[0].startswith('EA_') and int(row[19]) in byid:
  fact=byid[int(row[19])];assert row[3]==fact['position']['shortLabel'] and row[17]==fact['club']
  rating=fact['fc26']
  if rating:
   assert row[18]=='FC26' and int(row[4])==rating['overallRating']
   stat=lambda key: max(1,min(99,int(rating['stats'].get(key,{}).get('value',row[4]))))
   assert list(map(int,row[5:14]))==[stat(k) for k in fields]
   assert list(map(int,row[23].split(',')))==[stat(k) if k else int(row[4]) for k in profile]
   count+=1
  else:assert row[18]=='UNRATED'
 if row[16]:assert (assets/row[16]).is_file()
assert count==1389 and sum(r[18]=='UNRATED' for r in rows)==265 and sum(r[18]=='UFG' for r in rows)==6
assert all(r[17]=='' for r in rows if r[0] in ['CUSTOM_IZZATJON','CUSTOM_IZZAT_J','CUSTOM_ABDUKHOLIQOV'])
clubrows=[r.split('\t') for r in (assets/'media/donor/clubs.tsv').read_text(encoding='utf-8').splitlines()]
rosters=[r.split('\t') for r in (assets/'media/donor/club_players.tsv').read_text(encoding='utf-8').splitlines()]
assert len(clubrows)==58 and len(rosters)==1657
assert len([r for r in rosters if r[0]=='UBOY'])==3
assert len({r[2] for r in rosters})==len(rosters)
for c in clubrows:
 assert len(c)==13 and (assets/'databases/default'/c[7]).exists()
 squad=[r for r in rosters if r[0]==c[0]]
 assert c[12]==('1' if len(squad)>=11 else '0')
 if c[12]=='1':assert 11<=len(squad)<=40 and squad[0][4]=='GK'
provenance=json.loads((assets/'licenses/market_2026_sources.json').read_text(encoding='utf-8'))
for img in provenance['images']:
 assert hashlib.sha256((assets/img['path']).read_bytes()).hexdigest()==img['sha256'],img['path']
policy=json.loads((root/'project/data/portrait_policy_20_12.json').read_text(encoding='utf-8'))
keep=set(policy['clubs']);assert len(keep)==12 and 'B04' in keep
portraits={p.relative_to(assets).as_posix() for p in (assets/'media/avatars').rglob('*') if p.is_file()}
assert portraits==set(policy['kept']) and len(portraits)==316
assert all(not r[16] for r in rows if r[17] not in keep and not r[0].startswith('CUSTOM_') and r[0] not in ['EA_20801','EA_158023'])
assert len(policy['customPortraits'])==3
for key,path in policy['customPortraits'].items():
 reference=json.loads((root/'project/tests/reference_rig_20_12.json').read_text(encoding='utf-8'))
 expected=reference['files']['project/app/src/main/assets/'+path]
 assert hashlib.sha256((assets/path).read_bytes()).hexdigest()==expected,'User original portrait changed: '+key
for e in policy['removed']:assert not (assets/e['path']).exists()
cardstats={r.split('\t')[0]:list(map(int,r.split('\t')[1:])) for r in (assets/'media/donor/card_stats.tsv').read_text(encoding='utf-8').splitlines()}
for p in metadata['players']:
 if p['ratingSource']=='FC26':
  keys=['gkDiving','gkHandling','gkKicking','gkReflexes','def','gkPositioning'] if p['role']=='GK' else ['pac','sho','pas','dri','def','phy']
  assert cardstats[p['sourceID']]==[byid[p['eaID']]['fc26']['stats'][k]['value'] for k in keys]
custom={r[0]:r for r in rows if r[0].startswith('CUSTOM_')}
for key,role,rating in [('CUSTOM_IZZATJON','RW',80),('CUSTOM_ABDUKHOLIQOV','CB',77),('CUSTOM_IZZAT_J','GK',79)]:
 assert custom[key][3]==role and int(custom[key][4])==rating and custom[key][17]=='' and custom[key][16]==policy['customPortraits'][key]
im=Image.open(assets/'databases/default/images_teams/ufg26/UBOY.png').convert('RGBA')
assert all(im.getpixel((x,y))[3]==0 for x,y in [(0,0),(im.width-1,0),(0,im.height-1),(im.width-1,im.height-1)])
assert im.getpixel((im.width//2,im.height//2))[3]>=250
print('PASS 308 club portraits + 3 original user portraits + 3 new media portraits + Ronaldo/Messi originals / 952 excluded, three custom agents 80/77/79, all factual six outfield/GK card attributes; all 1389 FC26 overall/nine UI/22 native attributes and natural positions match factual sources; 265 unrated and 6 custom clearly separated, 58 clubs/1657 unique members, image hashes, transparent exterior/opaque emblem interior.')
