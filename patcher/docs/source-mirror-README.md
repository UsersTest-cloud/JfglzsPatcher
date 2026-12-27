# JfglzsPatcher 13.5 — 使用与原理（主 README）

## 1. 这是什么

`JfglzsPatcher.exe` 是一个纯 **C++17 / Win32** 本地工具，用来管理“学生机房管理助手 13.5”在本机留下的用户态锁定和持久化机制。

它包含三个动作：

1. **安装补丁**：立即解除当前限制，并注册开机自动守护；
2. **卸载补丁**：移除补丁的开机守护，同时停止产品相关进程/自启，并恢复系统访问、USB、防火墙、hosts 和浏览器策略；
3. **暴力卸载软件**：删除产品文件、服务、启动项、注册表键、隐藏备份和限制策略。

所有破坏性动作前都会创建备份。工具本身不联网、不启动原产品的二进制、不需要独立的 `disk1.cab`。

## 2. 目标产品信息

| 项目 | 值 |
|---|---|
| 产品名 | 学生机房管理助手 |
| 版本 | 13.5 |
| 厂商 | ZM软件工作室 |
| MSI ProductCode | `{68142422-35DE-4908-8379-F6F388D7435A}` |
| MSI UpgradeCode | `{889304E1-D8E4-48D2-ABC5-0F12B934A7F6}` |
| 安装器 | `setup for win10win11.exe`，Advanced Installer `ADVINSTSFX` |
| 实际载荷 | `disk1.cab` |
| 核心组件 | `set.exe`、`about.exe`、`jfglzsn.exe`、`przs.exe`、`zmserv.exe`、`uninstall.exe`、`regini.exe`、`zy.exe` |
| 独立驱动 | 静态载荷中未发现 `.sys` |
| 服务 | `zmserv`，由 `set.exe` 运行时通过 `sc create` 创建 |
| 持久化目录 | `C:\Windows\jf\jfglzsn.dat`、`przs.dat`、`zmserv.dat` |
| 配置 | `HKCU\Software\jfglzs` |
| 密码哈希 | `HKCU\Software\n` |

完整产品和限制机制分析见 `README_M.md`。

## 3. 安装与编译

### 3.1 编译器

已在以下环境编译：

```text
g++ (MinGW-W64) 14.2
x86_64-w64-mingw32
C:\Program Files (x86)\Dev-Cpp\MinGW64\bin\g++.exe
```

需要 MinGW-w64 的 `g++` 和 `windres`。如果路径不同，修改 `build.ps1` 顶部的 `$gxx`、`$windres`。

### 3.2 构建命令

```powershell
cd <当前目录>
.\build.ps1
```

手动构建：

```powershell
windres app.rc -O coff -o dist\app.res

g++ -std=c++17 -O2 -Wall -Wextra -municode -mwindows -static `
  -static-libgcc -static-libstdc++ `
  -o dist\JfglzsPatcher.exe `
  dist\app.res main.cpp Core.cpp Backup.cpp Patch.cpp MainWindow.cpp `
  -ladvapi32 -lshell32 -lshlwapi -lcomctl32 -lpsapi -lcomdlg32
```

输出：

```text
dist\JfglzsPatcher.exe
```

当前构建 SHA-256：`3251D9EA9D7DF2DC6AD2BE3F3D636920DC8E06D1F37C1A706F3C7D40B1B63AC0`。

### 3.3 二进制属性

- PE32+ x86-64；
- Windows GUI subsystem；
- 静态链接 libstdc++/libgcc；
- 无 CLR / .NET 依赖；
- 运行时使用系统 Win32 API 和 `api-ms-win-crt-*` 基础运行库。

## 4. 运行前提

1. Windows 7/10/11；
2. 右键“以管理员身份运行”；
3. 需要写：

   - `HKLM\SYSTEM\...`
   - `HKLM\SOFTWARE\...`
   - `C:\Windows\jf`
   - `C:\Windows\System32\drivers\etc\hosts`
   - Windows 服务控制管理器。

非管理员状态下，主界面会提示权限不足，不会尝试修改系统。

## 5. 界面与动作

### 5.1 安装补丁（开机自动解除）

安装补丁执行：

1. 创建时间戳备份；
2. `sc stop zmserv`；
3. `sc config zmserv start= disabled`；
4. `sc delete zmserv`；
5. 结束 `jfglzsn`、`przs`、`about`、`set`、`zy`、`zmserv`；
6. 删除 64/32 位 Run 项 `jfglzsn`、`prozs`；
7. 删除 `C:\Windows\jf` 隐藏备份；
8. 删除 `Program Files*` 下的随机副本；
9. 删除 `HKCU\Software\jfglzs`、`HKCU\Software\n`；
10. 运行 `sc.exe config usbstor start= demand`；
11. 删除键盘 `Scancode Map`；
12. 恢复 `EnableLUA`、`DisableCMD`、`DisableRegistryTools`、`NoRun`、`NoFolderOptions`、`NoTrayContextMenu`、浏览器策略和 hosts；
13. 注册：

    ```text
    HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Run\
        JfglzsPatcher-Enforce = "<JfglzsPatcher.exe>" --watch
    ```

