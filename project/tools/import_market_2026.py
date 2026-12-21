"""Build the 2026 catalogue from the checked factual snapshot, without touching saves.

FC26 published ratings are separate from current club/position metadata. Missing
ratings remain UNRATED in the UI. Native unknown-player attributes use an existing
template level and are never labelled as official EA ratings.
"""
from pathlib import Path
import argparse,concurrent.futures,datetime,hashlib,json,math,re,shutil,sqlite3,struct,sys,time,unicodedata,urllib.request,zlib
sys.stdout.reconfigure(encoding='utf-8')
parser=argparse.ArgumentParser()
parser.add_argument('--facts',type=Path,default=Path(__file__).resolve().parents[1]/'data/market_2026_facts.json')
parser.add_argument('--assets',type=Path,default=Path(__file__).resolve().parents[1]/'app/src/main/assets')
parser.add_argument('--download',action='store_true')
parser.add_argument('--unwanted-crest',type=Path)
args=parser.parse_args()
facts=json.loads(args.facts.read_text(encoding='utf-8'))
assets=args.assets
out=assets/'media/donor'
out.mkdir(parents=True,exist_ok=True)
crest=assets/'databases/default/images_teams/ufg26'
crest.mkdir(parents=True,exist_ok=True)
avatars=assets/'media/avatars/fc26'
avatars.mkdir(parents=True,exist_ok=True)
date=datetime.date(2026,10,18)
def norm(s):return ''.join(c for c in unicodedata.normalize('NFKD',s.lower()) if c.isalnum())
def fetch(url,path):
    if path.is_file() and path.stat().st_size>100:return True
    if not args.download:return False
    for attempt in range(2):
        try:
            req=urllib.request.Request(url,headers={'User-Agent':'Mozilla/5.0'})
            with urllib.request.urlopen(req,timeout=25) as r:data=r.read()
            if not data.startswith(b'\x89PNG\r\n\x1a\n'):return False
            path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data);return True
        except Exception:
            if attempt==0:time.sleep(.3)
    return False
def png(color):
    # Native-compatible kit swatch generated as project geometry colour data;
    # this does not alter a supplied badge or player photograph.
    n=512;rows=bytearray()
    for y in range(n):
        rows.append(0)
        for x in range(n):
            f=.94+.035*math.sin(x*.041)*math.sin(y*.037)
            rows.extend([max(0,min(255,round(c*f))) for c in color]+[255])
    def chunk(tag,data):return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',n,n,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(rows))+chunk(b'IEND',b'')
leagues={
'13':(1,'England','Премьер-лига'),'19':(2,'Germany','Бундеслига'),'10':(3,'Netherlands','Эредивизи'),'53':(4,'Spain','Ла Лига'),
'16':(5,'France','Лига 1'),'350':(6,'Saudi Arabia','Саудовская Про-лига'),'39':(7,'United States','MLS'),
'MEDIA':(8,'Uzbekistan','Медиа Лига'),'31':(9,'Italy','Серия А'),'341':(10,'Mexico','Лига MX'),'353':(11,'Argentina','Лига Аргентины'),
'BRA':(12,'Brazil','Бразилия'),'17':(13,'France','Лига 2'),'14':(14,'England','Чемпионшип'),'20':(15,'Germany','Бундеслига 2')}
old={s.split('\t')[0]:s.split('\t') for s in facts['legacyClubs']}
custom={s.split('\t')[0]:s.split('\t') for s in facts['legacyPlayers'] if s.startswith('CUSTOM_')}
oldCards=[s.split('\t') for s in facts['legacyPlayers']]
alias_ids={'FA_MESSI':158023,'FA_NEYMAR':190871,'FA_MODRIC':177003,'FA_DIMARIA':183898,'FA_SUAREZ':176580,'FA_DEGEA':193080,'FA_RONALDO':20801,
'RMA_01':192119,'RMA_02':204963,'RMA_03':205452,'RMA_04':240130,'RMA_05':228618,'RMA_06':241637,'RMA_07':239053,'RMA_08':252371,'RMA_10':231747,'RMA_11':238794}
legacy_by_ea={alias_ids[p[0]]:p for p in oldCards if p[0] in alias_ids}
extra={
'ALN':('Al Nassr','ALN',(255,217,0),(28,66,137)),
'MIA':('Inter Miami CF','MIA',(247,181,205),(24,24,28)),
'ACM':('AC Milan','MIL',(205,23,25),(255,255,255)),
'MTY':('CF Monterrey','MTY',(9,36,68),(255,255,255)),
'ROS':('Rosario Central','ROS',(4,46,115),(255,210,20)),
'FIO':('ACF Fiorentina','FIO',(80,37,131),(255,255,255)),
'SAN':('Santos FC','SAN',(255,255,255),(25,25,25)),
'UBOY':('Unwanted Boys','UWB',(25,25,25),(232,232,232))}
clubs=[]
for code,t in facts['clubs'].items():
    lid,country,league=leagues[t['league_id']]
    if code in old:
        a=old[code];name=a[3];short=a[4];primary=list(map(int,a[5].split(',')));secondary=list(map(int,a[6].split(',')));logo='databases/default/'+a[7];kit=a[8];existing=int(a[1])
    else:
        name,short,primary,secondary=extra[code];logo=f'databases/default/images_teams/ufg26/{code}.png';kit=f'images_teams/ufg26/{code}';existing=0
    clubs.append(dict(code=code,eaID=t['id'],existingID=existing,league=lid,leagueName=league,country=country,name=name,short=short,primary=primary,secondary=secondary,logo=logo,kit=kit,source=t['source']))
