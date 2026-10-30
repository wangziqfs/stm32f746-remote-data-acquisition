# STM32F746基础题发送端 20261025版

CubeIDE导入项目Data_send，主工程文件Data_send.ioc，实际路径C:/New Folder/fasong。调试配置固定ST-Link 066AFF515482494867241231；显示板是0672FF514966504867225342。

USART6 PC6/D1发送、PC7/D0接收，115200 8N1；A～E切换五通道，F/G/H设置10/5/1ms，I循环PWM六档。启动各通道OFF、PWM1000Hz。数据为AA55八字节头、50点、动态通道块和小端毫伏，不含CRC/序号/ACK。

两路ADC为A1/PF10及A0/PA0，数字为D7/PI3、D8/PI2、D4/PG7，PWM输出D10/PA8。传感器接口按课程扩展板连接。

完整块发布、命令队列与错误恢复见docs/sender_reliability.md。I-cache启用且D-cache保持关闭；三个采集热函数在Debug下单独O2，DWT检测漏采并记录实际耗时。主要协议与40ms快照不变。

运行python tools/run_host_tests.py执行31项行为回归；历史PS检查已改为调用行为测试，旧源形状检查保存在.legacy.txt。MCU固件需CubeIDE构建并下载，打开工程并不自动烧录。实物验收记录另见双板交付说明。

本次最终双板结果：96种通道/时基配置通过；六频率模拟＋三数字同步通过；0.1ms高电平、30秒稳定运行、双板复位/停发恢复通过。用户确认CH1电位器和CH2麦克风，真实PWM按钮单次触摸也通过。最终使用与接线见双板交付包的《双板联调报告与使用说明》。
