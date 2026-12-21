# Asset sources and modifications — UFG 2026.20.0

## V20 supplied donor menu recordings

Copied unchanged from the user-supplied Unity_FootBall-master project, `Assets/Resources/Audio/Menu/`, on 16 October 2026. Playlist/fade behavior adapted from `Assets/Scripts/MenuMusicManager.cs` (two ordered tracks, volume .34, fade .32/second, pause outside menus); Unity source/dependencies are not compiled into this Android application.

| Recording (APK media/music/) | Bytes | SHA-256 |
|---|---:|---|
| 01_Hot_for_a_Min.ogg | 2795557 | 524d758169172acd8e0166c7ed22ff5eed96d5353f87f872ebe57e47c96b46bb |
| 02_INJI_The_One.ogg | 2448569 | c59238aac7bf5fa10c1986007ba70dd87469c7bc77ffe51010efd1d517e26a12 |

Supplied filenames are identifiers, not verified creator/rights attribution. No explicit redistribution or commercial music license has been established for these recordings. They are not CC0 or Apache-2.0 assets. Obtain/verify the relevant rights before public distribution, or replace them with cleared recordings. No claim of extracting eFootball assets or adding new open-source music.

V19 adds no external assets/dependencies. Existing crowd/model/photo/animation asset bytes are unchanged. All new stadium clothing, lighting, haze and player rim-light changes are mathematical renderer operations; supporter instancing reuses the same mesh/animation resources. Full code changes are recorded in MODIFICATIONS.md.

V18 adds no downloaded assets or dependencies. Its pitch detail sampler reuses the unchanged supplied `media/textures/pitch/seamlessgrass08.png`; changes are render-time sampling, photo-derived grading, normal relief and mowing response, as recorded in MODIFICATIONS.md. This reuse does not establish new redistribution rights to the original photo.

## Android Frame Pacing (code dependency, not artwork)

