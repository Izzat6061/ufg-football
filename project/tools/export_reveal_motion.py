"""Rebuild offline 60Hz stage palettes with the unchanged production rig and clip sampler."""
from pathlib import Path
import argparse,subprocess
p=argparse.ArgumentParser();p.add_argument('--zig',required=True);args=p.parse_args()
root=Path(__file__).resolve().parents[2];out=root/'project/verification/reveal_export';out.mkdir(parents=True,exist_ok=True)
math=list((root/'upstream/League-Soccer-master/src/base/math').glob('*.cpp'))
command=[args.zig,'c++','-std=c++17','-O2','-Wno-ignored-attributes','-include','project/tests/UFGHostCompat.hpp','-Iupstream/League-Soccer-master/src','-Iupstream/League-Soccer-master/src/onthepitch','-Ideps/boost','-Ideps/include','-Ideps/SDL2/include','project/tools/UFGRevealMotionExport.cpp']
subprocess.run(command+[str(f) for f in math]+['-o',str(out/'export.exe')],cwd=root,check=True)
subprocess.run([str(out/'export.exe'),str(root/'project/app/src/main/assets'),str(root/'project/app/src/main/assets/media/reveal')],cwd=root,check=True)
