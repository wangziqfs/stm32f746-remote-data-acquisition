"""只运行新增纯业务测试，主回归随后统一执行。"""

from pathlib import Path
import os, subprocess, sys, ctypes

P = Path(__file__).resolve().parents[1]
if os.name == "nt":
    ctypes.windll.kernel32.SetErrorMode(3)
cc = Path("D:/x86_64-8.1.0-release-posix-seh-rt_v6-rev0/mingw64/bin/gcc.exe")
env = os.environ.copy()
env["PATH"] = str(cc.parent) + os.pathsep + env.get("PATH", "")
for name in sys.argv[1:] or ["measure", "storage", "usb", "export", "usb_core", "archive"]:
    sources = [P / "tests" / ("test_" + name + ".c"), P / "Core/Src" / ("scope_" + name + ".c")]
    out = P / "tests" / ("test_" + name + ".exe")
    includes = ["-I" + str(P / "Core/Inc")]
    if name == "usb":
        sources = [
            P / "tests/test_usb.c",
            P / "Core/Src/display_usb.c",
            P / "Core/Src/scope_storage.c",
        ]
        includes = ["-I" + str(P / "tests/usb_stubs"), "-I" + str(P / "tests/stubs")] + includes
    if name == "export":
        includes = ["-I" + str(P / "tests/stubs")] + includes
        sources = [
            P / "tests/test_export.c",
            P / "Core/Src/display_export.c",
            P / "Core/Src/scope_storage.c",
        ]
    if name == "archive":
        sources = [
            P / "tests/test_archive.c",
            P / "Core/Src/scope_archive.c",
            P / "Core/Src/scope_storage.c",
            P / "Middlewares/Third_Party/FatFs/src/ff.c",
        ]
        includes = [
            "-I" + str(P / "Core/Inc"),
            "-I" + str(P / "FATFS/Target"),
            "-I" + str(P / "Middlewares/Third_Party/FatFs/src"),
        ]
    extra = []
    if name == "usb_core":
        sources = [
            P / "tests/test_usb_core.c",
            P / "Middlewares/ST/STM32_USB_Device_Library/Core/Src/usbd_core.c",
        ]
        includes = [
            "-I" + str(P / "tests/usb_core_stubs"),
            "-I" + str(P / "Middlewares/ST/STM32_USB_Device_Library/Core/Inc"),
        ]
        extra = ["-ffunction-sections", "-Wl,--gc-sections"]
    subprocess.run(
        [
            str(cc),
            "-std=c99",
            "-Wall",
            "-Wextra",
            "-Werror",
            *extra,
            *includes,
            *[str(x) for x in sources],
            "-o",
            str(out),
        ],
        check=True,
        env=env,
    )
    subprocess.run([str(out)], check=True, env=env, timeout=20, cwd=str(P / "tests"))
