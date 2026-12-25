#!/usr/bin/env python3
"""Check that coverage_to_function_overrides.py keeps a function's last instruction.

WHY THIS EXISTS. A Xenia coverage record holds the address of a function's LAST
instruction, not the address after it. The tool once used `end - start` as the size, so 97
config entries lost their final blr or b and nothing reported it. The real traces are not in
the repository, so this feeds the tool a one-record trace and reads the size it writes.

    python3 tools/coverage_to_function_overrides_test.py

An argument names another copy of the tool, to show that the test fails on an old one.
"""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

TOOL = Path(__file__).with_name("coverage_to_function_overrides.py")
BASE, START = 0x82000000, 0x82000100
ADDI, BLR = 0x38630001, 0x4E800020


def written_size(tool, last):
    """The size the tool writes for one executed function from START to `last`, inclusive."""
    with tempfile.TemporaryDirectory() as tmp:
        d = Path(tmp)
        (d / "ppc").mkdir()
        (d / "ppc" / "ppc_recomp.0.cpp").write_text("PPC_FUNC_IMPL(__imp__sub_82000000) {\n}\n")
        words = [ADDI] * 256
        words[(last - BASE) // 4] = BLR
        (d / "image.bin").write_bytes(struct.pack(">256I", *words))
        # The tool trims the zeros after the data, so the record must not end in a zero byte.
        (d / "trace.0").write_bytes(struct.pack("<12I", 0x30, START, last, *[0x01010101] * 9))
        (d / "config.toml").write_text("[main]\n")
        (d / "switch.toml").write_text("")
        subprocess.run([sys.executable, tool, "--trace", d / "trace.0", "--ppc-dir", d / "ppc",
                        "--image", d / "image.bin", "--config", d / "config.toml",
                        "--switch-tables", d / "switch.toml", "--apply"],
                       check=True, capture_output=True)
        text = (d / "config.toml").read_text()
        entry = f"address = 0x{START:08X}, size = 0x"
        return int(text.split(entry)[1].split(" ")[0], 16) if entry in text else None


def main():
    tool = sys.argv[1] if len(sys.argv) > 1 else TOOL
    failed = 0
    # The second case is a function of one instruction, which the old tool threw away.
    for last, want in ((START + 0x10, 0x14), (START, 0x4)):
        got = written_size(tool, last)
        ok = got == want
        failed += not ok
        print(f"{'ok  ' if ok else 'FAIL'} last instruction at start + 0x{last - START:X}: "
              f"size {got if got is None else hex(got)}, expected {want:#x}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