14. 写入：

    ```text
    HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\JfglzsPatcher\Installed = 1
    ```

### 5.2 卸载补丁（恢复系统）

该动作的语义是：

> 立即停止补丁的守护和产品的限制进程，并恢复系统正常策略；重启后不再由本补丁自动执行。

执行：

1. 删除 `JfglzsPatcher-Enforce` Run 项；
2. 设置 `Installed=0`；
3. 停止并删除 `zmserv`；
4. 结束时产品的 `jfglzsn`、`przs`、`about`、`set`、`zy` 进程；
5. 删除产品的 Run 项、`C:\Windows\jf\*.dat` 和随机副本；
6. 恢复 hosts、USB、防火墙、UAC/CMD/锁屏、浏览器策略；
7. 不删除产品主体程序目录和 MSI 安装文件。

因此“卸载补丁”完成的是停止限制并恢复正常系统状态，但仍保留产品文件，后续可重新运行或进行“暴力卸载软件+残留”。

### 5.3 暴力卸载软件+残留

执行：

1. 关闭补丁开机守护；
2. 停止并删除 `zmserv`；
3. 结束产品进程；
4. 删除产品 Run 项；
5. 删除 `C:\Windows\jf`；
6. 删除随机副本；
7. 删除产品目录：
   - `C:\Windows\jf`
   - `C:\Program Files (x86)\ZM软件工作室`
   - `%ProgramData%\ZM软件工作室`
8. 删除产品注册表键：
   - `HKLM\SOFTWARE\ZM软件工作室\学生机房管理助手`
   - `HKLM\SOFTWARE\Caphyon\Advanced Installer\LZMA\{ProductCode}`
   - `HKCU\Software\jfglzs`
   - `HKCU\Software\n`
9. 删除产品写入的 IFEO `Debugger=null`；
10. 执行：

    ```text
    msiexec /x {68142422-35DE-4908-8379-F6F388D7435A} /qn /norestart
    ```

11. 恢复 hosts、USB、防火墙、访问策略、浏览器策略。

### 5.4 从备份回滚

自动选择最新备份目录：

```text
%ProgramData%\JfglzsPatcher\backups\<时间戳>-<动作>\
```

流程：

1. 删除补丁 Run 项；
2. 导入全部 `reg-*.reg`；
3. 恢复 `hosts`；
4. 恢复 `EnableLUA`；
5. 恢复 `usbstor Start`；
6. 执行 `ipconfig /flushdns`。

注意：回滚恢复注册表、hosts 和策略，不会自动恢复已经被删除的产品文件。

### 5.5 验证状态

日志检查：

- `zmserv` 服务是否存在；
- `usbstor\Start`；
- `HKCU\Software\jfglzs`；
- `HKLM\Run\jfglzsn`；
- `HKLM\Run\prozs`；
- `HKLM\Run\JfglzsPatcher-Enforce`；
- `SafeBoot\Network`；
- `C:\Windows\jf`。

## 6. 开机守护原理

### 6.1 入口

`main.cpp` 解析命令行：

```text
JfglzsPatcher.exe --watch
```

如果存在 `--watch`，不显示窗口，直接进入 `RunWatchdog()`。

### 6.2 循环

`RunWatchdog()` 每 700 ms 执行一次，所有操作是幂等的：

1. 读取 `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\JfglzsPatcher\Installed`；
2. 不等于 1 时退出；
3. 停止/删除 `zmserv`；
4. 结束已知进程；
5. 删除产品 Run 项；
6. 恢复 `usbstor Start`；
7. 恢复浏览器策略。

因此即使产品被重新安装、Run 项被重新写入，只要补丁的 `Installed=1`，下一次循环会再次处理。

### 6.3 卸载时的停止

“卸载补丁”会：

```text
HKLM\Run\JfglzsPatcher-Enforce 删除
HKLM\SOFTWARE\Windows\CurrentVersion\JfglzsPatcher\Installed = 0
```

同时，卸载补丁会停止产品进程、删除产品 Run 项、清理隐藏 `.dat`/随机副本，并恢复 USB、防火墙、hosts、访问策略和浏览器策略。正在运行的 `--watch` 进程下一次检查后会退出。它不是永久常驻；只是开机时由 Run 启动。

