# 学生机房管理助手 13.5 分析与补丁工作区

仓库只包含说明内容与构建产物之外的源码/分析输出；原产品安装器、原产品二进制和

参考项目不在此仓库中。

## 目录

- analysis：MSI 表、CAB 解包文本、配置文件等分析输出
- patcher：C++17/Win32 多模块 patcher
  - docs：使用说明、机制分析、更新记录
  - source：源码与 include
  - build：构建脚本和资源

> `originals/`（原始安装器）、`references/`（公开参考项目）、`patcher/binary/`（成品）

> 以及 `analysis/` 中的原产品 `.exe/.dll/.msi/.cab` 均已排除在仓库之外。

## 成品

成品 EXE 与 release 图片伪装包通过 GitHub Releases 提供，不在仓库中。

## 文档

- 主入口文档：[patcher/docs/README.md](patcher/docs/README.md)
- 原软件机制分析：[patcher/docs/README_M.md](patcher/docs/README_M.md)
- 更新记录：[patcher/docs/UPDATE.md](patcher/docs/UPDATE.md)
- 原版根 README：[README_O.md](README_O.md)

## 构建

```powershell
Set-Location patcher/build
.\build.ps1
```

需要 MinGW-w64 g++ 与 windres（默认 `C:\Program Files (x86)\Dev-Cpp\MinGW64\bin\`）。
