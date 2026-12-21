# UFG Football Android — notices

This distribution contains modified Google Research Football / Gameplay Football / League Soccer engine code. Existing source notices include:

Copyright 2019 Google LLC & Bastiaan Konings.

The applicable engine source is supplied under Apache License 2.0. The original license is retained at `upstream/League-Soccer-master/LICENSE` and copied, unchanged, into APK assets as `licenses/Apache-2.0.txt`. Original contributor notices and upstream credits are retained. UFG-specific modifications through 2026.20.0 are described in `MODIFICATIONS.md`; file-level notices identify modified inherited source.

V20 adds saved-tournament direct resume, a donor menu playlist, immediate callback-side crowd-loop muting on exit, and reversible display-only break poses. Full descriptions are in MODIFICATIONS.md. Donor music recordings are not covered by the engine's Apache license; their separate rights are unverified (THIRD_PARTY_ASSETS.md).

Android Frame Pacing / Swappy 2.1.3: Copyright 2018 The Android Open Source Project; Apache License 2.0. Original Google Maven headers and ARM static libraries are unmodified. Provenance and archive SHA-256 are in `deps/swappy-2.1.3/README-UFG.md`; license text is shipped as `licenses/Swappy-Apache-2.0.txt`. The UFG integration wrapper is modified/new project code, not an upstream Swappy modification.

This modified Android distribution is not endorsed by Google, the original contributors, KONAMI, EA, any club, player, model author or sound author. Apache-2.0 does not grant rights to their trademarks or separately supplied art. This notice does not replace any upstream license or assign a blanket license to all game assets.

Third-party audio credits, links, licenses and transformations: `THIRD_PARTY_ASSETS.md`, `licenses/audio_sources.json`, `licenses/CC-BY-4.0.txt`, `licenses/CC0-1.0.txt`. Club crest provenance: `media/donor/clubs.json`; rights unresolved, not represented as open-licensed. Donor/player assets: `CROWD_ASSET_NOTICE.md` and existing model provenance records; user-provided files are not automatically Apache-licensed.

Unmodified bundled dependency licenses remain with their source directories, including SDL2/SDL2_image/SDL2_ttf/SDL2_gfx (zlib-style), FreeType, stb image, Boost (Boost Software License 1.0), and shipped font licenses. SQLite core carries its public-domain dedication; the supplied sqlite-amalgamation wrapper also includes a BSD-style `deps/sqlite3/LICENSE`, which is preserved. The Android runtime receives copies of the relevant license texts under `licenses/`; font notices also remain beside the fonts.

Redistribution checklist: preserve original LICENSE/NOTICE/copyrights, these modification notices and asset credits; include applicable license texts; obtain or replace assets whose redistribution rights are not established. This is an implementation record, not a legal opinion or assurance of complete rights clearance.


20.10 changes (2026-10-18): input continuity, camera/visual scale, constrained animation retarget and renderer work reduction are modified UFG code. Existing source, asset and dependency attributions remain in force. Original native gameplay/physics boundaries and source hashes are verified separately; see evidence/v20_10 and REPAIR_2026_20_10_UZ.md.


20.11 modifications (2026-10-18): market UI, factual catalogue and versioned SQL migrations are UFG changes. Existing software and asset attributions remain. Official FC26 ratings are separated from missing/unrated and custom UFG attributes. User crest exterior was removed with imagegen at explicit user request; original retained. See REPAIR_2026_20_11_UZ.md.


20.12 (2026-10-18): visual rig/UI/catalogue policy repairs are UFG modifications. No new character geometry or audio commentary system is imported. Existing source, asset attributions and licences remain. Deleted portrait hashes reference the previous delivered 20.11 archive; current runtime assets and sources follow the user-selected twelve-club policy.


20.13 (2026-10-18): user-supplied Fara, Abdujabborov and Israilov models/portraits/embedded clips are integrated as UFG media players. Built-in image_gen provides adapted portraits and Unwanted Boys kit artwork, with recorded prompts. All prior licences and attributions remain applicable. Source GLBs are retained for reproduction and excluded from runtime APK assets.


20.14 (2026-10-21): source GLBs/portraits and all earlier attributions retained. Full 52-joint source motion is rendered in the new card stage and three personal on-pitch celebrations; legacy default models retain their original rig. Solo practice is separate from the match simulation. No new portrait downloads or AI images in this update. Final device test unavailable; see evidence/v20_14/PHONE_LIMITATION.txt.


20.15 (2026-10-21): bounded mobile pressure/long-shot gameplay changes; all original third-party copyright/licence notices and user assets retained. No new external media, portraits or AI images. Native ball gravity/drag/friction/Magnus code is unchanged. Host flight samples are not live-match goal-rate or phone-performance claims.
