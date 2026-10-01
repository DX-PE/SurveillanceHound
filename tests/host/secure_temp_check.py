# SPDX-License-Identifier: Apache-2.0
"""Exercise host storage tests with attacker-preseeded former temporary names."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile


def seed_and_exec(binary, prefix, leaf):
    parent = Path(os.environ["TMPDIR"])
    victim = parent / "victim"
    victim.write_text("must remain unchanged")
    old = parent / f"{prefix}{os.getpid()}"
    old.mkdir()
    (old / leaf).symlink_to(victim)
    os.execv(binary, [binary])


if __name__ == "__main__":
    if sys.argv[1] == "--child":
        seed_and_exec(*sys.argv[2:])
    else:
        for binary, prefix, leaf in zip(
            sys.argv[1:],
            ("hound-recovery-test-", "hound-ignore-test-"),
            ("history.JSONL", "board-0.BIN"),
            strict=True,
        ):
            with tempfile.TemporaryDirectory() as name:
                parent = Path(name)
                subprocess.run(
                    [sys.executable, __file__, "--child", binary, prefix, leaf],
                    env={**os.environ, "TMPDIR": name},
                    check=True,
                )
                assert (parent / "victim").read_text() == "must remain unchanged"
                leftovers = list(parent.glob(prefix + "*"))
                assert len(leftovers) == 1 and (leftovers[0] / leaf).is_symlink()
        print(
            "Preseeded temporary paths left untouched; legitimate storage tests passed."
        )