Unmodified `androidx.games:games-frame-pacing:2.1.3` from [Google Maven](https://dl.google.com/dl/android/maven2/androidx/games/games-frame-pacing/2.1.3/games-frame-pacing-2.1.3.aar). Stable version selection checked against [Android Games releases](https://developer.android.com/jetpack/androidx/releases/games). AAR SHA-256: `a9f83e0cf47d694ed2cea0ae995d5cf7411060d9d4b680610430d03d6b20ea27`. Retained AOSP copyright, Apache-2.0 license, original headers/ARM32/ARM64 static archives. Source location: [Android Games SDK](https://android.googlesource.com/platform/frameworks/opt/gamesdk/). Full copied license in APK `licenses/Swappy-Apache-2.0.txt`; extraction details in `deps/swappy-2.1.3/README-UFG.md`. No changes to Swappy binaries or headers; new engine integration is described in MODIFICATIONS.md.

## Recorded football and whistle cues

“Ball Kicked” and “Whistle, plastic #2” by Joseph SARDIN / BigSoundBank. Source pages identify these recordings as CC0 1.0:

- https://bigsoundbank.com/ball-kicked-s1044.html
- https://bigsoundbank.com/whistle-plastic-2-s1105.html
- License: https://creativecommons.org/publicdomain/zero/1.0/

Derived files: `media/sounds/ballsound.wav`, `kick_02.wav`–`kick_05.wav`, `whistle2.wav`, `whistle3.wav`. Changes: isolated/cropped events, EQ, gain limiting, fades, mono 44,100 Hz 16-bit PCM conversion. Exact intervals and original/derived SHA-256 values: packaged `licenses/audio_sources.json`. No endorsement implied.

## Stadium crowd

“Free Crowd Cheering Sounds” by Gregor Quendel, https://www.gregorquendel.com/ . Source: https://opengameart.org/content/free-crowd-cheering-sounds . Licensed CC BY 4.0: https://creativecommons.org/licenses/by/4.0/ .

Used recordings: track 10 “Ambience” and track 01 “Strong cheering and strong rhythmic cheering” from that collection. Derived files: `media/sounds/crowd01.wav`, `crowd02.wav`. Changes: first 28 seconds excerpted, 1-second tail/head crossfade yielding 27-second loops, EQ, loudness normalization, mono 44,100 Hz 16-bit PCM conversion. Original titles, hashes and exact transforms appear in `licenses/audio_sources.json`. Attribution and change notice must accompany redistribution. No endorsement by the author is implied. These two recordings are CC BY 4.0, not CC0.

## Club crests — rights not established

50 PNGs copied without image alteration from https://github.com/luukhopman/football-logos at commit `2a3978f0b4730645c205d855a4bda54c161183e9`. Each selected source path, pinned download URL and SHA-256 is recorded in `media/donor/clubs.json`. Most are the repository's current set; absent clubs use the latest matching historical file available there. This is not a claim that all 50 are newly redesigned official crests.

The downloaded repository supplies no license grant for these club artworks. Public availability is not redistribution permission. Club names/emblems remain the relevant owners' marks/artwork; they are not labeled MIT, CC0 or Apache-2.0. Before public/commercial distribution, obtain suitable permission or replace them with cleared artwork. This private development delivery does not resolve those rights.

## Donor and user-provided models/artwork

Unity donor supplied by the user: `Unity_FootBall-master`. Domestic club data converted from its `CareerManager.cs` (source hash in `media/donor/clubs.json`); no downloaded third-party runtime library was added. New-club kit atlas swatches are generated club-color fabric, not claimed official jersey replicas. The original eight kit assets are retained.

Crowd portraits, foreground crowd geometry/VAT, startup artwork, avatars and player GLB/FBX-derived meshes/textures retain their original ownership/terms. The donor's RenderCrowd MIT code license does not automatically license character art. Existing donor notices and source metadata are preserved. Model/likeness redistribution rights must be independently established; a user-supplied file is not proof of permission.

## Original assets and dependencies

Original assets not named above retain their existing notices/terms. The engine Apache license is not a blanket license for every texture, recording, badge or player likeness. Original dependency/font licenses remain alongside their source/assets and selected runtime copies are shipped under `licenses/`.


20.9 user-supplied motion: model.glb, clip Brag_n_Claps_Clean. Extracted motion only; no mesh/material/texture added from this GLB. Original GLB SHA-256 b167659380403654782992a188039f2b27e4afc960a08915ba80ea0892a6c0e0. Existing asset notices remain applicable.


20.10: same user-supplied Brag_n_Claps_Clean source motion (GLB SHA-256 above); offline anatomical retarget constraints added. No new character mesh, texture, recording, font or external runtime dependency was added. Existing source channels and asset provenance are preserved; only the derived native pose samples/offsets changed.


20.11: factual FC26 player ratings from EA drop API; current club/position metadata from EA club pages, edition kept separate. Player portraits from EA ratings image service; new professional club crests from EA/ESPN URLs recorded in assets/licenses/market_2026_sources.json. Photographs and club trademarks remain the rights of their respective owners; retrieval does not grant a redistribution licence. User supplied Unwanted Boys crest: exterior background made transparent with imagegen at user request, original file retained in history/pre_unwanted_transparency_20_11/. No new player mesh or animation was imported in this update.


20.12: 308 existing club portraits plus the three original user-supplied Izzatjon, Izzat goalkeeper and Abduholiqov portraits retained without recompression; 954 removed from active assets. No new photographs or meshes were downloaded. Existing FC26 factual snapshot supplies the six displayed card attributes, including goalkeeper equivalents. Retained image provenance remains in assets/licenses/market_2026_sources.json; earlier attributions remain applicable.


20.13: three user-supplied GLBs and images retained unchanged under project/model_sources/media_20_13 and history/user_media_20_13; game conversions, alpha portrait edits and club uniform changes are UFG derivatives. Full embedded motion channels retained, runtime retarget uses the existing 13-bone body rig. Ronaldo/Messi portraits are restored byte-identical from delivered 20.11, without new EA downloads. Current count 316; original three custom-agent portraits retained unchanged. Image prompts/provenance: project/data/media_art_20_13.json; model/motion hashes in donor manifest and IMPORT.json.


20.14: the 20.13 limitation of 13-bone personal presentation is superseded for the three supplied characters in card-stage and on-pitch goal visuals by UFGFUL1 full 52-joint, four-influence conversions with original source finger channels. Conversion source/provenance: project/tools/export_full_reveal.py, media/reveal/FULL_IMPORT.json and IMPORT.json. Original supplied GLBs stay unchanged outside APK assets. Abdujabborov derived hair-only 2.5mm clearance is documented separately; black source hair texture unchanged. All 316 portraits and earlier notices retained. No additional external media acquired.


20.15: no player/model/animation/kit/portrait source changes or new media. All prior provenance, licences and 316 retained portraits remain applicable. Changes are derived UFG C++ gameplay assistance and tests, documented against delivered 20.14 with exact original backups.

## 2027.16: player models, ball, whistle, crowd

User-supplied Sketchfab downloads, converted by `tools/models/prepare_players.py` (gltfpack 1.3.0 simplification, skin baked into the bind pose, bone names mapped to the Mixamo set, tongue/teeth/cornea dropped, textures downscaled) and `project/tools/import_donor_players.js` into `media/objects/players/donor/`:

| File | Title / author | Licence (GLB `asset.extras`) | Source | Original GLB SHA-256 |
|---|---|---|---|---|
| `generic_fp.ufgp`, `donor_generic_fp_*` | "Football player" — tomleeosborn | Sketchfab Standard (https://sketchfab.com/licenses): use inside a product allowed, no stand-alone redistribution of the model | https://sketchfab.com/3d-models/football-player-7a090ff29ec04800b30e4461a056bafb | `6f6c1b5f9cd6bb600500b03a6c100aed777d72521574c4e115d3fe736df9ab02` |
| `generic_mp.ufgp`, `donor_generic_mp_*` | "Man Player" — RiverofCreative | CC BY 4.0 (attribution required) | https://sketchfab.com/3d-models/man-player-4c7133dbb06e4136891d59231372d818 | `bb0e9f1ed0147b988d93b7dc6564b480efb05085c3bb78d2d74e7b01cff0d78b` |
| `neymar.ufgp`, `donor_neymar_*` | "neymar 3d free football model #free + animation" — Ltti....................Ttg | CC BY 4.0 (attribution required) | https://sketchfab.com/3d-models/neymar-3d-free-football-model-free-animation-abe6e9655ca24423ad3d34a7c773a765 | `4fcde941e04d9ff0d194a658b44b983da80a0577ee42c98926bf40c43720b37c` |

Changes: decimated meshes, man_player got knitted socks on the shins (generated texture), the football_player atlas split into skin and kit parts, kits are recoloured to the team colours at run time. CC BY 4.0 does not cover a real person's likeness: the Neymar model depicts a real player, and the right to use his likeness is not granted by the model licence. No endorsement by the authors is implied.

Ball: "SoccerBall" (Sports Balls Set) — HighPSI Studios, CC0 1.0, user-supplied pack `soccer-ball-free-game-ready-pbr-3-lods.zip` (SHA-256 `e1dc9278c91065728cee7d47c240c79f0f4f38724ecec903523e1b954e6e729b`). Converted by `tools/models/ball_to_ase.py` to `media/objects/balls/hps.ase` + `ball_hps.jpg` (LOD0, axes changed, drawn 15 % larger, base colour × AO). `generic.object` points to it; the old `generic.ase`/`ball.jpg` stay in the package unused.

Whistle: `whistle2.wav`, `whistle3.wav` are synthesized by `tools/audio/make_sounds.py` (no recording, no third-party rights); they replace the BigSoundBank-derived whistles. No GitHub repository with a clear licence and a usable recording was found (candidates had no licence, broken files or Git LFS pointers only).

Crowd: `crowd01.wav`, `crowd02.wav` are still derived from Gregor Quendel's CC BY 4.0 recordings (section "Stadium crowd" above); 2027.16 changes: four detuned/time-shifted layers mixed, EQ, synthetic stadium reverb, 0.4 s loop crossfade (`tools/audio/make_sounds.py`). Hashes in `licenses/audio_sources.json`.

## 2027.18: shirt number digits

`media/objects/players/donor/ufg_numbers.png` is rendered by `tools/models/shirt_numbers.py` from Ubuntu Bold (`media/fonts/ubuntu/Ubuntu-B.ttf`, already shipped with the game; Ubuntu Font Licence 1.0, `licenses/Ubuntu-font.txt`): the digits 0-9, condensed, with an outline. No other source.
