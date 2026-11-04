"""Compile real acquisition/UART sources against hardware-only HAL stubs."""

from pathlib import Path
import os
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
gcc = os.environ.get("CC", r"D:/x86_64-8.1.0-release-posix-seh-rt_v6-rev0/mingw64/bin/gcc.exe")
out = root / "tests" / "host" / "sender_tests.exe"
cmd = [
    gcc,
    "-std=c11",
    "-Wall",
    "-Wextra",
    "-Werror",
    "-O2",
    "-I" + str(root / "tests/host"),
    "-I" + str(root / "Core/Inc"),
    str(root / "Core/Src/function.c"),
    str(root / "Core/Src/send_uart.c"),
    str(root / "tests/host/sender_tests.c"),
    "-o",
    str(out),
]
subprocess.run(cmd, check=True)
cases = sys.argv[1:] or [
    "default_status",
    "queue",
    "scan",
    "coherent",
    "ownership",
    "rx_error",
    "tx_error",
    "tx_busy",
    "tx_timeout",
    "rx_start",
    "all_masks",
    "pwm",
    "overflow",
    "bad_rx",
    "dma_busy",
    "rx_arm_race",
    "generation",
    "second_half",
    "copy_cross",
    "delayed_half",
    "missing_digital",
    "timer_missed",
    "missed_boundary",
    "missed_wrap",
    "late_current",
    "late_then_missed",
    "adc_start",
    "adc_error",
    "tx_immutable",
    "abort_timeout",
]
if len(sys.argv) == 1:
    cases.append("varying_samples")
failed = 0
for case in cases:
    result = subprocess.run([str(out), case])
    failed += result.returncode != 0
print(f"{len(cases)-failed}/{len(cases)} sender behavior cases passed", flush=True)
sys.exit(bool(failed))
