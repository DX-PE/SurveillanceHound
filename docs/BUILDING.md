<!-- SPDX-License-Identifier: CC-BY-4.0 -->
# Building

## Pinned SDK

Use a path without spaces. ESP-IDF's project path cannot contain spaces.

```sh
git clone --branch v6.0.2 --depth 1 --recursive --shallow-submodules https://github.com/espressif/esp-idf.git "$HOME/esp/esp-idf-v6.0.2"
"$HOME/esp/esp-idf-v6.0.2/install.sh" esp32
. "$HOME/esp/esp-idf-v6.0.2/export.sh"
cd /path/to/SurveillanceHound
idf.py build
```

CMake verifies the exact SDK commit `7101770dc6db2667b3c477cc31365dd1acd6db4e`. Its submodule revisions and `tools/tools.json` pin the compiler, controller/PHY libraries, and SDK dependencies. The observed Xtensa compiler is Espressif GCC 15.2.0 (`esp-15.2.0_20251204`). No SDK source is vendored in this repository.

Container alternative (requires Docker):

```sh
docker run --rm -v "$PWD:/project" -w /project espressif/idf:v6.0.2 idf.py build
```

All profiles use separate build and sdkconfig paths. Do not reuse a release sdkconfig for demo:

```sh
idf.py -B build-release -D SDKCONFIG=sdkconfig.release -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/release.defaults' build
idf.py -B build-debug -D SDKCONFIG=sdkconfig.debug -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/debug.defaults' build
idf.py -B build-test -D SDKCONFIG=sdkconfig.test -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/test.defaults' build
idf.py -B build-demo -D SDKCONFIG=sdkconfig.demo -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/demo.defaults' build
```

`debug` and `test` disable the main Wi-Fi IRAM optimization to leave room for instrumentation; release/demo retain it. `test` enables heap poisoning and stack checks; it is not a substitute for the device test checklist. `demo` starts synthetic animation without starting radio capture or writing observation/progress records.

## Generated data

```sh
python3 tools/compile_signatures.py
python3 tools/pack_assets.py
python3 tools/compile_signatures.py --check
python3 tools/pack_assets.py --check
```

The `.yaml` sources deliberately use YAML's JSON subset so the firmware build has no extra Python package dependency. The compiler validates every entry, including disabled rules. Experimental entries cannot be enabled or leak into the production header. `signatures.bin` is an archival artifact; runtime loading from SD is intentionally absent.

## Checks

Follow the [host setup and test guide](testing.md), then:

```sh
python3 tools/check_static.py
ruff check tools tests/host --select F
ruff format --check tools tests/host
find main components tools tests -type f \( -name '*.cpp' -o -name '*.hpp' \) -print0 | xargs -0 clang-format --dry-run --Werror
CC=gcc-13 CXX=g++-13 cmake -S . -B build-analysis -G Ninja -DSNIFFER_HOST=ON -DSNIFFER_SANITIZE=OFF -DCMAKE_CXX_FLAGS=-fanalyzer
cmake --build build-analysis
./build-host/fuzz_mutate 60
```

The analyzer command uses GCC 13 to match host CI on Ubuntu 24.04; install that compiler separately if your host defaults to another version. The sanitizer-enabled host suite in [testing](testing.md) is a separate check.

The SDK's ESP32 NimBLE header unconditionally enables host privacy helpers. In this exact version, compiling only the observer role leaves `ble_sm_alg_encrypt` unresolved; enabling Central with its default GATT client provides the SDK helper. The application only calls passive discovery. Peripheral and broadcaster roles are disabled; the application has no connection or GATT operation calls. `check_static.py` guards these boundaries. Do not claim absence of transmit-capable code inside the vendor SDK.

## Passive-scanner memory budget

Keep reception and storage bounded. The current design uses:

