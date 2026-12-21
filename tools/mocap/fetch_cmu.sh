#!/usr/bin/env bash
# Downloads the CMU motion capture clips listed in tools/mocap/cmu_selection.csv (BVH
# conversion by B. Hahne, mirrored at github.com/una-dinosauria/cmu-mocap) into
# project/mocap_sources/cmu/ and checks every file against its SHA-256.
# Licence: CMU Graphics Lab Motion Capture Database, free for research and commercial use;
# see tools/mocap/CMU_NOTICE.md for the acknowledgement text.
# UFG_MODIFIED_NOTICE: UFG Football 2027 animation tooling, 2026-12-05.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
dest="$root/project/mocap_sources/cmu"
commit=09a07f54f3bbb58797325f009282d0b2048a2871
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

git -C "$work" init -q cmu
git -C "$work/cmu" remote add origin https://github.com/una-dinosauria/cmu-mocap
git -C "$work/cmu" fetch -q --depth 1 --filter=blob:none origin "$commit"
mkdir -p "$dest"
paths=(READMEFIRST.txt)
while IFS=, read -r id _rest; do
  [ "$id" = id ] && continue
  subject=$((10#${id%%_*}))
  paths+=("data/$(printf %03d "$subject")/$id.bvh")
done < "$here/cmu_selection.csv"
git -C "$work/cmu" checkout -q FETCH_HEAD -- "${paths[@]}"
for p in "${paths[@]}"; do cp "$work/cmu/$p" "$dest/"; done

failed=0
while IFS=, read -r id _desc _cat _sec sha _rest; do
  [ "$id" = id ] && continue
  actual=$(sha256sum "$dest/$id.bvh" | cut -d' ' -f1)
  if [ "$actual" != "$sha" ]; then echo "checksum mismatch: $id"; failed=1; fi
done < <(python3 -c "
import csv,sys
for r in csv.reader(open('$here/cmu_selection.csv')): print(','.join([r[0],'',r[2],r[3],r[4]]))")
[ "$failed" = 0 ] && echo "OK: $((${#paths[@]} - 1)) clips in $dest"
exit "$failed"
