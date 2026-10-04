<!-- SPDX-License-Identifier: CC-BY-4.0 -->
# SD card, exports and saved state

**Settings → Data → Export history** (also available under Tools) streams validated stored events from the SD card, retaining repeated updates, with a 4,096-file safety bound. It rekeys session IDs and observation identifiers and writes a checksum manifest only for a completed export. The button shows **EXPORTING...**, then **COMPLETE: N RECORDS**, or a visible error. Repeated taps are ignored while the export is pending. Demo reports that no files were saved.

If the storage queue is temporarily busy, settings/progress saves retry with the latest state after one second. **SAVE WAITING / RETRYING** clears when a save is accepted into the queue; that is not a separate confirmation of NVS durability.

**Settings → Data → Eject SD** shows **EJECTING...**, then **SAFE TO REMOVE** (and **SD SAFE** in the top bar) after the worker flushes, syncs and closes the log. A close failure shows **FAILED / POWER OFF**; a busy queue shows **BUSY / TAP TO RETRY**. Safe removal confirms the card is no longer being accessed, not that all earlier writes succeeded. Power off before reinserting; cards mount at startup. Diagnostics page 3 shows **NVS SAVES** and **NVS ERRORS** for completed progress/settings saves in this boot; queue acceptance alone is not proof of a saved state.

For an aggregated historical export, safely eject the card in Settings, connect it to a computer reader, and run:

```sh
python3 tools/export_logs.py /media/CARD/SURVSNIFF/LOGS ./community-export
python3 tools/validate_export.py ./community-export
```

Nothing is uploaded. Raw MACs, SSIDs, payloads and Remote ID serials/coordinates are excluded from sanitized exports. The device collects no GPS location. See [privacy](PRIVACY.md) and [export format](COMMUNITY_EXPORT.md).

## Internal saved state

Settings, hound progress, calibration, recent meals, ignored identities, Scent Book, outfit and appearance live in internal NVS; no card is required. A full browser installation erases them. An application-only update using the matching partition layout migrates supported older saves; see [updating an existing Hound](flash.md#updating-an-existing-hound).

This test build adds per-dog bond/training and a tree preference in Companion V4. It migrates the released V3 record while keeping existing ignores, discoveries and outfit. These play features use internal storage and need no SD card. See [play and rollback limits](hound-care.md#play-together-test-build).

The public alpha.2 release uses a V5 state envelope, Settings V5, Companion V3 and Appearance V3. Their independent versions should not be confused with one another. CRC-protected generation slots preserve a complete saved state; incomplete/corrupt generations cannot silently discard ignores or preferences. Legacy 16-entry ignore lists expand to 64 entries, and earlier 19-category statistics migrate to 21 categories. Old appearance records receive the 2/5/15-minute idle defaults while retaining existing choices. Sound On/Off is preserved, with Low volume when enabled. The [build guide](BUILDING.md#saved-state-compatibility) describes the formats.

Older firmware cannot read the upgraded records. Retain a private pre-update backup from the same board before downgrading. Simulator state is temporary and is not persisted.

See [ignore backups](IGNORE_STORAGE.md) for the separate authenticated recovery copy and its limits.
