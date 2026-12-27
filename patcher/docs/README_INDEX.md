# 项目文档入口

- [README.md](<D:/Win11Desktop/zmjfglzs/patcher/README.md>)：patcher 架构、使用、备份与回滚
- [README_M.md](<D:/Win11Desktop/zmjfglzs/patcher/README_M.md>)：学生机房管理助手 13.5 的安装、限制、服务和通信机制
- [UPDATE.md](<D:/Win11Desktop/zmjfglzs/patcher/UPDATE.md>)：本次 C++ 多模块实现更新记录

C# 版本已删除。当前实现为纯 C++17 / Win32。

## 致谢与许可

- [YaoMaoCat/OpenJFGLZS](https://github.com/YaoMaoCat/OpenJFGLZS)：学生机房管理助手 13.5 的公开逆向还原、行为梳理和文档分析，为本工程对服务、注册表、隐藏副本及解除流程的交叉验证提供线索。
- 该仓库采用 MIT License，版权行：`Copyright (c) 2026 OpenJFGLZS contributors`；本工程保留来源说明并沿用 MIT 许可。
- [jfglzs.com 官方安装说明](https://www.jfglzs.com/c1.html)：用于核对公开产品说明和安装背景。


## 目录结构

- originals/：原始安装器、MSI 和安装包
- analysis/：解包结果、原始表、CAB 和中间文件
- references/：公开逆向分析参考项目
- patcher/：C++ patcher 源码、构建、二进制和文档
- patcher/docs/：README.md、README_M.md、UPDATE.md、许可证说明
- patcher/source/：C++ 源文件与 include 目录
- patcher/build/：build.ps1、app.res
- patcher/binary/：JfglzsPatcher.exe 与 SHA-256