for code,lg in [('SAN','BRA'),('UBOY','MEDIA')]:
    name,short,primary,secondary=extra[code];lid,country,league=leagues[lg]
    clubs.append(dict(code=code,eaID=1053 if code=='SAN' else 0,existingID=0,league=lid,leagueName=league,country=country,name=name,short=short,primary=primary,secondary=secondary,logo=f'databases/default/images_teams/ufg26/{code}.png',kit=f'images_teams/ufg26/{code}',source='https://www.santosfc.com.br/santos-fc-e-neymar-jr-renovam-contrato-ate-o-fim-de-2026/' if code=='SAN' else 'User-supplied crest; empty media club as requested'))
bycode={c['code']:c for c in clubs}
sources=[]
for c in clubs:
    code=c['code']
    if code not in old:
        target=assets/c['logo']
        if code=='UBOY':
            if args.unwanted_crest:shutil.copyfile(args.unwanted_crest,target)
            assert target.exists(),'Supply --unwanted-crest once (transparent user-approved emblem PNG)'
            url='User-supplied Unwanted Boys crest; exterior black background removed with imagegen at user request, 2026-10-18; original preserved in history/pre_unwanted_transparency_20_11/UBOY_original.png'
        else:
            url=facts['clubs'][code]['imageUrl'] if code!='SAN' else 'https://a.espncdn.com/i/teamlogos/soccer/500/2674.png'
            if code=='ACM':url='https://a.espncdn.com/i/teamlogos/soccer/500/103.png'
            assert fetch(url,target),('Missing crest',code,url)
        sources.append(dict(path=c['logo'],url=url,sha256=hashlib.sha256(target.read_bytes()).hexdigest()))
        for k,col in [(1,c['primary']),(2,c['secondary'])]:
            p=assets/f'databases/default/{c["kit"]}_kit_0{k}.png'
            if not p.exists():p.write_bytes(png(col))

native_keys=['physical_balance','physical_reaction','physical_acceleration','physical_velocity','physical_stamina','physical_agility','physical_shotpower','technical_standingtackle','technical_slidingtackle','technical_ballcontrol','technical_dribble','technical_shortpass','technical_highpass','technical_header','technical_shot','technical_volley','mental_calmness','mental_workrate','mental_resilience','mental_defensivepositioning','mental_offensivepositioning','mental_vision']
native_fields=['balance','reactions','acceleration','sprintSpeed','stamina','agility','shotPower','standingTackle','slidingTackle','ballControl','dribbling','shortPassing','longPassing','headingAccuracy','finishing','volleys','composure',None,None,'defensiveAwareness','positioning','vision']
players=[]
for p in facts['players']:
    ea=p['id'];r=p['fc26'];legacy=legacy_by_ea.get(ea)
    birth=datetime.datetime.strptime(p['birthdate'].split(' ')[0],'%m/%d/%Y').date()
    age=date.year-birth.year-((date.month,date.day)<(birth.month,birth.day))
    name=p.get('commonName') or (p['firstName']+' '+p['lastName']).strip()
    engine=int(r['overallRating']) if r else int(legacy[4]) if legacy else 64
    stats=r['stats'] if r else {}
    stat=lambda key: max(1,min(99,int(stats.get(key,{}).get('value',engine))))
    nine=list(map(int,legacy[5:14])) if not r and legacy else [stat(k) for k in ['sprintSpeed','acceleration','shortPassing','dribbling','finishing','standingTackle','stamina','strength','gkReflexes']]
    profile=[stat(k) if k else engine for k in native_fields]
    if not r and legacy:
        for at,value in zip([3,2,11,10,14,7,4,0,1],nine):profile[at]=value
    role=p['position']['shortLabel']
    model=legacy[15] if legacy else 'hammaga'
    value=int(legacy[14]) if legacy else max(50000,round(max(1,engine-40)**3*600*max(.3,1.3-max(0,age-23)*.06)/50000)*50000)
    avatar=legacy[16] if legacy and legacy[16] else ''
    players.append(dict(sourceID=f'EA_{ea}',eaID=ea,name=name,club=p['club'],age=age,role=role,rating=engine,ratingSource='FC26' if r else 'UNRATED',stats=nine,profile=profile,price=value,model=model,avatar=avatar,height=float(r['height'] or 182)/100 if r else 1.82,weight=int(r['weight'] or 77) if r else 77,alternates=','.join(x['shortLabel'] for x in (p.get('alternatePositions') or []))))
