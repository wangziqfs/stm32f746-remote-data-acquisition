# 测量与导出实施计划
Spec: ../specs/2026-10-29-measure-export-design.md
全局约束：所有添加修改的业务代码有中文注释；不复制.mxproject；不同帧不拼接；不改发送端。
Review Focus: 截断脉冲、无信号/短窗口、图数同帧、USB读边界/写保护、CubeMX重生成不丢功能。
- [x] 1. scope_measure.c/h：先测已知波形、直流、噪声、短窗和各档，再实现纯C分析。
- [x] 2. scope_storage.c/h：先测FAT16目录/簇/CSV时间与禁用列、BMP行序/颜色/越界，再实现固定卷与分步生成。
- [x] 3. display_usb.c/h及ST原生USB Device MSC：只读、边界、停止重启，PCD中断不调用GUI。
- [x] 4. display_view/WindowDLG/GUI_App：按钮单次释放、冻结帧、前台截图、测量详情；回归GUIBuilder USER。
- [x] 5. restore_display及IOC/IAR加入文件、48MHz USB时钟和设备模式，验证重复恢复、原回归、完整构建。
- [x] 6. 实机验证可做部分、独立代码审查、同步原目录、交付包与中文操作说明；标注USB实测待数据线。

USB数据线端到端验收由使用说明单独列出待实测；用户已明确先完成软件。
