"""编译真实接收适配与协议核心，后续新增后台命令回归。"""

from pathlib import Path
import subprocess, os, ctypes

os.environ["PYTHONIOENCODING"] = "utf-8"
# 失败测试直接返回，不弹出Windows故障对话框阻塞后续验证。
if os.name == "nt":
    ctypes.windll.kernel32.SetErrorMode(3)
P = Path(__file__).resolve().parents[1]
cc = Path(r"D:/x86_64-8.1.0-release-posix-seh-rt_v6-rev0/mingw64/bin/gcc.exe")
env = os.environ.copy()
env["PATH"] = str(cc.parent) + os.pathsep + env.get("PATH", "")
for name, sources in [
    ("touch", []),
    ("backend", ["scope_core"]),
    ("uart_legacy", []),
    ("core", ["scope_core"]),
    ("emwin_controls", ["scope_core"]),
    ("no_demo", ["scope_core"]),
]:
    out = P / "tests" / ("test_" + name + ".exe")
    args = (
        [
            str(cc),
            "-std=c99",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-Wno-unknown-pragmas",
            "-I" + str(P / "tests/stubs"),
            "-I" + str(P / "Core/Inc"),
            str(P / "tests" / ("test_" + name + ".c")),
        ]
        + [str(P / "Core/Src" / (n + ".c")) for n in sources]
        + ["-o", str(out)]
    )
    subprocess.run(args, check=True, env=env)
    subprocess.run([str(out)], check=True, env=env, timeout=15)
# 页面测试执行真实绑定/后台/协议，外部GUI控件用同步通知替身。
args = (
    [
        str(cc),
        "-std=c99",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-I" + str(P / "tests/view_stubs"),
        "-I" + str(P / "tests/stubs"),
        "-I" + str(P / "Core/Inc"),
    ]
    + [
        str(P / x)
        for x in [
            "tests/test_view.c",
            "Core/Src/display_view.c",
            "Core/Src/display_backend.c",
            "Core/Src/scope_core.c",
            "Core/Src/scope_measure.c",
        ]
    ]
    + ["-o", str(P / "tests/test_view.exe")]
)
subprocess.run(args, check=True, env=env)
subprocess.run([str(P / "tests/test_view.exe")], check=True, env=env, timeout=15)
# 额外验证实际厂商OS事件适配，允许原文件未使用的日志参数。
args = [
    str(cc),
    "-std=c99",
    "-Wall",
    "-Wextra",
    "-Werror",
    "-Wno-unused-parameter",
    "-Wno-pointer-to-int-cast",
    "-I" + str(P / "tests/os_stubs"),
    str(P / "tests/test_gui_os.c"),
    "-o",
    str(P / "tests/test_gui_os.exe"),
]
subprocess.run(args, check=True, env=env)
subprocess.run([str(P / "tests/test_gui_os.exe")], check=True, env=env, timeout=15)
subprocess.run([__import__("sys").executable, str(P / "tests/test_restore.py")], check=True)
print("All 8 C programs and restore integration checks passed")