- Four blocks each in NimBLE MSYS-1, MSYS-2 and ACL pools; eight advertising-event and 30 high-priority event buffers. The controller reserves one connection, its minimum. Revisit these settings before adding any connecting role.
- A 16-entry raw queue, 128-identity classifier cache and 32 recent events. The classifier groups nine evidence kinds; exact/prefix forms of the same clue do not supply independent corroboration. `Detection` has a compile-time 80-byte ESP32 budget and is serialized field by field.
- An eight-entry storage queue with small, trivially copyable tagged payloads. Two reserved snapshots cover settings/progress saves and sleep, including in-flight work. A queued snapshot remains immutable; exhausted slots or failed enqueue return failure for the UI to retry.
- A 512-byte SD log stdio buffer and a five-second/ten-record flush-and-fsync policy. Startup history validation runs in bounded batches on the existing storage task. NVS and Eject requests run between batches; radio records are dropped and counted during **SD CHECK**.

Older generated `sdkconfig` files keep their previous values: regenerate or explicitly update them when defaults change. Check current/minimum/largest internal heap, stack watermarks, queue drops and export peaks on the physical board. The current low-heap warning is below **80,000 bytes**; this is distinct from proving the minimum-heap release target throughout a run. See [hardware evidence](HARDWARE.md#acceptance-measurements).

<span id="ignore-list-format-and-backup-memory"></span>
<span id="category-expansion-saves"></span>
<span id="saved-speaker-volume"></span>

## Saved-state compatibility

`components/storage/state_store.cpp` is the shared production NVS writer/loader. CRC-protected generation slots commit a complete state; newer state generations require their companion and appearance parts rather than silently dropping ignores or preferences. Record versions are independent of the overall state envelope:

This branch adds **Companion V4 (1,152 bytes)** for per-dog play records and migrates the public V3 format below. See [test-build validation and rollback](testing.md#pet-play-development-branch). Other rows still describe the current branch.

| Record | Public alpha.2 format | Upgrade behavior |
| --- | --- | --- |
| State envelope | V5 | Migrates legacy whole-state and split-record saves; V5 requires appearance and companion records |
| Settings | V5, 40 bytes | V4 expanded category masks; V5 adds saved volume in the former padding byte. Old sound on/off is retained, with Low when enabled |
| Companion | V3, 1,096 bytes | Frozen V1/V2 readers preserve earlier 16/64-entry ignores, outfit and discoveries; V3 expands to 21 categories |
| Appearance | V3, 12 bytes | Retains theme, scene, speech, panel and inversion; older versions receive 2/5/15-minute idle defaults |
| Pet | 21 category counters | A frozen 19-category reader preserves older XP, meals, needs and counters |

New category bits start enabled for a nonzero detector/alert mask; an explicit all-off mask stays off. Ignores use 64 compact nine-byte entries. The equipped outfit is shared across breeds. Older firmware cannot read the upgraded records: keep a private pre-update backup from the same board before a downgrade.

The `storage_state` host target compiles the same writer/loader with immediate-write and buffered-commit NVS fakes. It checks invalid records, dirty legacy padding, migration and interrupted API writes. It does not simulate flash-page internals or replace physical power-cut testing.

SD ignore backups use two authenticated 624-byte files. They neither replace authoritative NVS on normal boot nor expand live capacity. The worker can retain the newest deferred backup in one of the existing snapshots; no extra unbounded list is created. See [ignore format and recovery](IGNORE_STORAGE.md).

## Development artifacts

```sh
SOURCE_DATE_EPOCH="$(git log -1 --format=%ct)" python3 tools/make_release.py --development --build build --output dist/0.1.0-dev
```

This packages application/bootloader/partition binaries, installation instructions, SHA-256 checksums and a source SPDX inventory, plus linked archive/member hashes and SDK/runtime notices in `BINARY-EVIDENCE.zip`. The inventory identifies the pinned SDK but does not certify its complete transitive license compatibility. Packaging without `--development` remains blocked until `docs/release-acceptance.json` is approved. The command does not push, publish or tag.

For an existing device, distinguish a full installation from an application-only update and safely eject SD before resetting. Follow the generated `INSTALL.md` and [upgrade guide](flash.md#updating-an-existing-hound).
