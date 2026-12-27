# 学生机房管理助手 13.5 分析与补丁工作区

> 官网 / 下载页：<https://jf.toolterm-space.xyz>

## 下载

成品 EXE 与 release 图片伪装包通过 GitHub Releases 提供，不在仓库中：

- 发布页：<https://github.com/UsersTest-cloud/JfglzsPatcher/releases/tag/v13.5>
- 图片伪装包：`JfglzsPatcher-13.5-Packed.jpg`
  - 下载后改后缀为 `.txt`（或任意非 `.zip` 后缀），7-Zip → 打开压缩包，密码 `123` 解压，得到 `JfglzsPatcher.exe`
  - 注意：**不要改成 `.zip`** —— 7-Zip 对 `.zip` 后缀要求文件头必须是 zip，会报“非压缩包”；其他后缀会自动扫描偏移

## 官网页面

官网页面源码在本地 `web/` 目录（`web/index.html` 与 `web/assets/`），**不在本仓库**，需单独部署：

- `web/index.html`
- `web/assets/_www.jfglzs.com.jpg`

部署后访问 <https://jf.toolterm-space.xyz>。

## 目录

- analysis：MSI 表、CAB 解包文本、配置文件等分析输出
- patcher：C++17/Win32 多模块 patcher
  - docs：使用说明、机制分析、更新记录
  - source：源码与 include
  - build：构建脚本和资源

> `originals/`（原始安装器）、`references/`（公开参考项目）、`patcher/binary/`（成品）

> 以及 `analysis/` 中的原产品 `.exe/.dll/.msi/.cab` 均已排除在仓库之外。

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
