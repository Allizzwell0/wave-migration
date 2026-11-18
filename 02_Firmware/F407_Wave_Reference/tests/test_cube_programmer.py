"""Hardware-free regression checks for programming and backup failure handling."""
import contextlib
import importlib.util
import io
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location(
    "cube_programmer", Path(__file__).resolve().parents[1] / "host/cube_programmer.py")
cube = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cube)


class ProgrammerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.folder = Path(self.temp.name) / "firmware with spaces"
        self.folder.mkdir()
        self.image = self.folder / "wave.hex"
        self.image.write_text(":00000001FF\n", encoding="ascii")
        self.cli = str(self.folder / "STM32_Programmer_CLI.exe")
        self.backups = self.folder / "backups"

    def invoke(self, *args):
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            return cube.main(list(args))

    def test_hex_path_with_spaces_verify_then_reset(self):
        with patch.object(cube, "find_cli", return_value=self.cli), patch.object(cube.subprocess, "run") as run:
            self.assertEqual(0, self.invoke("flash", "--file", str(self.image), "--serial", "ABC123"))
        command = run.call_args.args[0]
        self.assertEqual(command[0], self.cli)
        self.assertEqual(command[-4:], ["-w", str(self.image), "-v", "-rst"])
        self.assertIn("mode=NORMAL", command)
        self.assertIn("reset=SWrst", command)
        self.assertIn("sn=ABC123", command)
        self.assertNotIn("shell", run.call_args.kwargs)
        for forbidden in ("-e", "-rdu", "-ob", "-skiperase"):
            self.assertNotIn(forbidden, command)

    def test_bin_has_base_address_and_under_reset(self):
        binary = self.image.with_suffix(".bin")
        binary.write_bytes(b"firmware fixture")
        with patch.object(cube, "find_cli", return_value=self.cli), patch.object(cube.subprocess, "run") as run:
            self.assertEqual(0, self.invoke("flash", "--file", str(binary), "--mode", "UR", "--frequency", "400"))
        command = run.call_args.args[0]
        self.assertEqual(command[-5:], ["-w", str(binary), "0x08000000", "-v", "-rst"])
        self.assertIn("reset=HWrst", command)
        self.assertIn("freq=400", command)

    def test_dry_run_needs_no_installation_or_device_and_creates_no_backup(self):
        with patch.object(cube, "find_cli", side_effect=AssertionError("lookup")), patch.object(cube.subprocess, "run") as run:
            self.assertEqual(0, self.invoke("flash", "--file", str(self.image), "--dry-run"))
            self.assertEqual(0, self.invoke("backup", "--backup-dir", str(self.backups), "--dry-run"))
        run.assert_not_called()
        self.assertFalse(self.backups.exists())

    def test_missing_empty_and_wrong_extension_do_not_contact_device(self):
        empty = self.folder / "empty.bin"
        empty.touch()
        source = self.folder / "main.c"
        source.write_text("int main(void) {}", encoding="ascii")
        with patch.object(cube, "find_cli") as find, patch.object(cube.subprocess, "run") as run:
            for file in (self.folder / "missing.hex", empty, source):
                self.assertEqual(1, self.invoke("flash", "--file", str(file)))
        find.assert_not_called()
        run.assert_not_called()

    def test_cli_failure_propagates(self):
        with patch.object(cube, "find_cli", return_value=self.cli), patch.object(
                cube.subprocess, "run", side_effect=subprocess.CalledProcessError(7, "CLI")) as run:
            self.assertEqual(1, self.invoke("flash", "--file", str(self.image)))
        self.assertEqual(run.call_count, 1)

    def test_probe_reads_without_default_reset_or_halt(self):
        with patch.object(cube, "find_cli", return_value=self.cli), patch.object(cube.subprocess, "run") as run:
            self.assertEqual(0, self.invoke("probe"))
        command = run.call_args.args[0]
        self.assertIn("mode=HOTPLUG", command)
        self.assertEqual(command[-3:], ["-r32", "0x08000000", "8"])
        self.assertNotIn("-rst", command)
        self.assertNotIn("-halt", command)

    def backup(self, size, fail=False):
        def upload(command, **kwargs):
            position = command.index("-u")
            self.assertEqual(command[position + 1:position + 3], ["0x08000000", "0x100000"])
            Path(command[position + 3]).write_bytes(b"\xff" * size)
            if fail:
                raise subprocess.CalledProcessError(1, command)
        with patch.object(cube, "find_cli", return_value=self.cli), patch.object(cube.subprocess, "run", side_effect=upload):
            return self.invoke("backup", "--backup-dir", str(self.backups))

    def test_complete_backup_is_published_with_checksum(self):
        self.assertEqual(0, self.backup(cube.FLASH_SIZE))
        final, = self.backups.glob("*.bin")
        self.assertNotIn("partial", final.name)
        self.assertEqual(final.stat().st_size, cube.FLASH_SIZE)
        digest = cube.hashlib.sha256(final.read_bytes()).hexdigest()
        self.assertEqual(final.with_suffix(".bin.sha256").read_text(), f"{digest}  {final.name}\n")

    def test_short_backup_is_not_published(self):
        self.assertEqual(1, self.backup(8))
        self.assertEqual(len(list(self.backups.glob("*.partial.bin"))), 1)
        self.assertEqual(len(list(self.backups.glob("*.sha256"))), 0)

    def test_failed_upload_is_not_published_even_with_full_length(self):
        self.assertEqual(1, self.backup(cube.FLASH_SIZE, fail=True))
        self.assertEqual(len(list(self.backups.glob("*.partial.bin"))), 1)
        self.assertEqual(len(list(self.backups.glob("*.sha256"))), 0)

    def test_invalid_explicit_cli_never_falls_back(self):
        with patch.object(cube.shutil, "which", return_value=None):
            with self.assertRaises(FileNotFoundError):
                cube.find_cli(str(self.folder / "missing.exe"))

    def test_windows_default_installation(self):
        cli = self.folder / "STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/STM32_Programmer_CLI.exe"
        cli.parent.mkdir(parents=True)
        cli.touch()
        with patch.dict(cube.os.environ, {"ProgramFiles": str(self.folder)}, clear=True), patch.object(cube.shutil, "which", return_value=None):
            self.assertEqual(Path(cube.find_cli()), cli)


if __name__ == "__main__":
    unittest.main()
