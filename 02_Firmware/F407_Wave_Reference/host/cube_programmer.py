#!/usr/bin/env python3
"""STM32CubeProgrammer helper for this standalone STM32F407VGT6 project.

No shell interpolation, full erase, option-byte writes or read-unprotect commands.
See ST UM2237 for -c, -w/-v, -u and -rst. GUI instructions are in the root README.
"""
import argparse
from datetime import datetime
import hashlib
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys

FLASH_BASE = "0x08000000"
FLASH_SIZE = 0x100000
PROJECT = Path(__file__).resolve().parents[1]


def find_cli(explicit=None):
    """An explicit path must work; do not silently use another installation."""
    configured = explicit or os.environ.get("CUBE_PROGRAMMER")
    if configured:
        path = Path(configured).expanduser()
        if path.is_file():
            return str(path.resolve())
        found = shutil.which(configured)
        if found:
            return found
        raise FileNotFoundError(f"CubeProgrammer CLI not found: {configured}")
    found = shutil.which("STM32_Programmer_CLI")
    if found:
        return found
    for key in ("ProgramW6432", "ProgramFiles", "ProgramFiles(x86)"):
        root = os.environ.get(key)
        if root:
            path = Path(root) / "STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/STM32_Programmer_CLI.exe"
            if path.is_file():
                return str(path)
    raise FileNotFoundError(
        "Install STM32CubeProgrammer from https://www.st.com/en/development-tools/stm32cubeprog.html "
        "or set CUBE_PROGRAMMER to the full path of STM32_Programmer_CLI.exe. "
        "Compilation and flash-preview do not require CubeProgrammer."
    )


def run_cli(cli, arguments, dry_run=False):
    command = [cli, *arguments]
    display = subprocess.list2cmdline(command) if os.name == "nt" else shlex.join(command)
    print(display, flush=True)
    if not dry_run:
        subprocess.run(command, check=True)


def positive_int(value):
    number = int(value)
    if number <= 0:
        raise argparse.ArgumentTypeError("frequency must be positive (kHz)")
    return number


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("doctor", "list", "probe", "backup", "flash"))
    parser.add_argument("--cli", help="path to STM32_Programmer_CLI executable")
    parser.add_argument("--file", type=Path, help="HEX, ELF or BIN for flash")
    parser.add_argument("--serial", help="ST-LINK serial number; select when multiple probes are attached")
    parser.add_argument("--frequency", type=positive_int, default=1000, help="SWD clock in kHz")
    parser.add_argument("--mode", choices=("NORMAL", "UR", "HOTPLUG"),
                        help="probe defaults to HOTPLUG; backup/flash default to NORMAL; UR needs NRST")
    parser.add_argument("--backup-dir", type=Path, default=PROJECT / "backups")
    parser.add_argument("--dry-run", action="store_true", help="print only; no device access or backup writes")
    args = parser.parse_args(argv)
    try:
        firmware = None
        if args.action == "flash":
            if not args.file or not args.file.is_file():
                raise ValueError("flash requires --file pointing to an existing firmware file")
            firmware = args.file.resolve()
            if firmware.suffix.lower() not in (".hex", ".elf", ".bin") or not firmware.stat().st_size:
                raise ValueError("firmware must be a non-empty .hex, .elf or .bin file")
        # A preview works even before the ST installer has been run.
        cli = (args.cli or os.environ.get("CUBE_PROGRAMMER") or "STM32_Programmer_CLI") if args.dry_run else find_cli(args.cli)
        if args.action == "doctor":
            print(f"CubeProgrammer CLI: {cli}")
            return 0
        if args.action == "list":
            run_cli(cli, ["-l"], args.dry_run)
            return 0
        mode = args.mode or ("HOTPLUG" if args.action == "probe" else "NORMAL")
        connect = ["-c", "port=SWD", f"freq={args.frequency}", f"mode={mode}",
                   "reset=HWrst" if mode == "UR" else "reset=SWrst"]
        if args.serial:
            connect.append(f"sn={args.serial}")
        if args.action == "probe":
            # Default HOTPLUG only reads the first two vector words.
            run_cli(cli, [*connect, "-r32", FLASH_BASE, "8"], args.dry_run)
        elif args.action == "flash":
            write = ["-w", str(firmware)]
            if firmware.suffix.lower() == ".bin":
                write.append(FLASH_BASE)
            print(f"Firmware SHA256: {hashlib.sha256(firmware.read_bytes()).hexdigest()}")
            # -v must immediately follow -w and its arguments. Reset follows verification.
            run_cli(cli, [*connect, *write, "-v", "-rst"], args.dry_run)
            if not args.dry_run:
                print("CubeProgrammer write/verify/reset completed; check board behavior next.")
        else:
            folder = args.backup_dir.resolve()
            name = "f407-" + datetime.now().strftime("%Y%m%d-%H%M%S-%f")
            partial = folder / f"{name}.partial.bin"
            final = folder / f"{name}.bin"
            if not args.dry_run:
                folder.mkdir(parents=True, exist_ok=True)
            print("Backup reads 1 MiB main flash. NORMAL resets/halts the CPU; -rst restarts it afterward.")
            run_cli(cli, [*connect, "-u", FLASH_BASE, hex(FLASH_SIZE), str(partial), "-rst"], args.dry_run)
            if not args.dry_run:
                if not partial.is_file() or partial.stat().st_size != FLASH_SIZE:
                    raise ValueError(f"Incomplete backup; not promoted to .bin: {partial}")
                partial.rename(final)
                digest = hashlib.sha256(final.read_bytes()).hexdigest()
                final.with_suffix(".bin.sha256").write_text(f"{digest}  {final.name}\n", encoding="ascii")
                print(f"Saved {FLASH_SIZE} bytes: {final}\nSHA256: {digest}")
        return 0
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