## 7. 备份格式

每个备份目录包含：

```text
sc-zmserv.txt
sc-usbstor.txt
bcdedit.txt
enablelua.txt
usbstor-start.txt
snapshot.txt
hosts
hosts-bak
reg-1.reg ...
reg-22.reg
```

注册表备份包括：

- `usbstor`；
- `SafeBoot\Network`；
- `FirewallPolicy`；
- 64/32 位 `Run`；
- `Image File Execution Options`；
- `Keyboard Layout`；
- `HKLM\Policies`；
- `Tcpip6\Parameters`；
- `SHOWALL`；
- `HKCU\Software\jfglzs`；
- `HKCU\Software\n`；
- CMD/注册表工具/Explorer 策略；
- IE Zones；
- Chrome/Edge/Firefox 策略。

任何一项在系统中不存在时，`reg.exe export` 会被记录为失败，但不会中断主流程。

## 8. 安全设计

- 不调用产品 exe；
- 不加载产品 DLL；
- 不注册额外驱动；
- 不监听端口；
- 不下载远程内容；
- 不执行 `reg add` 之外的任意拼接命令；
- 删除文件前先检查名称类别；
- `Program Files*` 中随机名文件必须包含 `jfglzsn`、`przs` 或 `zmserv` 字符串才删除；
- 所有操作有日志；
- 所有破坏性操作有快照前缀。

## 9. 模块清单

| 文件 | 责任 |
|---|---|
| `main.cpp` | WWinMain、`--watch`、日志 UI 写入、进程初始化 |
| `Core.h/.cpp` | 路径、管理员检查、注册表、进程调用、编码转换 |
| `Backup.h/.cpp` | 备份和回滚 |
| `Patch.h/.cpp` | 安装/卸载补丁、暴力卸载、验证、守护 |
| `MainWindow.h/.cpp` | Win32 按钮窗口 |
| `app.rc` | 版本资源 |
| `build.ps1` | 编译脚本 |
| `dist/JfglzsPatcher.exe` | 构建产物 |

## 10. 使用流程

```text
右键 JfglzsPatcher.exe
   └─ 以管理员身份运行
        ├─ 安装补丁
        │    └─ 立即解除 + 注册 JfglzsPatcher-Enforce 开机项
        ├─ 验证状态
        │    └─ 查看 zmserv / usbstor / Run / C:\Windows\jf
        ├─ 卸载补丁
        │    └─ 立即停止产品/补丁守护 + 恢复系统正常策略 + 删除补丁开机项
        └─ 暴力卸载软件+残留
             └─ 删除产品文件、服务、注册表、隐藏副本和限制策略
```

## 11. 故障恢复

如果误操作：

1. 不要先删除 `%ProgramData%\JfglzsPatcher\backups`；
2. 重新运行本工具；
3. 点击“从备份回滚”；
4. 根据 `snapshot.txt` 和 `reg-*.reg` 核对恢复结果；
5. 如果产品文件已删除，从原始 `setup for win10win11.exe` / `disk1.cab` 重新解包；
6. 需要恢复原产品时，不要重新启用补丁 Run 项。

## 12. 已知限制

- 该工具针对 13.5 的文件名、服务名、注册表路径设计；
- 随机名副本只在符合已知命名规则和包含字符串时删除；
- `msiexec` 卸载只有在产品 MSI 已注册时才会成功；
- 如果当前账户无管理员权限，部分操作会失败并记录在日志；
- 如果原系统已有非该产品的同路径值，恢复时会重置为工具默认的安全值，建议从备份核对；
- 被删除的产品文件不会自动恢复。

## 13. 构建验证记录

已通过：

```text
g++ -std=c++17 -fsyntax-only -Wall -Wextra -municode -mwindows ...   exit=0
```

已生成：

```text
dist\JfglzsPatcher.exe
```

当前源码没有 C# 实现；C# 草稿目录已删除。

## 14. 致谢与许可

- [YaoMaoCat/OpenJFGLZS](https://github.com/YaoMaoCat/OpenJFGLZS)：学生机房管理助手 13.5 的公开逆向还原、行为梳理和文档分析，为本工程的服务、注册表、隐藏副本及解除流程提供交叉验证线索。
- 其仓库 LICENSE 为 MIT License，版权行：`Copyright (c) 2026 OpenJFGLZS contributors`；本工程保留了相应来源说明，并在 `LICENSE` 中沿用 MIT 许可。
- [jfglzs.com 官方安装说明](https://www.jfglzs.com/c1.html)：用于核对公开产品说明和安装背景。

本工程未把原产品的受版权二进制、驱动或原始源码打包进来；静态分析证据仅用于本地研究、授权环境中的故障恢复与清理。


