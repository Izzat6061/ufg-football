from pathlib import Path
import subprocess,sys,json
import argparse
parser=argparse.ArgumentParser();parser.add_argument('--zig',required=True);args=parser.parse_args()
r=Path(__file__).resolve().parents[2];zig=args.zig;out=r/'project/verification/media_goals';out.mkdir(parents=True,exist_ok=True)
math=list((r/'upstream/League-Soccer-master/src/base/math').glob('*.cpp'))
for mode in ['baseline','current']:
 command=[zig,'c++','-std=c++17','-O2','-Wno-ignored-attributes','-include','project/tests/UFGHostCompat.hpp','-Iupstream/League-Soccer-master/src','-Iupstream/League-Soccer-master/src/onthepitch','-Ideps/boost','-Ideps/include','-Ideps/SDL2/include','project/tests/UFGMediaGoalTest.cpp']
 if mode=='baseline':command+=['-DUFG_GOAL_BASELINE']
 subprocess.run(command+[str(p) for p in math]+['-o',str(out/(mode+'.exe'))],cwd=r,check=True)
 subprocess.run([str(out/(mode+'.exe')),str(out/mode)],cwd=r,check=True)
a=(out/'baseline/default_pose.bin').read_bytes();b=(out/'current/default_pose.bin').read_bytes();assert a==b,'Default goal animation was changed'
print('PASS default goal poses bit-identical to delivered 20.12 across entire timeline:',len(a),'bytes')
