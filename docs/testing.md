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

<span id="pet-play-development-branch"></span>

## Play validation

Alpha.3 includes Play Yard, gestures, fetch, per-dog bond and the camera-tree controls. [Trick School is optional](hound-care.md#play-together); gestures and buttons work without practice. The emulator’s **Preview tree pee** starts the scene immediately; **Preview mastery** changes only the temporary session’s practice counters.

Alpha.3 passed 20 host targets, a 60-second seeded mutation run with over 3.1 million inputs, and 635 native/WebAssembly state/frame comparisons. Tests cover fresh-dog gestures/buttons, practice in any order, reward cooldowns, bounded input, both orientations, alert interruption/return, idle behavior and saved-state migration. Browser pointer tests cover coordinate scaling, bounded pending moves, lost capture, tab/focus changes and release outside the display. Address/undefined-behavior checks passed with LeakSanitizer disabled in the sandbox.

That feature build was installed and hash-verified on a development Hosyond without SD on 2026-10-04. A private full-flash backup was retained and partition, saved-state and PHY bytes were verified unchanged. The 45-second startup check received Wi-Fi/BLE with about 88 KB free heap / 81 KB minimum, no reported radio/save errors, panic, watchdog or touch-buffer overflow. Touch polling averaged about 66/second with a 22 ms maximum observed gap. Receive drops were nonzero; this is not a soak or capture-loss measurement. The maintainer confirmed physical circle recognition before the training requirement was removed. Browser testing confirmed Spin with Sit/Shake practice still at zero. Broader hardware play acceptance remains open.

Before stable release, check all dogs/outfits in both orientations, gestures and buttons, fetch cancellation, muted/ignored versus enabled alerts, quiet-tree timing, reduced animation and wake-only first contact. Alert dismissal, Ignore, Snooze, review Back and automatic expiry should restore the original play screen/mode without completing interrupted play. Explicit navigation must cancel the return. Reboot after gaining bond and practicing in any order to confirm persistence. Paused sniffing allows manual play but disables the automatic tree scene.

Companion V4 migration preserves existing ignores, discoveries and outfit. Keep the same board’s private pre-update backup: older releases cannot read V4, and older test builds with prerequisite checks reject out-of-order practice. Restoring a backup loses later progress. No gesture history is saved to SD or internal flash.
