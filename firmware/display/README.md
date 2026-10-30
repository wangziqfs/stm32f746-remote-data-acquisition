> 2026-10-30 SD更新：SAVE持久保存到CN3卡内SCOPEDAT，保留多组历史；USB改为只读整卡。请优先阅读[SD与网页使用说明](SD卡保存与离线网页使用说明.md)，下方RAM说明是上一阶段记录。当前实卡原有FAT分区64MiB，未重新分区或格式化。

> 提高题更新：已增加五路测频、两路峰峰值/最小最大电压、三路完整高低脉宽；MEAS查看详情，SAVE保存配套CSV/BMP。CN13提供只读USB RAM盘，用户暂缺数据线，USB电脑端枚举与复制尚待实测。详细步骤见[提高题使用说明](提高题_测量与波形导出使用说明.md)。

> 最新修正：横向整幅为一个时间主格，每格50点；1ms/div下100us脉冲实测通过。详见《每格时间与0.1ms脉冲验收说明.md》。当前测试状态为1ms/div、PWM5kHz。

# xiansd：CubeMX 5.4 / GUIBuilder 5.44 两图显示端

已完成用户自制界面的补齐、真实数据绑定及显示端迁移。主窗口480×272，保留两个原生GRAPH：CH1/CH2模拟波形共用上图，D1/D2/D3分行共用下图。颜色与发送端一致。当前新版固件已在显示板运行，不含演示数据。

## 打开和使用

- IAR打开`EWARM/Project.eww`，构建配置`xiansd`。显示探针序列号`0672FF514966504867225342`。
- GUIBuilder V5.44编辑`STemWin/App/WindowDLG.c`，根窗口继续叫Window，保留USER区的display_view绑定。
- USART6为PC6/TX、PC7/RX、115200 8N1，两板交叉连接并共地。屏幕LIVE表示收到合法数据；全关通道仍可保持LIVE。
- 复选框控制CH1、CH2、D1、D2、D3；Time / div选择10、5、1ms/div，每帧50点显示一个主格；PWM NEXT松手时发送一次I。
- CH1黄色、CH2青色、D1绿色、D2品红、D3橙色。断线自动清除旧波形、禁用控制，恢复数据后同步实际状态。

## 后续编辑与重新生成

建议双击`tools/启动CubeMX5.4_UTF8.cmd`打开本机CubeMX5.4，再打开xiansd.ioc，保护中文注释。该启动器只对本次Java进程设置UTF8。

复制工程到新目录时，不要携带旧`.mxproject`缓存；它可能含有旧目录的绝对路径。交付压缩包已排除此缓存，首次生成会在当前目录重建。

CubeMX重新生成后运行：

```text
py -3.14 tools/restore_display.py
```

再重新打开IAR工程并编译。恢复工具不修改WindowDLG布局；会恢复后台、外部GUI堆、双缓冲、OS事件接口和IAR业务文件。旧CubeMX的IAR路径生成问题已由恢复工具处理。

主机回归：`py -3.14 tools/run_tests.py`，原8个C测试程序及恢复工具集成测试；另运行`py -3.14 tools/run_advanced_tests.py`，新增5个C程序覆盖测量、文件生成、只读USB、保存调度与真实ST USB core。主机编译器路径按本机安装设置。

完整迁移、代码入口和实测说明见`迁移完成与联调说明.md`。`底层修改与GUI编辑准备说明.md`是前一阶段的历史记录，当前状态以本说明为准。
