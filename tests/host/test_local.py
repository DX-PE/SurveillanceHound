# SPDX-License-Identifier: Apache-2.0
import os
from pathlib import Path
import stat
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import run_local


class LocalBuildTests(unittest.TestCase):
    def test_default_ignores_preseeded_cache_and_symlink(self):
        with tempfile.TemporaryDirectory() as parent:
            parent = Path(parent)
            old = parent / f"surveillance-hound-local-{os.getuid()}"
            old.mkdir()
            marker = old / "CMakeCache.txt"
            marker.write_text("CMAKE_PROJECT_INCLUDE_BEFORE:FILEPATH=untrusted.cmake\n")
            alias = parent / "surveillance-hound-local-alias"
            alias.symlink_to(old, target_is_directory=True)
            with patch.object(tempfile, "tempdir", str(parent)):
                with run_local.build_directory() as directory:
                    self.assertNotIn(directory, (old, alias))
                    self.assertEqual(stat.S_IMODE(directory.stat().st_mode), 0o700)
                    self.assertEqual(list(directory.iterdir()), [])
                    with patch.object(run_local.subprocess, "run") as command:
                        with patch.object(run_local, "serve") as serve:
                            run_local.run(directory, 8765)
                            self.assertIn(
                                str(directory), command.call_args_list[0].args[0]
                            )
                            serve.assert_called_once_with(
                                directory / "simulator_worker", 8765
                            )
                    self.assertTrue(directory.is_dir())
                self.assertFalse(directory.exists())
            self.assertTrue(marker.exists())
            self.assertTrue(alias.is_symlink())

    def test_cleanup_on_build_error(self):
        directory = None
        with self.assertRaises(RuntimeError):
            with run_local.build_directory() as directory:
                raise RuntimeError("build failed")
        self.assertFalse(directory.exists())

    def test_trusted_explicit_cache_survives(self):
        with tempfile.TemporaryDirectory() as name:
            cache = Path(name) / "my-build"
            cache.mkdir()
            marker = cache / "CMakeCache.txt"
            marker.write_text("trusted")
            with run_local.build_directory(cache) as selected:
                self.assertEqual(selected, cache)
            self.assertEqual(marker.read_text(), "trusted")
