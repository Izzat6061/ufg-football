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
| `ronaldo.ufgp`, `donor_ronaldo_*`, `media/reveal/ronaldo.ufgr/.ufgt` (2027.21) | "cr7 3d free no money 3d model #free + animation" — Ltti....................Ttg | CC BY 4.0 (attribution required) | https://sketchfab.com/3d-models/cr7-3d-free-no-money-3d-model-free-animation-278ccae8f1ac42ce8f97b7cc88e45249 | `5873da65c69b2ce3dcc292c5711d0738f494d2b5262335156240fbf0996adf19` |

Changes: decimated meshes, man_player got knitted socks on the shins (generated texture), the football_player atlas split into skin and kit parts, kits are recoloured to the team colours at run time. 2027.21 (`tools/models/prepare_cr7.py`, `debrand.py`): the cr7 model replaces the previous Ronaldo body; Neymar and Ronaldo are re-imported keeping their own body shape; their kit prints (club crests, sponsors, kit makers) are replaced by neutral fabric with the source fold shading and the boot logos/lettering are painted out, so no third-party marks are shipped - the game dresses the kit in the club's design. CC BY 4.0 does not cover a real person's likeness: the Neymar and Ronaldo models depict real players, and the right to use their likeness is not granted by the model licences. No endorsement by the authors is implied.

Ball: "SoccerBall" (Sports Balls Set) — HighPSI Studios, CC0 1.0, user-supplied pack `soccer-ball-free-game-ready-pbr-3-lods.zip` (SHA-256 `e1dc9278c91065728cee7d47c240c79f0f4f38724ecec903523e1b954e6e729b`). Converted by `tools/models/ball_to_ase.py` to `media/objects/balls/hps.ase` + `ball_hps.jpg` (LOD0, axes changed, drawn 15 % larger, base colour × AO). `generic.object` points to it; the old `generic.ase`/`ball.jpg` stay in the package unused.

Whistle: `whistle2.wav`, `whistle3.wav` are synthesized by `tools/audio/make_sounds.py` (no recording, no third-party rights); they replace the BigSoundBank-derived whistles. No GitHub repository with a clear licence and a usable recording was found (candidates had no licence, broken files or Git LFS pointers only).
Trailer music: `media/trailer/trailer_film.m4a` is composed and synthesized by `tools/audio/make_trailer_music.py` (no recording, no samples, no third-party rights), and so is the call of the stand, `media/sounds/stand_call.wav` (`tools/audio/make_stand_call.py`). `media/trailer/ufg_trailer.mp4` is the game itself, shot by `tools/film` with the assets listed here.

Crowd: `crowd01.wav`, `crowd02.wav` are still derived from Gregor Quendel's CC BY 4.0 recordings (section "Stadium crowd" above); 2027.16 changes: four detuned/time-shifted layers mixed, EQ, synthetic stadium reverb, 0.4 s loop crossfade (`tools/audio/make_sounds.py`). Hashes in `licenses/audio_sources.json`.

## 2027.18: shirt number digits

`media/objects/players/donor/ufg_numbers.png` is rendered by `tools/models/shirt_numbers.py` from Ubuntu Bold (`media/fonts/ubuntu/Ubuntu-B.ttf`, already shipped with the game; Ubuntu Font Licence 1.0, `licenses/Ubuntu-font.txt`): the digits 0-9, condensed, with an outline. No other source.

## 2027.15-2027.26: motion capture (CMU)

Kicks, get-ups, turns, goal celebrations and (2027.26) the goalkeeper's one-handed throw (`animations/pass|highpass/idle/special/ufg_cmu_gk_throw_*.anim`, CMU clip 33_01) are retargeted from the CMU Graphics Lab Motion Capture Database (BVH conversion by Bruce Hahne), free for research and commercial use without restrictions. Clip list, SHA-256 and cut times: `docs/animation_sources.csv`, `tools/mocap/cmu_selection.csv`, `tools/mocap/CMU_NOTICE.md`.

The feints of the match (2027.58, `animations/special/ufg_feint_*.anim`) use the running clips of the same
database; what the feet do round the ball is keyed in this project (`tools/mocap/feints.py`).

The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217.

## 2027.28: real referee whistle and stadium crowd

