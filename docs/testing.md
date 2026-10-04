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

`codex/pet-play` / `0.1.0-alpha.2-pet.1` is an unmerged test build for one development Hosyond. It is not a public installer release.

- Open **PLAY** in the home dog-name bar, or **Settings → Hound → Play together**. The remaining name area still opens outfits; **BOOK** still opens the Scent Book.
- **Fetch:** tap the field to throw. The selected dog runs to the ball and brings it back. Every fourth fetch, the dog keeps it for a moment. A completed round increases the fetch total. Back, a permitted alert, or a following warning cancels the round without a reward.
- **Trick school:** start with Sit. Three completed practices unlock Shake, then Spin, Roll Over, and Play Dead. Five practices mark a trick mastered; it can still be replayed. Progress belongs to the selected breed.
- **Bond:** petting adds 2 (at most once per 30 seconds); completed fetch/trick play adds 8/6 plus 5 mood (at most once per 15 seconds). Practice and fetch totals still count during that reward cooldown. Bond never decays. At 50/150/350/700 the relationship becomes Buddies/Good Pals/Best Buddies/Inseparable, with hearts and warmer petting replies. Play never changes fullness, meals, detector XP or scent counts.
- **Camera tree:** after 90 seconds without touch, a permitted alert or an earned meal, an awake, sniffing hound may walk to a tree made of seven CCTV cameras, lift a leg and pee on it. It repeats at most once per ten minutes. Toggle it in Play together. Touch and alerts interrupt it; it neither wakes nor postpones the screen saver. Reduced animation keeps the dog and stream still during the gag.

Check landscape and portrait, your chosen dog/outfit, muted/ignored versus enabled alerts during play, and a reboot after gaining bond or learning a trick. Pausing sniffing still allows manual play, but disables the automatic camera-tree scene. On the emulator, **Preview all tricks** changes only that temporary session. **Preview tree pee**, directly beneath the display, immediately starts or restarts the tree animation, bypassing the quiet timer and cooldown without advancing time. It wakes the display, resumes demo sniffing, enables the tree scene and clears active demo alerts while retaining the selected dog, outfit and progress. The device's automatic timing is unchanged.

The save migration preserves the released companion's scents, ignores and outfit, and adds empty play records. Bond, practice counts and the tree preference use internal flash; an SD card is not required. Host checks cover interrupted migrations and saves, preview isolation, cancellation, screen idling and bounded rendering for all six dogs and both orientations.

Before installing on the development board, keep a private full-flash backup. The old firmware cannot read the new companion format: rollback requires that board's matching pre-test backup, and discards progress made after the backup. Do not apply one board's backup to another. Hardware acceptance is pending the development board's visual and reboot checks; do not merge or publish this experiment until those checks pass.
