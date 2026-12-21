# National-team crests (2027.51)

`flags/*.svg` are the public-domain "Flag of …" files from Wikimedia Commons (sources and
SHA-256 in `assets/licenses/THIRD_PARTY_ASSETS.md`).

    node render.js flags                       # SVG -> 900x600 PNG (Playwright Chromium)
    python3 crest.py flags <out> Ubuntu-B.ttf  # UFG shield crests, 256x256 <code>.png
    python3 cuplogo.py ufg_nations.png Ubuntu-B.ttf

Crests go to `project/app/src/main/assets/databases/default/images_teams/nations/`, the cup mark
to `.../images_competitions/ufg_nations.png`. Teams and squads are created at runtime by
`EnsureNationalTeams()` (`upstream/.../src/data/generatedclubs.cpp`, league 90).