for p in players:
    prior=legacy_by_ea.get(p['eaID'])
    if prior and prior[0].startswith('RMA_'):
        assert norm(prior[1]) in norm(p['name']) or prior[0]=='RMA_11' and p['eaID']==238794 and p['name']=='Vini Jr.',(prior[0],prior[1],p['name'])
neymar=legacy_by_ea[190871]
players.append(dict(sourceID='EA_190871',eaID=190871,name='Neymar Jr',club='SAN',age=34,role='LW',rating=int(neymar[4]),ratingSource='UNRATED',stats=list(map(int,neymar[5:14])),profile=[int(neymar[4])]*22,price=int(neymar[14]),model=neymar[15],avatar=neymar[16],height=1.75,weight=68,alternates='CAM'))
for key,p in custom.items():
    nine=list(map(int,p[5:14]));profile=[int(p[4])]*22
    for at,value in zip([3,2,11,10,14,7,4,0,1],nine):profile[at]=value
    players.append(dict(sourceID=key,eaID=0,name=p[1],club='',age=int(p[2]),role=p[3],rating=int(p[4]),ratingSource='UFG',stats=nine,profile=profile,price=int(p[14]),model=p[15],avatar=p[16],height=1.82,weight=77,alternates=''))
def portrait(p):
    if p['club'] not in {'RMA','FCB','ARS','BAY','ATM','LIV','MCI','MUN','CHE','BVB','B04','PSG'} and not p['sourceID'].startswith('CUSTOM_'):p['avatar']='';return p['sourceID'],False
    if not p['eaID'] or p['avatar']:return p['sourceID'],bool(p['avatar'])
    url=f'https://ratings-images-prod.pulse.ea.com/FC25/full/player-portraits/p{p["eaID"]}.png?padding=0.7'
    path=f'media/avatars/fc26/{p["eaID"]}.png'
    if fetch(url,assets/path):p['avatar']=path;sources.append(dict(path=path,url=url,sha256=hashlib.sha256((assets/path).read_bytes()).hexdigest()));return p['sourceID'],True
    return p['sourceID'],False
with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
    results=list(pool.map(portrait,players))
print('Portraits available',sum(ok for _,ok in results),'of',len(players),flush=True)
def native_role(role):return {'ST':'CF','LW':'LM','LWF':'LM','RW':'RM','RWF':'RM','CDM':'DM','DMF':'DM','CMF':'CM','CAM':'AM','AMF':'AM','LWB':'LB','RWB':'RB','SS':'CF'}.get(role,role)
slots=[('GK',-1,0),('RB',-.70,-.85),('CB',-.90,-.28),('CB',-.90,.28),('LB',-.70,.85),('DM',-.30,0),('CM',-.05,-.45),('AM',.28,.30),('RM',.65,-.90),('CF',1,0),('LM',.65,.90)]
rosters=[];clubrows=[]
for c in clubs:
    pool=[p for p in players if p['club']==c['code']];remaining=sorted(pool,key=lambda p:(-p['rating'],p['sourceID']));ordered=[]
    for role,_,_ in slots:
        if not remaining:break
        def affinity(p):
            primary=native_role(p['role']);alts=[native_role(a) for a in p['alternates'].split(',')]
            if role=='GK' and primary!='GK':return -1000
            if role!='GK' and primary=='GK':return -1000
            return 100 if primary==role else 65 if role in alts else 45 if role in ['CM','DM','AM'] and primary in ['CM','DM','AM'] else 30 if role=='RM' and primary=='RB' or role=='LM' and primary=='LB' else 0
        chosen=max(remaining,key=lambda p:(affinity(p),p['rating']));ordered.append(chosen);remaining.remove(chosen)
    ordered+=remaining
    if len(pool)>=11:assert ordered[0]['role']=='GK' and sum(p['role']=='GK' for p in pool)>=1,c['code']
    for index,p in enumerate(ordered):rosters.append([c['code'],str(index),p['sourceID'],p['name'],native_role(p['role']),str(p['age']),str(p['rating'])])
    formation=''.join(f'<p{i+1}><position>{x},{y}</position><role>{role}</role></p{i+1}>' for i,(role,x,y) in enumerate(slots))
    clubrows.append([c['code'],str(c['existingID']),str(c['league']),c['name'],c['short'],','.join(map(str,c['primary'])),','.join(map(str,c['secondary'])),c['logo'].removeprefix('databases/default/'),c['kit'],formation,str(c['eaID']),c['leagueName'],'1' if len(pool)>=11 else '0'])
