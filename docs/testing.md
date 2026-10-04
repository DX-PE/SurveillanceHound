<!-- SPDX-License-Identifier: CC-BY-4.0 -->
# Host tests and validation

Install the [host dependencies](simulator.md), then run from the repository root:

```sh
cmake -S . -B build-host -G Ninja -DSNIFFER_HOST=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-host
ctest --test-dir build-host --output-on-failure
./build-host/fuzz_mutate 60
./build-host/ui_preview preview.ppm
```

The current suite has 20 host targets covering parsers, signatures, confidence, UI behavior, saved state, migration, storage recovery and local tooling. Native/WebAssembly comparison checks simulator state and rendered frames. See [additional signatures](signature-expansion.md) for detection coverage, [hardware guide](HARDWARE.md#acceptance-measurements) for physical checks, and [release notes](releases.md) for packaged changes. Host success does not establish RF accuracy.

The GitHub firmware workflow builds release, debug, test and demo profiles. The documentation workflow checks the browser lab, installer, public artifacts and generated links. Release downloads include checksums and build metadata.

In a ptrace-based sandbox, LeakSanitizer may require `ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build-host --output-on-failure`; retain leak detection on an ordinary host. Development packaging includes checksums, a source SPDX inventory, linked-archive evidence and retained dependency notices. Final license compatibility review remains a release gate.

The host CI build also enables GCC's `-fanalyzer`. GCC 13 reports false file/memory-leak diagnostics in the existing export and incremental recovery code. For those two source files only, these two diagnostics remain visible warnings rather than fatal errors on GCC 13. Other warnings remain errors; the storage tests track open handles through completion, cancellation and injected I/O failures, and sanitizers remain enabled. Other compiler versions keep the normal warning policy.

For target-board checks, use the [test plan](TEST_PLAN.md) and [device worksheet](device-checklist.md). Record measurements separately from pass/fail conclusions.

## Pet-play development branch

**0.1.0-alpha.2-pet.4** is an unmerged test build for one development Hosyond, not a public installer release. See [Play together](hound-care.md#play-together-test-build) for the Play Yard, gestures, fetch, bond and camera-tree controls. The local emulator’s **Preview tree pee** button starts the scene immediately; **Preview all tricks** unlocks the temporary session’s tricks for both gesture and button use.

The 20 host targets and 635 native/WebAssembly state/frame comparisons passed for pet.4, including pointer-driven gestures in both orientations. Browser input tests cover coordinate scaling, bounded pending moves, lost capture, tab/focus changes and cancellation outside the display. Address/undefined-behavior checks passed with LeakSanitizer disabled in the sandbox.

The pet.4 application was written and hash-verified on the development Hosyond with no SD card on 2026-10-04. A fresh private full-flash backup was retained; partition, saved-state and PHY bytes matched their pre-flash readback. The 45-second startup check showed Wi-Fi/BLE reception, about 88 KB free heap / 81 KB minimum / 77,824 bytes in the largest block, and no reported radio/save errors, panic or watchdog. Between the five- and 35-second health readings, touch was polled 1,972 times (about 66 polls/second), with a maximum gap of 23 ms and no buffer overflow. These startup readings do not establish sustained stylus performance on every screen. Receive drops were nonzero; this does not establish a soak or low-loss performance.

Pet.4 addresses sparse stylus traces by collecting touch readings between display tiles and replaying them before the next redraw. A fixed-size trace removes small bends when full while retaining its starting point, rather than repeatedly discarding older circle arcs. The host regression covers 600 ms, one-second and three-second circles in both directions and orientations, 330 ms delivery batches, a missed reading, bounded queue overflow and release timing. Physical stylus recognition still needs confirmation after installation; also recheck menu taps, calibration targets and wake-only first contact.

Before merge, check all six dogs and outfits in landscape/portrait, head/body strokes and belly rubs, all five gestures and their button alternatives, and drag/release fetch. Confirm a touch that begins outside the ball cannot accidentally become a throw. Check release outside the field, muted/ignored versus enabled alerts during a drag, quiet-tree timing/cancellation, reduced animation, and wake-only first contact after the screen saver. Clear a card by tapping, Ignore, Snooze and review Back; also let one expire. Each should restore the original play screen and mode without completing the interrupted activity. A second active alert must remain visible, and deliberate navigation must cancel the return. Reboot after gaining bond and unlocking a trick to confirm per-dog persistence. Manual play remains available while sniffing is paused; the automatic tree scene must remain disabled then.

Host coverage includes interrupted Companion V3→V4 migrations, legacy save preservation, preview isolation, reward cooldowns, cancellation, idle behavior and bounded rendering. Gesture tests cover both circle directions, noisy/long/expired traces, locked tricks, changes of dog/orientation, and alert interruption without rewards. Return-navigation tests cover expiry, dismissal, Ignore, Snooze, review Back, consecutive alerts, multiple Travel Watch warnings, both orientations, mode/pose preservation, explicit navigation, idle deadlines and dog/demo changes. The tree preview must restart without a time jump or real observation/progress changes. Pet.2 through pet.4 add no saved-state format change over pet.1; its touch trace uses at most 144 bytes and keeps no gesture history on SD or internal flash.

Keep the development board’s private pre-test full-flash backup. Older firmware cannot read Companion V4; rollback requires the same board’s matching backup and discards later progress. Do not apply one board’s backup to another. Visual and reboot acceptance of this experiment remain separate from the maintainer’s confirmation of the five existing roadmap features. Merge and publication remain pending those checks.