- `media/sounds/whistle2.wav`, `whistle3.wav`: "218318_splicesound_referee-whistle-blow-gymnasium.wav" by splicesound (Freesound #218318), CC0 1.0, via Wikimedia Commons (https://commons.wikimedia.org/wiki/File:218318_splicesound_referee-whistle-blow-gymnasium.wav). Resampled, trimmed, long whistle looped (`tools/audio/whistle_from_recording.py`). Replaces the synthesized whistles of 2027.16.
- `media/sounds/crowd01.wav`, `crowd02.wav`: "WWS FootballAustriavs.Sweden.ogg" by Work With Sounds / Torsten Nilsson, CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/), via Wikimedia Commons (https://commons.wikimedia.org/wiki/File:WWS_FootballAustriavs.Sweden.ogg). Excerpts looped and mixed over the earlier Gregor Quendel CC BY 4.0 loops (`tools/audio/crowd_from_recording.py`). Hashes in `licenses/audio_sources.json`. No endorsement by the authors implied.

## 2027.35: Profi University stadium advertising

`media/textures/adboards/profi/profi_logo.png` is the Profi University mark cut out (by colour, shape and proportions unchanged) of the original logo image supplied by the project owner for the in-game sponsor campaign (source image SHA-256 7082694fea5644abdb60c9da0b4823c7f199ba973bd978178c92a8deca5b2107). `ad_profi_dark.png` / `ad_profi_orange.png` (LED pages 8 and 9 of `led/ad_led_atlas.png`) are built from it by `tools/graphics/profi_ads.py` with the wordmark "Profi University" set in Ubuntu Bold (Ubuntu Font Licence 1.0). The mark and name belong to Profi University and are used at the owner's request; they are not covered by the game's licences and are not for reuse outside this game.

## 2027.39: transfer-market walk-outs

The transfer-market walk-outs use CMU 09_12 (CMU Graphics Lab Motion Capture Database, free for
commercial use; see `tools/mocap/CMU_NOTICE.md`). The owner's warm-up, goal-celebration and referee
takes tried in 2027.39 were removed again in 2027.40 at the owner's request: the referee's card
clip (`media/animations/special/000_showcard.anim`) is the original League Soccer / Google
Research Football animation again, the goal celebrations are the earlier CMU clips.

## 2027.46: squad bodies (Marcus, Luka, Amir)

`media/objects/players/donor/squad_{marcus,luka,amir}.ufgp` and `donor_squad_*` are the three
player models supplied by the project owner ("Distinct3_Players_Android_CPP.zip", SHA-256
764ecefbd17d2320cb122e8befa519358b896f3e47ca1edb4fe7064798ff476f; GLBs: Marcus
c9eb52f4b6ffc3c3b54465ca8739bfa73f14b75e36e886e3d23319055b41c233, Luka
076ae36d039e49fc21ac79b52a88d247ebe082048e17940dfd1bb02b05f1b201, Amir
06f8b94bc9371b1641b86caa00ea13a49d2115b13e713757e2a5d7eecab1786e). They replace the owner's
first set of four ("Squad_4Players_3D", never released). They are MakeHuman / MPFB characters
exported from Blender (the skin texture carries the "©MakeHuman.org" mark; MakeHuman states that
models exported from it, with its bundled assets, are CC0). Converted by
`tools/models/prepare_squad.py` (shape keys and mouth/cornea/eyelash parts removed, skin hidden
under the clothes removed, skin tone, hair and eyebrow colours baked from the owner's renders,
club-kit fabric, socks, simplified with meshoptimizer/gltfpack, MIT), the game's football boots
(`transplant_boots.py`, from the existing football_player boots) and the usual donor pipeline.
The archive's skin normal map (`Aksel_Skin_NRM_2K.png`) and skin shader (`mobile_skin_sss.glsl`)
are not used. The models replace the generic bodies football_player / man_player for players
without their own model and for the officials; man_player (`generic_mp`) and the menu body
`hammaga` were removed. 2027.58: the grey iris of the shared eye texture is coloured
(`tools/models/eye_colour.py`).

## 2027.51 national-team crests (Кубок Наций UFG)

Each crest in `databases/default/images_teams/nations/<code>.png` is an original UFG shield (gold rim, gloss, code ribbon; drawn by `tools/nations/crest.py`) around a national flag. The flags are the SVG files below from Wikimedia Commons; every file page states **Public domain** (checked through the Commons API on 21 December 2026). They were rasterised unchanged (Chromium) and cropped to the shield. No football-federation logo, emblem or trademark is used, and no endorsement by any federation or by FIFA/UEFA is implied. The competition name «Кубок Наций UFG» and its mark `images_competitions/ufg_nations.png` (cup over a globe, `tools/nations/cuplogo.py`) are original to this project.

| Code | Commons page | Licence | Source SVG SHA-256 | Crest PNG SHA-256 |
|---|---|---|---|---|
| ARG | https://commons.wikimedia.org/wiki/File:Flag_of_Argentina.svg | Public domain | dafb5bc6543c59249be9c7dec2298eaeaa1fe7805a62754990315cc6db93b2f3 | 0181b0e56fb7e23c0db8e8283dc0e7656186127c9103413277ef0d6642591c38 |
| BRA | https://commons.wikimedia.org/wiki/File:Flag_of_Brazil.svg | Public domain | 041479c6a955990d32c8e45b7283afcd62eacc3592eba9bbf0162299ad77ff01 | f1733d3ca4266dea0de23dbc0c45cfe6a035405805771aadf907fce88f5ba3b6 |
| ENG | https://commons.wikimedia.org/wiki/File:Flag_of_England.svg | Public domain | 65b8a91bf3659f95805d51dc2874b71d41a219a747b80b9858a8bd2466db6c6b | 6642c4c1aa8dfda7cf8bf383d26c00ef7b5d7d3305c4a0611c9a215f8af6f5da |
| FRA | https://commons.wikimedia.org/wiki/File:Flag_of_France.svg | Public domain | e949902c7677422d88137d385b9edbe91323470c7933824cc968aca3965fc37c | 8d53eea4034fb5ac6b379c7d1f13c61a8bde458d7edd476e81860665beb59772 |
| GER | https://commons.wikimedia.org/wiki/File:Flag_of_Germany.svg | Public domain | 44a4580e94ae11037b8983e43e37a220e72f884217dba5b33a94309db2dcd88b | 17cd4b69befb9ec366b685eac486d19813a5402aab1e83d39e33419b891a33e4 |
| IRN | https://commons.wikimedia.org/wiki/File:Flag_of_Iran.svg | Public domain | c1d6eb64f7060fb362ad8efd0205cdd37c7443fa1f009b9882feede56022009c | a650df186159e1bbaf7167f9f4edcd26a012b94ff10bc61bdd2791155d3fcd3d |
| ITA | https://commons.wikimedia.org/wiki/File:Flag_of_Italy.svg | Public domain | c939e50605c5a08df1aaf19818f74d2919a9d3c3b7aa7cd90520b8bfc9c5dddc | 9ac9c3e30667a148d49752cc6d471d5876279cfdf6fa4fa1ab536c4e8ad13323 |
| JPN | https://commons.wikimedia.org/wiki/File:Flag_of_Japan.svg | Public domain | 35e785339e19d1ec1987cb9c3d8e66fc97f29a287db0b0b590b8dfdd96d4766b | edcdae13f03330f897869fbe4d22995dde47a75724ad575a8c7bdf48f025a1e9 |
| KAZ | https://commons.wikimedia.org/wiki/File:Flag_of_Kazakhstan.svg | Public domain | bcf331e5a92785976aabe77aeac25de912e97d4e20557c521359e1033d1450af | fa1df13a737b84e5c3c7003a9677b686a161f0b4110aa43a2450416576cc995d |
| MAR | https://commons.wikimedia.org/wiki/File:Flag_of_Morocco.svg | Public domain | 576f97976dfd505c002d39b34eeef0f95f29e6396e26870b0a3887d7bb8e42b4 | 43d20b24dc4d3807c067bb55bdd933205b2dc64ec2b25620199d42d458d44f3d |
| POR | https://commons.wikimedia.org/wiki/File:Flag_of_Portugal.svg | Public domain | 20ddeda8a3c2960f6d8d7cf88cec827aad537143431a0828e789f55d0cd923ce | 4f705cc5a4655e0dc43a9d6515def8077318cbeb6829db5029389c0e3734d6cf |
| KSA | https://commons.wikimedia.org/wiki/File:Flag_of_Saudi_Arabia.svg | Public domain | b0b36326e3e5b74624ee8b5de8273ea00f7bbe9b5ba0da6250cbe7b3c637505e | 57af3db11759b3b75eba95bcba14f6acfba1fc3ca82bf2ffc8fbf26c348a74a4 |
| KOR | https://commons.wikimedia.org/wiki/File:Flag_of_South_Korea.svg | Public domain | d8ec2a77a317c28617cbd5e7114c3ec9697120670e343ede5ee5bd0b1b4cd110 | 238beee98b6c50701924564c85173fd066e66587b8d05ca0a780c0b4af17b164 |
| ESP | https://commons.wikimedia.org/wiki/File:Flag_of_Spain.svg | Public domain | af0b860424a9bd6af63dce070d7f7cb4c7b490c6269fc1cd4f35c45679a20500 | 3ba9055bafab90107cbbeed882e9cd2684c53e2bdf031891d7e8c79bf11bf89d |
| UZB | https://commons.wikimedia.org/wiki/File:Flag_of_Uzbekistan.svg | Public domain | 0d3896a8497bbc77320977236f689e563454f58c2757ed020a82f6ed33989994 | 2336d44e73f21a001eaeb5415be47ff550aab4b494337c9ca0c0183d3176bba3 |
| NED | https://commons.wikimedia.org/wiki/File:Flag_of_the_Netherlands.svg | Public domain | 9c2a624a9ca5a82940d8902a7b818230d7bc2efde991837d6f78bc78c1b27110 | 519e2b56ccd7f01835b0d0876e6b5ce15acc1f7ae052cefa72b73be20dadf4f0 |

## 2027.52: referee whistle variants and the nations-cup emblem

- `media/sounds/whistle_go.wav` (start "pip"), `whistle_half.wav` (two blasts), `whistle_full.wav` (three blasts) are cut and re-assembled by `tools/audio/make_whistles.py` from `whistle2.wav` / `whistle3.wav`, i.e. from "Referee whistle blow (gymnasium)" by splicesound (Freesound #218318), CC0 1.0 (see the 2027.28 entry). Hashes in `licenses/audio_sources.json`.
- `databases/default/images_competitions/ufg_nations.png`, the emblem of «Кубок Наций UFG» (gold cup over a globe, "UFG" ribbon), is the image supplied by the project owner (source PNG SHA-256 5feb53c17d3e2d395fe7101de5a5ede098d5194507f48437ee9dd8893822d0f5), cut out of its background and scaled by `tools/nations/emblem_cut.py`. It replaces the generated cup logo of 2027.51.

## 2027.55: supporters, flags, menu typefaces and pictures

- Supporters (`media/objects/crowd/fan_{amir,luka,marcus}.*`, `crowd_donor_*.png`, `crowd_vat_*.png` and the
  people of `media/textures/stadium/crowd01.png`) are derived by `tools/crowd/make_supporters.py` from the three
  MakeHuman / MPFB characters described under 2027.46 (exports of MakeHuman with its bundled assets are CC0):
  new clothes, new poses keyed in the project. Two further people of the picture come from the previous
  `crowd01.png` of the donor project. The previous 3D supporter was removed.
- `databases/default/images_teams/nations/flags/<code>.png` are the national flags of `tools/nations/flags/*.svg`
  (public domain, see the 2027.51 section), drawn whole for the supporters' flags.
- `media/fonts/ufg/UFGDisplay-Italic.ttf`, `UFGText-Medium.ttf`, `UFGText-Bold.ttf`: Sofia Sans Extra Condensed and
  Sofia Sans Semi Condensed, Copyright The Sofia Sans Project Authors, SIL Open Font License 1.1
  (`media/fonts/ufg/OFL.txt`; https://github.com/google/fonts). Changed by `tools/graphics/menu_fonts.py`: one weight,
  Latin and Cyrillic only, Russian letter forms by default, renamed as the licence asks.
- `media/ui/menu_*.jpg` are pictures taken in the game itself; `media/ui/logo.png` is the owner's UFG word mark.
- The two-handed throw-in clips (`ufg_throwin_*.anim`) are keyed in the project (`tools/mocap/throw_in.py`).
