"""Actual production DB migration from fresh/20.10 saves and native crest serialization."""
from pathlib import Path
import argparse,json,re,shutil,subprocess,uuid
parser=argparse.ArgumentParser();parser.add_argument('--zig',required=True);args=parser.parse_args()
root=Path(__file__).resolve().parents[2]
project=root/'project';out=project/'verification/market_native';out.mkdir(parents=True,exist_ok=True)
assets=(project/'app/src/main/assets').resolve()
def method(source,signature):
    start=source.index(signature);i=source.index('{',start);depth=0
    while i<len(source):
        if source[i:i+2]=='//':
            i=source.find('\n',i);continue
        if source[i:i+2]=='/*':
            i=source.index('*/',i+2)+2;continue
        if source[i] in '\"\'':
            quote=source[i];i+=1
            while i<len(source) and source[i]!=quote:i+=2 if source[i]=='\\' else 1
        elif source[i]=='{':depth+=1
        elif source[i]=='}':
            depth-=1
            if depth==0:return source[start:i+1]
        i+=1
    raise ValueError(signature)
ui=(project/'jni/mobile_ui.cpp').read_text(encoding='utf-8')
utils=(root/'upstream/League-Soccer-master/src/utils.cpp').read_text(encoding='utf-8')
(out/'UFGProductionCalculateStat.hpp').write_text(method(utils,'float CalculateStat(')+'\n',encoding='utf-8')
(out/'UFGProductionMarketMetadata.hpp').write_text(method(ui,'struct TeamRow ')+';\nstd::vector<TeamRow> marketTeams;\n'+method(ui,'std::string Q(')+'\n'+method(ui,'const std::map<std::string,std::array<int,6>>& CardDisplayStats(')+'\n'+method(ui,'void CardMetadata(')+'\n',encoding='utf-8')
def run(command):subprocess.run([str(v) for v in command],cwd=root,check=True)
sqlite=out/'sqlite.o'
if not sqlite.exists():run([args.zig,'cc','-O2','-DSQLITE_THREADSAFE=1','-DSQLITE_OMIT_LOAD_EXTENSION=1','-c','deps/sqlite3/sqlite3.c','-o',sqlite])
common=['c++','-std=c++17','-O1','-Wno-ignored-attributes','-include','project/tests/UFGHostCompat.hpp','-I'+str(out)]
includes=['-Iupstream/League-Soccer-master/src','-Iproject/jni','-Ideps/boost','-Ideps/include','-Ideps/SDL2/include','-Ideps/sqlite3','-Iupstream/League-Soccer-master/src/data']
math=list((root/'upstream/League-Soccer-master/src/base/math').glob('*.cpp'))
shared=['project/tests/UFGMarketNativeTest.cpp','upstream/League-Soccer-master/src/utils/database.cpp']+math+[sqlite]
legacy=root/'history/pre_market_20_11/upstream/League-Soccer-master/src'
run([args.zig]+common+['-DUFG_LEGACY_SEED','-I'+str(legacy)]+includes+shared+[legacy/'data/donorcatalog.cpp',legacy/'data/donorclubs.cpp','-o',out/'seed_legacy.exe'])
run([args.zig]+common+includes+shared+['upstream/League-Soccer-master/src/data/donorcatalog.cpp','upstream/League-Soccer-master/src/data/donorclubs.cpp','-o',out/'market_native.exe'])
# Compile the actually delivered 20.12 catalogue and club-store source too.
seed11=root/'history/pre_media_20_13/upstream/League-Soccer-master/src'
run([args.zig]+common+['-DUFG_V20_11_SEED']+includes+shared+[seed11/'data/donorcatalog.cpp',seed11/'data/donorclubs.cpp','-o',out/'seed_20_11.exe'])
oldassets=out/'legacy_assets';(oldassets/'media/donor').mkdir(parents=True,exist_ok=True)
for name in ('players.tsv','clubs.tsv','club_players.tsv'):shutil.copyfile(root/'history/pre_market_20_11/project/app/src/main/assets/media/donor'/name,oldassets/'media/donor'/name)
tag=uuid.uuid4().hex[:12]
original=assets/'databases/default/database.sqlite'
legacydb=out/f'legacy_{tag}.sqlite';personal=out/f'personal_{tag}.sqlite'
freshdb=out/f'fresh_{tag}.sqlite';freshpersonal=out/f'fresh_personal_{tag}.sqlite'
run([out/'seed_legacy.exe',oldassets,original,legacydb,personal,out])
run([out/'market_native.exe',assets,original,freshdb,freshpersonal,out])
run([out/'market_native.exe',assets,original,legacydb,personal,out])
factory_assets=out/'factory_assets';(factory_assets/'media/donor').mkdir(parents=True,exist_ok=True)
for name in ('players.tsv','clubs.tsv','club_players.tsv','leagues.tsv','player_aliases.tsv','native_aliases.tsv','club_aliases.tsv'):
 source=root/'history/pre_media_20_13/project/app/src/main/assets/media/donor'/name
 if not source.exists():source=assets/'media/donor'/name
 shutil.copyfile(source,factory_assets/'media/donor'/name)
factorydb=out/f'factory_{tag}.sqlite';factorypersonal=out/f'factory_personal_{tag}.sqlite'
run([out/'seed_20_11.exe',factory_assets,original,factorydb,factorypersonal,out])
run([out/'market_native.exe',assets,original,factorydb,factorypersonal,out,'unpaid-defaults'])
for name in ('fresh_metadata.json','upgrade_metadata.json','factory_metadata.json'):
    data=json.loads((out/name).read_text(encoding='utf-8'))
    assert [p['clubCode'] for p in data]==['ALN','RMA','']
    assert data[0]['clubLogo'].endswith('/ALN.png') and data[1]['clubLogo'].endswith('/RMA.png') and data[2]['clubLogo']==''
(out/'run.json').write_text(json.dumps({'freshDB':str(freshdb),'upgradeDB':str(legacydb),'personalDB':str(personal),'tag':tag},indent=2)+'\n',encoding='utf-8')
print('PASS fresh and actual 20.10/20.12-to-20.13 SQL migration, unpaid agent cleanup and preserved paid purchases, saved transfer budget/XI, persisted buy/sell/free-agent state and production club-crest JSON.')
