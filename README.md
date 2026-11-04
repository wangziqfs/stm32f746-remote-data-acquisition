# STM32F746 远程数据采集系统

两块 STM32F746G-DISCO：采集端负责两路模拟、三路数字同步采样及PWM，显示端负责原生emWin界面、触摸控制、测量与存储。本仓库保存当前配套工程和有用的最终资料，主要个人工作为显示端。

## 从这里开始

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

修改IOC前先备份。显示端重新生成后运行 `python tools/restore_display.py`，再IAR Rebuild；保留业务源和GUIBuilder USER区。复制工程到新目录不携带旧`.mxproject`，避免生成器沿旧绝对路径清理文件。历史说明中的本机绝对路径需按新电脑实际目录调整。

板间USART6：PC6 TX交叉至对端PC7 RX，115200 8N1，共地。协议AA55头、8字节头、50点、动态通道块、小端毫伏；A～E通道切换、F/G/H三档时基、I PWM NEXT。无CRC、序号或独立频率ACK。整幅绘图区为一个主格，dt=每格时间/50，末点在49dt。相邻上传帧是独立快照，不保证连续。

## 当前能力及验证边界

- 两个原生GRAPH显示CH1/CH2与三路数字，真实触摸、三档时基、五路选择和PWM控制。
- 单帧模拟频率/Vpp、数字频率及完整高低脉宽；200Hz声音32帧测频已有数据。
- SD卡SCOPEDAT持久保存同帧CSV/BMP，完整记录S5～S8逐字节读回、MCU复位后恢复编号8。
- CN13 USB FS只读MSC软件完成；用户缺Micro-USB线，PC枚举与复制仍待实测。
- 外部时基/幅度校准、五路相位量化、孤立单脉冲和5米20fps仍需验收；500us/100us时基与触发未实现。
- 报告正文已完成，封面个人信息、双方工作占比与三张实物照片尚待补齐。

最终构建/硬件记录与本次上传核验分开保存。本次归档不重新烧录或改动两板。

## 资料版本

优先阅读 `docs/technical-manual`、当前工程README及SD说明。`docs/history`保留排障和旧版入门资料，旧GUI/量程/功能状态以当前工程与最新说明为准。重复的历史工程压缩包、构建缓存、原始内存转储、CubeMX安装包及与本课程无关的学习/求职资料不纳入项目。完整学习包保留在downloads中；日常使用firmware里的展开工程，压缩包用于完整材料下载。

`ARCHIVE_MANIFEST.json`记录上传源文件与SHA256；`UPLOAD_VERIFICATION.json`记录本次整理核验。预编译镜像在 `artifacts/firmware`，使用前核对目标板及配套版本。未对解压后新目录作全套硬件重测。

## 完整下载

[仓库所有源码与资料 ZIP](https://github.com/wangziqfs/stm32f746-remote-data-acquisition/archive/refs/heads/main.zip) · [完整学习包分卷与一键合并](downloads) · [Word课程报告](docs/report/学号_姓名_远程数据采集系统显示端_设计报告.docx)

## 2026-11-04 当前双板完整备份

当前源码已同步 10 月 31 日完成的排版与说明注释整理。

- [两个完整工程压缩包与校验文件](downloads/snapshot-20261104)
- [本次保存与测试记录](docs/validation/snapshot-20261104)

展开工程位于 firmware/display 与 firmware/sender；较早学习包和代码附录仍为当时的快照。
