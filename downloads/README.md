# 完整学习包下载与合并

大文件单次网络上传超时，因此保留为10个分卷，内容与原始77,290,295字节完整学习包完全一致。

1. 下载整个仓库ZIP并解压，或git clone本仓库。
2. 打开此downloads文件夹，双击merge-learning-package.cmd。
3. 脚本核对每个分卷及完整SHA256，生成display-complete-learning-package-20261030.zip。
4. 解压即可得到完整技术说明、离线阅读版、代码附录和参考工程。

也可在PowerShell执行：`powershell -NoProfile -ExecutionPolicy Bypass -File .\merge-learning-package.ps1`。此参数只对该进程生效，不修改系统策略。

合并脚本只读分卷，在同目录新建ZIP，不覆盖已有不同内容的ZIP。仓库firmware和docs已展开完整源码与最终文档；日常阅读不必先合并。manifest保存逐卷/完整校验值。
