#!/usr/bin/env bash
# Restores the parts of UFG Football that are not stored in git (game assets,
# vendored native dependencies, model sources, market data) from an extracted
# UFG_Fotball_2026_v20_17 source folder.
#
#   tools/restore_assets.sh /path/to/UFG_Fotball_2026_v20_17
#
# Existing files are overwritten; files tracked in git (football.config,
# locale/*.ini, media/shaders/) are left as they are in the repository.
set -euo pipefail

src="${1:?usage: $0 /path/to/UFG_Fotball_2026_v20_17}"
repo="$(cd "$(dirname "$0")/.." && pwd)"

for need in project/app/src/main/assets/media deps/SDL2 upstream/League-Soccer-master/src; do
  [ -e "$src/$need" ] || { echo "Not a UFG source folder (missing $need): $src" >&2; exit 1; }
done

copy_tree() { # $1 = relative path
  echo "  $1"
  mkdir -p "$repo/$1"
  (cd "$src/$1" && tar cf - .) | (cd "$repo/$1" && tar xf -)
}

echo "Restoring into $repo:"
copy_tree deps
copy_tree project/model_sources
assets=project/app/src/main/assets
mkdir -p "$repo/$assets"
for entry in "$src/$assets"/* "$src/$assets"/media/*; do
  rel="${entry#"$src/"}"
  # Tracked in git: football.config, locale/, media/shaders/ (never overwrite).
  case "$rel" in */football.config|*/locale|*/media|*/media/shaders) continue ;; esac
  if [ -d "$entry" ]; then copy_tree "$rel"; else mkdir -p "$repo/$(dirname "$rel")"; cp "$entry" "$repo/$rel"; fi
done
cp "$src/project/data/market_2026_facts.json" "$repo/project/data/"
# Assets modified in git (e.g. the referee kit) win over the archive copy.
git -C "$repo" checkout -- project/app/src/main/assets/media/objects project/app/src/main/assets/media/donor \
  project/app/src/main/assets/media/sounds project/app/src/main/assets/licenses 2>/dev/null || true
git -C "$repo" checkout -- project/app/src/main/assets/media/reveal 2>/dev/null || true
# 2027.21: the archive's previous Ronaldo body (ronaldo_v14) - replaced by the tracked cr7 model.
donor="$repo/project/app/src/main/assets/media/objects/players/donor"
rm -f "$donor"/donor_ronaldo_clubkit_* "$donor"/donor_ronaldo_kit_3.png "$donor"/donor_ronaldo_skin_0.png \
  "$donor"/donor_ronaldo_skin_6.png "$donor"/donor_ronaldo_skin_7.png "$donor"/donor_ronaldo_skin_8.png
# 2027.46: the old generic bodies are retired - hammaga (menu reveal) and man_player (generic_mp,
# the moustached man): players without their own model and the officials use the squad bodies.
rm -f "$donor"/hammaga.ufgp "$donor"/donor_hammaga_* "$donor"/generic_mp.ufgp "$donor"/donor_generic_mp_* \
  "$repo/project/app/src/main/assets/media/reveal"/hammaga.ufg[rt]

# 2027.46: the archive carries test screenshots in the assets root (V13_*, difficulty_*, room_*,
# ...; 168 files, nothing loads them, they went into the APK) and a backup of a menu background.
find "$repo/project/app/src/main/assets" -maxdepth 1 -name '*.png' ! -name ufg_menu_player.png \
  ! -name ufg_ronaldo.png ! -name ufg_splash.png -delete
rm -f "$repo/project/app/src/main/assets/media/menu/backgrounds/megabackground01.jpg.orig"

# 2027.18: shirt numbers on the archive's donor models (the tracked ones already have them).
python3 "$repo/tools/models/shirt_numbers.py" "$repo/project/app/src/main/assets/media/objects/players/donor" ||
  echo "WARNING: shirt numbers not added (tools/models/shirt_numbers.py)" >&2
# 2027.21: kit maps for every donor model (the club kit design on the real-player bodies too).
python3 "$repo/tools/models/kit_mapping.py" "$repo/project/app/src/main/assets/media/objects/players/donor" >/dev/null ||
  echo "WARNING: kit maps not built (tools/models/kit_mapping.py)" >&2

echo "Done. These files are git-ignored; see docs/ENGINEERING.md."
