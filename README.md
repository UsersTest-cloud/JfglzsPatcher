# 学生机房管理助手 13.5 分析与补丁工作区

目录：

- originals：原始安装器、MSI 和安装包，按 win10/win7 归档
- analysis：解包结果、MSI 表、CAB 和中间分析文件
- references：公开逆向分析参考项目（OpenJFGLZS）
- patcher：C++17/Win32 多模块 patcher
  - docs：使用说明、机制分析、更新记录
  - source：源码与 include
  - build：构建脚本和资源
  - binary：JfglzsPatcher.exe、SHA-256，以及 release 图片伪装包（zip，密码 123）
    - `JfglzsPatcher-13.5-Packed.jpg`：改后缀为 `.zip` 后密码 `123` 解压

主入口文档：[patcher/docs/README.md](patcher/docs/README.md)

原软件机制分析：[patcher/docs/README_M.md](patcher/docs/README_M.md)

补丁程序：[patcher/binary/JfglzsPatcher.exe](patcher/binary/JfglzsPatcher.exe)