lines=[]
for p in players:lines.append([p['sourceID'],p['name'],str(p['age']),p['role'],str(p['rating'])]+list(map(str,p['stats']))+[str(p['price']),p['model'],p['avatar'],p['club'],p['ratingSource'],str(p['eaID']),str(p['height']),str(p['weight']),p['alternates'],','.join(map(str,p['profile']))])
for name,rows in [('players.tsv',lines),('clubs.tsv',clubrows),('club_players.tsv',rosters),('leagues.tsv',[[str(v[0]),v[1],v[2]] for v in sorted(leagues.values())])]:
    assert all('\t' not in field and '\n' not in field for row in rows for field in row)
    (out/name).write_text('\n'.join('\t'.join(row) for row in rows)+'\n',encoding='utf-8')
aliases=[[oldsource,f'EA_{ea}'] for oldsource,ea in alias_ids.items() if any(p['sourceID']==f'EA_{ea}' for p in players)]
(out/'player_aliases.tsv').write_text('\n'.join('\t'.join(row) for row in aliases)+'\n',encoding='utf-8')
names={}
for p in facts['players']:
    for name in [p.get('commonName') or '',p['firstName']+' '+p['lastName'],p['firstName'].split(' ')[0]+' '+p['lastName'],p['lastName']]:
        if name:names.setdefault(norm(name),set()).add(f'EA_{p["id"]}')
def identity(name):
    candidates=names.get(norm(name),set())
    return next(iter(candidates)) if len(candidates)==1 else None
native=[]
with sqlite3.connect('file:'+str((assets/'databases/default/database.sqlite').resolve()).replace('\\','/')+'?mode=ro',uri=True) as db:
    for pid,first,last in db.execute('SELECT id,firstname,lastname FROM players'):
        source=identity(first+' '+last) or identity(first.split(' ')[0]+' '+last)
        if source:native.append([source,str(pid),first,last])
clubaliases=[]
for line in facts['legacyClubPlayers']:
    t=line.split('\t');source=identity(t[2])
    if source and 'Запасной' not in t[2]:clubaliases.append([source,t[0]+'_'+t[1],t[2]])
for filename,rows in [('native_aliases.tsv',native),('club_aliases.tsv',clubaliases)]:
    (out/filename).write_text('\n'.join('\t'.join(row) for row in rows)+'\n',encoding='utf-8')
metadata={'schema':2,'snapshot':facts['snapshot'],'ratingEdition':facts['ratingEdition'],'ratingSource':facts['ratingsSource'],'players':players,'clubs':clubs,'nativeProfileKeys':native_keys,'unratedDisplay':'—; existing template attributes are not official FC26 ratings','counts':{'players':len(players),'clubs':len(clubs),'officialFC26':sum(p['ratingSource']=='FC26' for p in players),'unrated':sum(p['ratingSource']=='UNRATED' for p in players),'customUFG':len(custom)}}
(out/'catalog.json').write_text(json.dumps(metadata,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
oldClubJson=out/'clubs.json'
prior=json.loads(oldClubJson.read_text(encoding='utf-8')) if oldClubJson.exists() else {}
if 'market2026' not in prior:prior['legacyImport']=dict(prior)
prior['market2026']={'snapshot':facts['snapshot'],'clubs':clubs,'players':len(players),'unwantedPlayers':0}
oldClubJson.write_text(json.dumps(prior,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
provenance=assets/'licenses/market_2026_sources.json'
provenance.write_text(json.dumps({'date':facts['snapshot'],'ratingEdition':facts['ratingEdition'],'ratingSource':facts['ratingsSource'],'rosterSources':{c['code']:c['source'] for c in clubs},'images':sorted(sources,key=lambda x:x['path']),'rights':'Player photographs and club crests remain with their respective rights holders. Facts/ratings are attributed to EA; this is not a licence to the images.'},ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
print('PASS 2026 catalogue',metadata['counts'],flush=True)

# Apply the current user-requested portrait and custom-agent policy on regeneration.
from configure_catalog_20_12 import configure
configure(assets,args.facts)
