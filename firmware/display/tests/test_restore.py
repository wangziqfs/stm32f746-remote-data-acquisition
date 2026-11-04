"""恢复工具应可反复运行且不修改用户窗口，避免重生成后累积补丁。"""

from pathlib import Path
import shutil, subprocess, sys, tempfile

P = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as temp:
    w = Path(temp) / "project"
    w.mkdir()
    for name in ["Core", "STemWin", "EWARM", "tools"]:
        shutil.copytree(
            P / name,
            w / name,
            ignore=shutil.ignore_patterns("Obj", "List", "Exe", "settings", "*.dep", "__pycache__"),
        )
    # 恢复脚本现在同时修复厂商OS事件接口，测试夹具包含真实OS文件。
    shutil.copytree(P / "Middlewares/ST/STemWin/OS", w / "Middlewares/ST/STemWin/OS")
    # USB真实core补丁也纳入重复恢复验证。
    shutil.copytree(
        P / "Middlewares/ST/STM32_USB_Device_Library", w / "Middlewares/ST/STM32_USB_Device_Library"
    )
    shutil.copy2(P / "xiansd.ioc", w / "xiansd.ioc")
    before = (w / "STemWin/App/WindowDLG.c").read_bytes()
    # 重现中文Windows下旧CubeMX输出本地编码，恢复工具不能因注释解码失败而停止。
    source = w / "Core/Src/main.c"
    source.write_bytes(source.read_text(encoding="utf-8-sig").encode("gb18030"))
    subprocess.run(
        [sys.executable, str(w / "tools/restore_display.py")], check=True, stdout=subprocess.DEVNULL
    )
    first = {f.relative_to(w): f.read_bytes() for f in w.rglob("*") if f.is_file()}
    subprocess.run(
        [sys.executable, str(w / "tools/restore_display.py")], check=True, stdout=subprocess.DEVNULL
    )
    changed = [str(name) for name, data in first.items() if (w / name).read_bytes() != data]
    assert not changed, "恢复工具重复运行产生差异：" + str(changed)
    assert (w / "STemWin/App/WindowDLG.c").read_bytes() == before, "用户窗口被修改"
    xml = (w / "EWARM/xiansd.ewp").read_text(encoding="utf-8")
    assert xml.count("Core/Src/display_sd.c") == 1 and xml.count("Core/Src/scope_archive.c") == 1
    icf = (w / "EWARM/stm32f746xx_flash.icf").read_text(encoding="utf-8-sig")
    assert "0x20042000" in icf and icf.count("place at address mem:0x20042000") == 1
    assert xml.count("Core/Src/display_usb.c") == 1 and "usbd_msc_scsi.c" in xml
    assert xml.count("Core/Src/display_view.c") == 1, "重生成恢复必须且只能链接一个真实页面绑定模块"
    main = (w / "Core/Src/main.c").read_text(encoding="utf-8-sig")
    assert "__get_PRIMASK()" in (w / "STemWin/App/GUI_App.c").read_text(encoding="utf-8-sig")
    assert "RCC_PERIPHCLK_CLK48" in main and "Clk48ClockSelection = RCC_CLK48SOURCE_PLLSAIP" in main
    start = main.index("/* Initialize all configured peripherals */")
    end = main.index("/* USER CODE BEGIN 2 */", start)
    init = main[start:end]
    assert init.count("MX_DMA_Init();") == 1 and init.index("MX_DMA_Init();") < init.index(
        "MX_USART6_UART_Init();"
    ), "DMA必须恰好初始化一次且先于串口"
    # 重现本机5.4批处理的重复盘符路径，恢复必须使用有效IAR模板。
    ewp = w / "EWARM/xiansd.ewp"
    xml = ewp.read_text(encoding="utf-8")
    import re

    xml, n = re.subn(
        r"(<name>)[^<]*WindowDLG.c(</name>)",
        r"\1$PROJ_DIR$/../C:/bad/STemWin/App/WindowDLG.c\2",
        xml,
    )
    assert n == 1
    ewp.write_text(xml, encoding="utf-8")
    extra = w / "STemWin/App/UserGuiExtra.c"
    extra.write_text("/* user GUI module */\n", encoding="utf-8")
    subprocess.run(
        [sys.executable, str(w / "tools/restore_display.py")], check=True, stdout=subprocess.DEVNULL
    )
    result = ewp.read_text(encoding="utf-8")
    assert "C:/bad" not in result, "未修复真实重生成中的IAR重复路径"
    assert "UserGuiExtra.c" in result, "IAR恢复丢失新增GUI源文件"
    assert (w / "STemWin/App/WindowDLG.c").read_bytes() == before
    print(
        "PASS restore tool: idempotent, DMA order, invalid IAR repair and user GUI files preserved"
    )
