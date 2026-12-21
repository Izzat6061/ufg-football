# UFG 2026.15.0 — mobile controls, clubs, crowd and notices

This version extends v14; original presentation camera shots and the repaired models are retained.

## Mobile input changes

Touch input is delivered before visual button geometry. Current tick input is used directly; no extra CPU perception delay is added to the touch human controller. At close-control distance, the joystick takes priority over the old-heading ball magnet. Smaller thumb displacement requests finer dribble speed and a sharp cut requests a tighter dribble step, without editing animation clips, skeleton, Root Motion or global acceleration/physics.

Ordinary loft gestures and explicit clearance intent are separate. A held pass selects farther intent; the same charge is not applied again as a maximum-strength kick. Touch pass requested power is reduced when read-only prediction with the existing forces shows overshoot. It does not amplify native PC power, override player skill/body error, change the ball integrator or guarantee a completed pass. The original contact formula has a minimum speed; this version does not rewrite that rule to force arbitrarily soft very-short lofts.

The experimental AI shielding window was removed before final delivery following the user's clarification. No added tackle immunity, enlarged human ball-control radius or general opponent handicap is shipped. Second-player pressing retains the requested containment approach; the overhead icons are geometric transparent images, independent of absent font symbols.

## Other requested changes

- 50 clubs: the donor's 48 unique domestic teams (12 in each of four supplied leagues), plus retained Ajax/PSV. This is the supplied donor roster, not every real-world team. Original eight IDs/player records/transfers/kits remain; all club names/colors/crests are refreshed. Added teams use donor starting names and generic bench names.
- Safe additive SQLite migration. Existing played/pending seasons and Champions draws survive; an untouched undersized league may expand, and the current club pool applies to the next season.
- Spectator shader distributes donor variants evenly across each row, retains the female atlas variant and independent animation phases, and masks shirts for home/away club colors. Two named black fence overlays are removed, not the concrete/seats/stairs or panoramic cameras.
- Five real kick cues, two whistle cues, two crossfaded 27-second crowd loops. Preloaded alternate kick buffers avoid file loading at contact. Sound authors/licenses/transformations and unresolved emblem/art rights are recorded.
- Modified source notices, original license retention, root documentation and APK-packaged licenses/credits. See `MODIFICATIONS.md`, `NOTICE-UFG.md`, `THIRD_PARTY_ASSETS.md`.

## Verification

Run `project/tests/verify_v15.ps1 -Zig <zig.exe>` for SQL season/history preservation, additive clubs, original animation/physics baseline, models/kits, touch vectors/gestures, pitch/crowd/shaders, audio/provenance and native input flags. GPU equivalence tests require Playwright on Node's module path and an available Chromium browser. Production `project/build_verified_apk.ps1` rebuilds both ABIs; `project/tests/verify_apk.ps1` compares the packaged native binaries and new assets with current outputs.

Phone-only checks and their limitations are recorded under `evidence/v15/` when available. The diagnostic `.test` application is separate from the original game and does not modify its saves. This update does not claim stable 60 FPS or exact equivalence to eFootball's proprietary locomotion/animation engine.
