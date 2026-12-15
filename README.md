# STM32F746 双板远程数据采集系统

**我负责显示端固件及双板联调。** 采集端发送两路模拟、三路数字信号。我在显示端解析串口帧，绘制五路波形，处理触摸操作，并保存同一帧的原始数据和屏幕图像。

![显示板实测画面，模拟通道与三路数字脉冲共用时间轴](docs/technical-manual/assets/显示板真实画面.png)

## 为什么 50 个点不能画成 50 个采样间隔

协议每帧给出 50 个样本。若把末点拉到一格的最右端，就把 49 个间隔画成了 50 个间隔。显示端按样本索引映射横坐标，让模拟和数字通道在同一时刻对齐。在 1 ms/div 档，点间隔为 20 μs，最后一点位于 980 μs。相邻帧是独立快照，不能直接拼成连续波形。

| 验证项 | 实验条件与结果 | 记录 |
| --- | --- | --- |
| 脉宽与对齐 | 5 kHz、50% 占空比 PWM，检查 32 帧。每路 288 个完整电平段均为 5 点，即 100 μs。帧边界截断段不计入 | [时基与脉冲验证](firmware/display/每格时间与0.1ms脉冲验收说明.md) |
| 声音测频 | 200 Hz 输入，32 帧有效测频读数均值 200.072 Hz，范围 198.403–201.242 Hz | [逐帧记录](docs/validation/audio-200hz-analysis.json) · [采样曲线](docs/validation/CH2_200Hz真实采样曲线.png) |
| SD 卡保存 | 同一帧配对写入 CSV 和 BMP，逐字节核对 S5–S8，复位后恢复编号 8 | [保存与离线查看](firmware/display/SD卡保存与离线网页使用说明.md) |

以上结果对应指定输入与采样窗口。外部标定、孤立单脉冲、远距离传输与 USB 枚举仍待独立验证。

## 代码导航

```mermaid
flowchart LR
 A[采集板] -->|USART6| B[循环 DMA]
 B --> C[拆帧与状态管理]
 C --> D[测量与波形显示]
 D --> E[同帧 CSV 与 BMP]
 D -->|触摸控制| A
```

- [串口接收](firmware/display/Core/Src/scope_uart_legacy.c) 使用循环 DMA 消费新增字节。
- [协议解析](firmware/display/Core/Src/scope_core.c) 处理 AA55 帧头、通道掩码、动态载荷与超时。
- [显示与触摸](firmware/display/Core/Src/display_view.c) 同步通道状态、波形及测量读数。

## 构建与资料入口

| 内容 | 入口 |
| --- | --- |
| 当前显示端工程 | [firmware/display](firmware/display)，IAR打开 `EWARM/Project.eww` |
| 配套采集端工程 | [firmware/sender](firmware/sender)，CubeIDE导入 `Data_send` |
| 从零学习与代码详解 | [技术说明PDF](docs/technical-manual/显示端从零技术说明.pdf)，[离线HTML](docs/technical-manual/显示端从零技术说明.html) |
| 完整代码附录 | [带行号的源码与中文阅读提示](docs/technical-manual/完整代码与配置附录.html) |
| 个人课程报告 | [报告目录](docs/report)，含可编辑Word及正文源稿 |
| 接线原理和实物针脚定位 | [接线资料](docs/wiring) |
| 评分表及实测证据 | [测试与验收记录](docs/validation) |
| PC离线解析器 | [tools/waveform-viewer](tools/waveform-viewer)，下载后打开index.html |
| 任务书、协议、原理图及模板 | [课程参考资料](docs/reference) |

GitHub网页不会直接运行本地HTML。下载仓库后保留HTML、CSS、JS及assets相对目录再打开。

## 工具与构建

显示端：CubeMX 5.4.0、STM32CubeF7 V1.15.0、GUIBuilder 5.44、IAR EWARM 8.32。采集端：STM32CubeIDE。仓库包含现有HAL/CMSIS/RTOS/STemWin等依赖；保留厂商版权和许可，不能将整个仓库视作统一开源许可。厂商安装包、许可证和未使用的可执行工具不在仓库中，GUIBuilder须另备已确认的5.44版本。

修改 IOC 前先备份。在 `firmware/display` 下重新生成工程后运行 `python tools/restore_display.py`，再IAR Rebuild；保留业务源和GUIBuilder USER区。复制工程到新目录不携带旧`.mxproject`，避免生成器沿旧绝对路径清理文件。历史说明中的本机绝对路径需按新电脑实际目录调整。

板间USART6：PC6 TX交叉至对端PC7 RX，115200 8N1，共地。协议AA55头、8字节头、50点、动态通道块、小端毫伏；A～E通道切换、F/G/H三档时基、I PWM NEXT。无CRC、序号或独立频率ACK。整幅绘图区为一个主格，dt=每格时间/50，末点在49dt。相邻上传帧是独立快照，不保证连续。

## 资料版本

优先阅读 `docs/technical-manual`、当前工程 README 及 SD 说明。`docs/history`保留排障和旧版入门资料，旧GUI/量程/功能状态以当前工程与最新说明为准。日常构建请使用 `firmware` 下的展开工程。

`ARCHIVE_MANIFEST.json`记录上传源文件与SHA256；`UPLOAD_VERIFICATION.json`记录本次整理核验。预编译镜像在 `artifacts/firmware`，使用前核对目标板及配套版本。未对解压后新目录作全套硬件重测。

## 完整下载

[仓库所有源码与资料 ZIP](https://github.com/wangziqfs/stm32f746-remote-data-acquisition/archive/refs/heads/main.zip) · [完整学习包分卷与一键合并](downloads) · [课程报告目录](docs/report)

## 2026-11-04 当前双板完整备份

当前源码已同步 10 月 31 日完成的排版与说明注释整理。

- [两个完整工程压缩包与校验文件](downloads/snapshot-20261104)
- [本次保存与测试记录](docs/validation/snapshot-20261104)

展开工程位于 firmware/display 与 firmware/sender；较早学习包和代码附录仍为当时的快照。
