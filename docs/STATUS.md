<!-- SPDX-License-Identifier: CC-BY-4.0 -->
# Development status

Updated **2026-10-04**. Current prerelease: **v0.1.0-alpha.2**. Full hardware and RF acceptance remain open; see [release notes](releases.md).

This checkout also contains **0.1.0-alpha.2-pet.5**, an unmerged pet-play test build installed on one development Hosyond with saved-state preservation and startup health verified. Pet.5 makes every trick available from the start and keeps Trick School optional, preserving practice and bond. It retains pet.4’s stylus sampling between display tiles and circle-shape preservation. It retains pet.3’s return to the original play screen after an alert is cleared. The Play Yard adds direct petting, belly rubs, drag-to-throw fetch and five gesture tricks to the existing per-dog bond and camera-tree scene. See [hound care](hound-care.md#play-together-test-build) and [test results](testing.md#pet-play-development-branch). They are not included in the public alpha.2 installer. Their visual/reboot acceptance is separate from the five confirmed roadmap features below.

## Current capabilities

The five [selected roadmap features](ROADMAP.md#selected-for-this-iteration)—Scent Book, dog wardrobe, Snooze and Ignore, Follow Scent, and Atmosphere and personality—are hardware validated on the Hosyond 4-inch ESP32, confirmed by the maintainer on 2026-10-04.

[Additional passive signatures](signature-expansion.md) add Axon BLE, selected wearables/glasses, DULT state handling, informational beacons and Wi-Fi beacon Remote ID. The pack has 82 enabled rules / 21 categories plus three disabled candidates. Installed on the attached ESP32 with a successful boot/radio/save smoke check. Controlled product validation remains pending. Saved data has explicit category migration.

Speaker playback now includes the amplifier wake-up delay and a manual Test Sound control. Saved Off / Low / Medium / High volume applies to alerts and test tones. The user confirmed both speaker playback and volume operation on the Hosyond with a Treedix 1 W, 8Ω speaker; maximum loudness, distortion and current remain unmeasured.

## Optional vibration and tooling

Optional [LRA vibration alerts](vibration.md) add independent Off / Alerts + Watch / Watch only settings and a pulse test. Existing saves migrate with vibration disabled. The driver code is included in the October 3 installed firmware; the optional motor and driver hardware have not been validated. Local build/test temporary-directory protections and a public documentation artifact check are also included.

## Implemented and pending

| Area | Implemented | Still to validate |
| --- | --- | --- |
| Hound and display | Six dogs; 39 frames each; care, outfits, compact alerts, landscapes, portrait, themes and saver | Formal readability, touch and accessibility checks across board revisions |
| Detection | 82 rules / 21 categories; bounded confidence, frame-role/OUI guards and Coverage help | Controlled product captures, false positives, capture loss and independent passive RF verification |
| Tag identity | Supported Samsung broadcast identity/state; selected-card Ignore fix; 64 saved ignores | Long-run recognition through ID rotation; AirTag rotation continuity is not implemented |
| Travel Watch | Ten-minute repeated-presence heuristic, progress and red warning; trigger seen on Hosyond | Controlled moving/stationary tests; no GPS or confirmed movement |
| Storage | Incremental SD validation, export feedback, safe eject, internal saves and authenticated ignore backups | Reader-based export/backup file checks, long exports and further SD/card combinations |
| Builds and tests | Pinned ESP-IDF 6.0.2; 20 host suites in this test branch, seeded mutation checks, native/Wasm parity and release build passed | Final release sign-off and the remaining physical/RF gates |
| Audio and vibration | Speaker startup fix, saved volume and manual test; optional LRA alert patterns | Calibrated speaker output/current, distortion, and physical motor/driver operation |
| Memory and power | Bounded queues, diagnostics, memory reductions, manual calibration and audio off by default | 80 KB minimum-heap target, measured power, battery tests and formal eight-hour soak |
| Documentation | Hound-themed Zensical site, browser lab and combined docs/lab workflow | Recheck the built artifact and deployment for each future publication |

The alpha.2 [firmware/host workflow](https://github.com/DX-PE/SurveillanceHound/actions/runs/37159613276) and [documentation workflow](https://github.com/DX-PE/SurveillanceHound/actions/runs/37159613267) both completed successfully. These results cover the published alpha.2 source; later documentation edits require their own publication checks.

## Hardware evidence

- On 2026-10-04, the maintainer confirmed hardware validation of all five features under “Selected for this iteration” in the roadmap.
- Speaker Test Sound and volume selection were confirmed on the connected Hosyond; High was described as quiet.
- The maintainer reports 50 USB cold boots, display/four-corner touch and missing/full/interrupted SD checks tested on the Hosyond.
- Hosyond display colors are correct with inversion off.
- A 32 GB card mounted; a 581-record export, safe eject, remount and restored outfit were reported.
- Earlier overnight readings were about 82 KB free / 72 KB minimum, with increasing SD writes. The minimum-heap acceptance target is still unmet.
- A C3 room test received Samsung FD5A advertisements, but did not isolate a particular physical tag as their source.

<span id="before-an-oss-release"></span>

## Before a stable release

Complete the [release gates](RELEASE.md): retain accurate limitations, complete license/provenance review, record hardware acceptance and assemble verified artifacts. Source availability must not be presented as completed product-accuracy validation. Phone GPS, tag ringing, active probing and the remaining planned detection expansions stay deferred or research-only; see the [roadmap](ROADMAP.md).
