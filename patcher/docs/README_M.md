# README_M — 学生机房管理助手 13.5 机制分析

本文件单独记录原软件“学生机房管理助手 13.5”（ZM 软件工作室）的安装结构、限制机制、服务/驱动、通信、配置、持久化和解除点。它不说明 patcher 的 GUI，patcher 使用说明见 `README.md`。

## 1. 静态分析对象与证据边界

### 1.1 本次样本

| 对象 | 说明 |
|---|---|
| `setup for win10win11.exe` | 主安装器，大小 `11997643` |
| `setup for win10win11.exe` SHA-256 | `45E12B2465D5E8B855104A3DBC4D286EFF35889BFE8DA0234F2570468BB54828` |
| `学生机房管理助手win10.msi` | MSI 数据库，大小 `858112` |
| `学生机房管理助手win7.msi` | 另一版本 MSI，大小 `849920` |
| `disk1.cab` | 安装器内嵌/引用的实际载荷 |
| `app_payload/` | 从 CAB 解出的产品程序与资源 |
| `public_ref/` | 公开还原仓库，用于交叉验证，不视作原始字节本身 |

### 1.2 安装器格式

`setup for win10win11.exe` 是 Advanced Installer 的 `ADVINSTSFX` 启动器。文件末尾有：

```text
ADVINSTSFX
```

尾部目录包含三份载荷：

| 名称 | SFX 偏移 | 大小 | 说明 |
|---|---:|---:|---|
| `学生机房管理助手.msi` | `418816` | `858112` | MSI 数据库 |
| `disk1.cab` | `1276928` | `10719895` | CAB 文件容器 |
| `学生机房管理助手.ini` | `11996823` | `608` | 安装器配置 |

目录中的 `TransformFlag=2` 表示前 `min(512, size)` 字节需要 XOR `0xFF`。还原后：

- MSI 头为 `d0 cf 11 e0 a1 b1 1a e1`；
- CAB 头为 `MSCF`；
- INI 为 UTF-16LE。

两个单独提供的 MSI 没有内嵌 `MSCF` 或 `7z` 数据；`Media` 表只引用外部 `disk1.cab`，因此实际文件来自 setup 启动器中的 CAB。

## 2. MSI 安装数据库

### 2.1 产品属性

来自 MSI Property 表和 [msi_tables.txt](<D:/Win11Desktop/zmjfglzs/analysis/raw/msi_tables.txt>)：

```text
ProductName       = 学生机房管理助手
ProductVersion    = 13.5
Manufacturer      = ZM软件工作室
ProductCode       = {68142422-35DE-4908-8379-F6F388D7435A}
UpgradeCode       = {889304E1-D8E4-48D2-ABC5-0F12B934A7F6}
ARPURLINFOABOUT   = www.jfglzs.com
ARPNOMODIFY       = 1
ALLUSERS          = 1
ProductLanguage   = 2052
RUNAPPLICATION    = 1
EnableUserControl = 1
AI_APP_FILE       = [#set.exe]
```

### 2.2 默认目录

```text
APPDIR          = TARGETDIR\.
zy_Dir          = APPDIR\zy
wallpaper_Dir   = APPDIR\wallpaper
SHORTCUTDIR     = TARGETDIR
DesktopFolder   = TARGETDIR
```

运行时主要安装目录由 MSI `APPDIR` 决定，通常对应产品安装目录。

Advanced Installer 解压目录属性：

```text
AI_EXE_EXTRACTION_FOLDER =
[AppDataFolder]ZM软件工作室\学生机房管理助手 13.5\install
```

### 2.3 写入安装器信息

MSI 写入：

```text
HKLM\Software\ZM软件工作室\学生机房管理助手\Version = [ProductVersion]
HKLM\Software\ZM软件工作室\学生机房管理助手\Path     = [APPDIR]
HKLM\Software\Caphyon\Advanced Installer\LZMA\
    {ProductCode}\{ProductVersion}\AI_ExePath
```

### 2.4 快捷方式

- 卸载快捷方式：`msiexec.exe /x {ProductCode}`；
- 设置中心：`set.exe`；
- 桌面和开始菜单：`about.exe`。

### 2.5 安装动作

关键自定义动作：

```text
AI_ResolveKnownFolders
AI_STORE_LOCATION
AI_ExtractFiles       -> Prereq.dll!ExtractSourceFiles
InstallFiles
AI_ExtractLzma        -> lzmaextractor.dll!ExtractLZMAFiles
WriteRegistryValues
CreateShortcuts
AI_LaunchApp          -> aicustact.dll!LaunchApp
```

`InstallExecuteSequence` 中卸载动作 `uninstall.exe` 的条件：

```text
Installed AND (REMOVE = "ALL" OR AI_INSTALL_MODE = "Remove")
```

`InstallServices` 位于序列 `5800`，`StartServices` 位于 `5850`。但 MSI 没有标准的 `ServiceInstall` 表记录；产品服务由 `set.exe` 运行时处理。

## 3. 文件清单

`disk1.cab` 解出的 32 个文件如下。

### 3.1 核心程序

| 文件 | 大小 | 运行形态/用途 |
|---|---:|---|
| `set.exe` | 240128 | .NET Framework，设置中心/策略初始化 |
| `about.exe` | 427520 | .NET Framework，托盘/管理控制台 |
| `jfglzsn.exe` | 197120 | .NET Framework，主监控 |
| `przs.exe` | 247808 | .NET Framework，下载防护/持久化 |
| `zmserv.exe` | 93184 | .NET Framework，Windows 服务 |
| `uninstall.exe` | 136704 | .NET Framework，卸载/恢复 |
| `regini.exe` | 33792 | 原生程序，注册表 ACL |
| `zy.exe` | 24576 | 原生 VB6 启动器，主页锁定辅助 |

### 3.2 浏览器相关伪装程序

```text
exe
exe_1
exe_3
exe_4
exe_5
X.exe
Firefox.exe
GoogleChrome.exe
QQ.exe
MicrosoftEdge.exe
```

它们本身多是伪装成浏览器名称的可执行文件，不是浏览器本体。公开还原项目记录它们是浏览器主页锁定小程序：隐藏窗口后，按注册表或约定路径启动真实浏览器，并把主页参数指向 `www.zmyxl2008.com`。

`HKEY_LOCAL_MACHINE\SOFTWARE\...` 的浏览器路径规划、浏览器快捷方式修复逻辑与这些 zy 小程序配合使用。

### 3.3 配置与资源

```text
regqx.ini
regqxoff.ini
hmd_local.txt
hosts
yl.wav
huifu.wav
InternetExplore.lnk
url
_www.jfglzs.com.jpg
_www.jfglzs.com.jpg_1
_www.jfglzs.com.jpg_2
_www.jfglzs.com.jpg_3
_www.jfglzs.com.jpg_4
_www.jfglzs.com.jpg_5
```

其中：

- `regqx.ini`：regini ACL 名单；
- `regqxoff.ini`：regini 放开名单；
- `hmd_local.txt`：本地 hosts 黑名单；
- `yl.wav`、`huifu.wav`：不是音频，实际是 UTF-16LE `.reg` 文本；
- 图片：壁纸。

## 4. 隐藏复制和持久化

### 4.1 `C:\Windows\jf`

`set.exe` 创建：

```text
C:\Windows\jf
C:\Windows\jf\jfglzsn.dat
C:\Windows\jf\przs.dat
C:\Windows\jf\zmserv.dat
```

这是 `jfglzsn` 的恢复源，复制自：

```text
安装目录\jfglzsn.exe
安装目录\przs.exe
安装目录\zmserv.exe
```

目录和 `.dat` 都设置：

```text
Hidden
System
```

公开源码证据：

- [Set/Forms/Form1.cs:1836](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Forms/Form1.cs#L1836>)
- [Set/Forms/Form1.cs:1837](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Forms/Form1.cs#L1837>)
- [Set/Forms/Form1.cs:1838](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Forms/Form1.cs#L1838>)
- [Set/Forms/Form1.cs:1839](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Forms/Form1.cs#L1839>)

### 4.2 Run 项

```text
HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Run\prozs
HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Run\jfglzsn
HKLM\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Run\prozs
HKLM\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Run\jfglzsn
```

默认指向安装目录中的 `przs.exe` 和 `jfglzsn.exe`。

证据：

- [Set/Forms/Form1.cs:1615](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Forms/Form1.cs#L1615>)
- [Set/Forms/Form1.cs:1616](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Forms/Form1.cs#L1616>)

### 4.3 随机名副本

主程序会生成随机名可执行副本，常见位置：

```text
C:\Program Files (x86)\<随机目录>\
C:\Program Files (x86)\\<随机名>.exe
```

随机名通常取 ASCII 字符 `f` 到 `o` 的 4—5 个字符组合，并按日期/随机数生成。它们是反清理持久化的一部分。

### 4.4 计划任务

对 CAB、MSI 和公开还原业务源码的检查中，未发现：

```text
schtasks
Schedule.Service
TaskScheduler COM
任务 XML
```

因此这批载荷没有清晰的自有计划任务。如果目标机器发现随机任务，应视为其他残留/衍生物，不由本产品的静态安装表直接证明。

## 5. 服务与驱动

### 5.1 定论：没有独立内核驱动 `.sys`

CAB 中没有任何 `.sys` 文件。已解出的载荷也只有 EXE、DLL 形态的系统运行库/程序，没有产品自己的内核驱动。

因此：

```text
zmserv.sys       未发现
przs.sys         未发现
jfglzsn.sys      未发现
```

`jfglzsn`、`przs`、`zmserv` 都是 .NET Framework 程序，不是内核驱动。

### 5.2 产品服务：`zmserv`

`set.exe` 执行：

```bat
sc create zmserv binPath= "<安装目录>\zmserv.exe" start= auto
sc failure zmserv actions= reboot/60000/reboot/60000/reboot/60000 reset= 300
```

证据：

- [Set/Forms/Form1.cs:1656](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Forms/Form1.cs#L1656>)
- [Set/Forms/Form1.cs:1658](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Forms/Form1.cs#L1658>)

服务行为：

- 约每 5 秒检查主程序；
- 守护 `jfglzsn` 和随机名副本；
- 连续约 16 次，即约 80 秒，未发现主程序时：
  - `RtlAdjustPrivilege(19, 1, 0, ref x)`；
  - `NtShutdownSystem(2)`；
  - 备用 `shutdown /s /f /t 0`。

证据：

- [Zmserv/ProcessMonitorService.cs:177](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Zmserv/ProcessMonitorService.cs#L177>)
- [Zmserv/ProcessMonitorService.cs:182](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Zmserv/ProcessMonitorService.cs#L182>)
- [Zmserv/ProcessMonitorService.cs:213](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Zmserv/ProcessMonitorService.cs#L213>)

### 5.3 系统服务

产品会检查/启动：

```text
tdfilefilter
tdnetfilter
```

它们是极域电子教室的服务，不是该机房管理助手自己的服务。产品通过 `ServiceController` 监控它们；如果它们不是运行状态，可能报警、重启或触发自我保护流程。

### 5.4 防火墙服务

产品修改 Windows Firewall 的 `SharedAccess` 参数，并要求关闭：

```text
EnableFirewall = 0
```

这是修改系统服务策略，不是安装自有驱动。

## 6. 配置和密码

### 6.1 主配置

```text
HKCU\Software\jfglzs
```

设置项包括：

| 值 | 典型含义 |
|---|---|
| `dzjs` | 电子教室程序路径/名称 |
| `usb_jianche` | USB 检查 |
| `shadu_jianche` | 杀毒程序检查 |
| `cmd_jianche` | CMD 限制 |
| `win_jian` | 锁屏保护 |
| `bianhao` | 机房编号/标识 |
| `games_jianche` | 小游戏检查 |
| `xiazai` | 下载限制 |
| `gaowei` | 高危模式 |
| `zcb` | 自动保护/注册表保护档位 |
| `zhuye` | 线上黑名单域名 |
| `n2` | 解锁/密码相关值 |

### 6.2 密码

明文不直接保存。哈希：

```text
SHA256(UTF8(明文 + "bfdshgs"))
```

存储为十六进制字符串：

```text
HKCU\Software\n
```

公开还原源码对应位置：

- [Set/Core/CallbackAdvisor.cs:59](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Core/CallbackAdvisor.cs#L59>)
- [Set/Core/CallbackAdvisor.cs:65](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Core/CallbackAdvisor.cs#L65>)
- [Jfglzsn/Core/ComposerStub.cs:79](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Jfglzsn/Core/ComposerStub.cs#L79>)
- [Przs/Core/Val.cs:86](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Przs/Core/Val.cs#L86>)

## 7. 限制机制

### 7.1 WMI 进程监听

`jfglzsn.exe` 使用：

```text
__InstanceCreationEvent
TargetInstance ISA 'Win32_Process'
```

监听新进程创建：

- 读取 PID；
- 读取进程文件路径；
- 读取版本信息的 ProductName、FileDescription；
- 匹配进程名/窗口标题/描述；
- 命中后杀进程；
- 严重等级会删除文件或显示全屏警告。

证据：

- [Jfglzsn/Forms/Form1.cs:1213](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Jfglzsn/Forms/Form1.cs#L1213>)
- [Jfglzsn/Forms/Form1.cs:1228](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Jfglzsn/Forms/Form1.cs#L1228>)
- [Jfglzsn/Forms/Form1.cs:1774](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Jfglzsn/Forms/Form1.cs#L1774>)

这是**用户态 WMI 进程枚举**，不是内核回调，也不是 `.NET` 注入 Hook。

### 7.2 任务管理器和管理工具

启动时尝试结束：

```text
taskmgr
```

并在不同位置设置：

```text
HKCU\Software\Policies\Microsoft\Windows\System\DisableCMD
HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\System\DisableRegistryTools
HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer\NoRun
```

可能导致：

- CMD 被禁用；
- 注册表编辑器被禁用；
- 运行对话框被禁用；
- 任务管理器进程被杀；
- Explorer 上下文菜单被隐藏。

### 7.3 鼠标、键盘和窗口

P/Invoke 集合表明其使用：

```text
ClipCursor
BlockInput
keybd_event
ShowWindow
SetForegroundWindow
GetForegroundWindow
GetWindowTextA
GetWindowThreadProcessId
CloseHandle
```

结合全屏 WinForms 窗体形成操作锁定。它们都是用户态 Win32 API。

REA 对样本的托管边界证据：

- `set.exe`: `ev_4ab1ef965cb828d4b8df9c3ecec8ba8e0ffe203a5b56bfcc1e5221acc3379c3a`
- `jfglzsn.exe`: `ev_9e67bf3a56712de280ff8510d6223af908f85db46220f51c563e7ce350aaa85c`
- `zmserv.exe`: `ev_0698aac65df1211265263786b2cd05a6190f6b2e006e0811a5e07559b48f140f`
- `przs.exe`: `ev_cc9defcd9838e5526172a57f707781c2cc1d9693e56c90b01d48aeae2bfac00d`

### 7.4 USB 限制

服务注册表：

```text
HKLM\SYSTEM\CurrentControlSet\Services\usbstor\Start
HKLM\SYSTEM\ControlSet001\Services\usbstor\Start
HKLM\SYSTEM\ControlSet002\Services\usbstor\Start
HKLM\SYSTEM\ControlSet003\Services\usbstor\Start
```

典型值：

```text
3 = 手动启动
4 = 禁用
```

`jfglzsn` 每 5 秒检查 `usbstor`，如果发现 `Start=3`，会写回 `4`。

证据：

- [Jfglzsn/Forms/Form1.cs:977](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Jfglzsn/Forms/Form1.cs#L977>)
- [Jfglzsn/Forms/Form1.cs:1003](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Jfglzsn/Forms/Form1.cs#L1003>)
- [Set/Forms/Form1.cs:1598](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Forms/Form1.cs#L1598>)

### 7.5 安全模式限制

`set.exe` 删除：

```text
HKLM\SYSTEM\CurrentControlSet\Control\SafeBoot\Network
```

证据：

- [Set/Forms/Form1.cs:1634](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Forms/Form1.cs#L1634>)

并且 `regqx.ini` 包含：

```text
HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\SafeBoot\Network [1 7 17]
```

因此它不仅删除键，还改变注册表 ACL。

### 7.6 BCD 和安全入口

产品运行：

```bat
cmd /c bcdedit /set {bootmgr} displaybootmenu no
```

证据：

- [Set/Forms/Form1.cs:1637](<D:/Win11Desktop/zmjfglzs/references/OpenJFGLZS/public_ref/src/Set/Forms/Form1.cs#L1637>)

`yl.wav` 还写入 IFEO `Debugger=null`，其中包括：

```text
sidebar.exe
Chess.exe
FreeCell.exe
Hearts.exe
Minesweeper.exe
PurblePlace.exe
Mahjong.exe
SpiderSolitaire.exe
bckgzm.exe
chkrzm.exe
shvlzm.exe
Solitaire.exe
winmine.exe
Magnify.exe
sethc.exe
```

这些键使部分系统程序/辅助入口无法正常启动。

### 7.7 键盘映射

`yl.wav` 中是：

```text
HKLM\SYSTEM\CurrentControlSet\Control\Keyboard Layout
Scancode Map = 00,00,00,00,00,00,00,00,03,00,00,00,00,00,5b,e0,00,00,5c,e0,00,00,00,00
```

`huifu.wav` 中恢复为全零扫描码映射。

### 7.8 防火墙和 hosts

防火墙：

```text
netsh advfirewall set allprofiles state off
```

以及：

```text
HKLM\SYSTEM\CurrentControlSet\Services\SharedAccess\Parameters\FirewallPolicy\
    StandardProfile\EnableFirewall = 0
    PublicProfile\EnableFirewall = 0
    DomainProfile\EnableFirewall = 0
```

hosts 黑名单：

- `hmd_local.txt`；
- 通过 `http://<zhuye>/hmd_net.txt` 下载的线上名单；
- 写入 `C:\Windows\System32\drivers\etc\hosts`；
- 追加 `127.0.0.1 域名`；
- 在成功写入后设置 hosts 为只读、隐藏、系统属性。

### 7.9 浏览器策略

包括：

```text
HKCU\Software\Microsoft\Windows\CurrentVersion\Internet Settings\Zones\3
    1803
    2200
HKCU\Software\Policies\Microsoft\Internet Explorer\Restrictions\NoBrowserSaveAs
HKLM\SOFTWARE\Policies\Microsoft\Edge
    DownloadRestrictions
    SaveAs
    DeveloperToolsAvailability
HKLM\SOFTWARE\Policies\Google\Chrome
    DownloadRestrictions
    SaveAs
    DeveloperToolsAvailability
HKLM\SOFTWARE\Policies\Mozilla\Firefox
    DisableDownloads
    BlockAboutDownloads
    DeveloperToolsAvailability
```

### 7.10 自恢复

`jfglzsn` 每 3 秒检查：

- 密码哈希；
- `HKLM\Run\prozs`；
- `HKLM\Run\jfglzsn`。

发现不一致时重写或报警。每 5 秒检查 USB；每 13 秒检查防火墙；每 16 秒检查电子教室状态。

因此解除必须优先停止服务的守护链，不能只删除一个注册表值。

## 8. 通信

### 8.1 没有固定的教师端协议

静态分析没有发现：

```text
TcpListener
UdpClient
固定端口监听
NamedPipeServer
自有 TCP 协议
```

本软件主要是本机限制工具，不是自行实现教师端远程控制的客户端。

### 8.2 HTTP 黑名单下载

使用 `WebClient` 下载：

```text
http://<zhuye>/hmd_net.txt
```

默认：

```text
HKCU\Software\jfglzs\zhuye = www.zmyxl2008.com
```

`set.exe` 和 `jfglzsn.exe` 都有 `IsPortOpen` 检查，典型例：

```text
IsPortOpen("www.baidu.com", 443)
```

这些是联网探测，不是教师端鉴权协议。

### 8.3 极域电子教室

`tdfilefilter`、`tdnetfilter` 服务及其通信属于极域电子教室自身；机房管理助手只是监控、尝试启动或守护它们，不能把极域的协议算作本软件自有协议。

## 9. regini 与注册表 ACL

`regqx.ini`：

```text
HKEY_LOCAL_MACHINE\SOFTWARE [1 7 17]
HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Internet Explorer\MAIN [1 7 17]
HKEY_CURRENT_USER\Software\Microsoft\Internet Explorer\Main [1 7 17]
HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\SafeBoot\Network [1 7 17]
```

`regqxoff.ini`：

```text
HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Internet Explorer\MAIN [2 8 19]
```

`set.exe` 以：

```text
regini.exe regqx.ini
```

执行。这会影响：

- HKLM\SOFTWARE；
- IE 注册表；
- HKCU IE；
- SafeBoot\Network。

这解释了为什么只删除键或只导入普通 `.reg` 可能失败：需要处理权限/ACL。

## 10. yl.wav 和 huifu.wav 的实际内容

### 10.1 yl.wav

实际为 UTF-16LE 注册表脚本，包含：

```text
HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\System
    EnableLUA = 0
    HideFastUserSwitching = 1

HKEY_CLASSES_ROOT\*\shell\runas
HKEY_CLASSES_ROOT\exefile\shell\runas2
HKEY_CLASSES_ROOT\Directory\shell\runas

HKLM\SOFTWARE\Policies\Microsoft\Internet Explorer\Main
HKCU\Software\Microsoft\Internet Explorer\Main
HKLM\SOFTWARE\Microsoft\Internet Explorer\MAIN
HKLM\SOFTWARE\Software\Microsoft\Internet Explorer\Main
HKLM\SOFTWARE\Wow6432Node\Baidu\BaiduProtect\LockIEStartPage
HKLM\SOFTWARE\Wow6432Node\Software\Microsoft\Internet Explorer\Main
HKLM\SYSTEM\CurrentControlSet\Control\Keyboard Layout
HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer
HKLM\SOFTWARE\Policies\Microsoft\WindowsStore
```

还写入多个 IFEO `Debugger=null`。

### 10.2 huifu.wav

实际为 UTF-16LE 注册表脚本：

```text
HKLM\SYSTEM\CurrentControlSet\Control\Keyboard Layout
Scancode Map = 全零
```

用于恢复键盘映射。

## 11. 解除点汇总

### 11.1 用户态可以处理

- WMI 进程监控；
- 快捷键/鼠标/键盘锁；
- 全屏警告窗体；
- 任务管理器进程黑名单；
- 产品 Run 项；
- `HKCU\Software\jfglzs`；
- `HKCU\Software\n`；
- hosts；
- 浏览器策略；
- 产品自己的目录和 `.dat`；
- 随机名副本。

### 11.2 需要管理员/服务层

- 停止/删除 `zmserv`；
- 修改 `HKLM`；
- 修改 `usbstor`；
- 修改 SafeBoot；
- 清理 IFEO；
- 修改 Windows 防火墙；
- 清理 BCD；
- 清理产品服务注册；
- 处理 ACL。

### 11.3 不需要自研内核驱动

静态证据未发现产品驱动 `.sys`，因此解除器可以完全在用户态实现，不需要写内核驱动或加载内核回调。

## 12. 原始软件与公开资料的差异提示

公开仓库 `YaoMaoCat/OpenJFGLZS` 是逆向还原/整理源码，适合用来交叉核对机制，但不应盲信：

- 原始二进制有 Reactor 保护，REA 给出的是托管边界和部分元数据；
- 公开源码中的行号和函数名是还原后的命名，不等于原始二进制符号；
- 产品版本字段中有些组件仍显示旧版本号，如 `jfglzsn.exe` 汇编版本 `10.2.0.0`，不能仅凭单文件版本判定整体版本；
- 某些 `yl.wav` 注册表脚本是故意隐藏在 .wav 文件中的文本，不代表有音频行为。

## 13. REA 证据索引

| 项目 | 证据 ID |
|---|---|
| `set.exe` P/Invoke 边界 | `ev_4ab1ef965cb828d4b8df9c3ecec8ba8e0ffe203a5b56bfcc1e5221acc3379c3a` |
| `zmserv.exe` P/Invoke 边界 | `ev_0698aac65df1211265263786b2cd05a6190f6b2e006e0811a5e07559b48f140f` |
| `jfglzsn.exe` P/Invoke 边界 | `ev_9e67bf3a56712de280ff8510d6223af908f85db46220f51c563e7ce350aaa85c` |
| `przs.exe` P/Invoke 边界 | `ev_cc9defcd9838e5526172a57f707781c2cc1d9693e56c90b01d48aeae2bfac00d` |
| `zy.exe` 字符串 | `ev_e0753805d17c38a4788665ae0179151e0dc6ef7dcc632f2a65a0de9c45caa5aa` |
| `zy.exe` 原生分析 | `ev_6f14cf721601bf871f5870f7e80d453782ba105251323e63231dcb08efd7b83e` |
| `zy.exe` 调用图 | `ev_4b92535c83a506e1677e6e5e4f51b1010bf4297d4b66b031c978727f56e8cdc4` |
| 当前 C++ patcher PE 检查 | 以最终构建的 SHA-256 `87A0CB2DC01CD8FFB3A8F94D82CD821278D6205F885197695ACE8C3BCDF6D6C4` 和 `Get-FileHash` 结果为准 |

## 14. 最终结论

关于 patcher 的“卸载补丁”：它不执行产品的完全卸载，而是停止本补丁守护、产品进程/服务/自启，清除隐藏自恢复入口并恢复系统正常策略。产品主体文件由“暴力卸载软件+残留”删除。

教师/机房管理助手 13.5 的锁定不是内核驱动式锁定。更准确的描述是：

```text
WMI + 定时器 + Win32 用户态 API + 隐藏副本 + Run 项 + Windows 服务 + 系统策略 + 注册表 ACL
```

它的“强制”和“自保”来自：

1. `zmserv` 服务监控主程序；
2. 主程序周期性恢复 USB、Run、密码和防火墙；
3. 隐藏 `.dat` 和随机名副本；
4. 用户态杀进程、锁屏、锁鼠标、模拟输入；
5. 系统注册表策略、hosts、BCD、SafeBoot、IFEO；
6. 失守后的 `NtShutdownSystem`/`shutdown`。

因此解除的原则是：

> 先停止守护服务；清理所有持久化入口；恢复系统层策略和 ACL；再删除隐藏副本与产品文件；最后验证重启后的状态。

## 15. 致谢与许可

- [YaoMaoCat/OpenJFGLZS](https://github.com/YaoMaoCat/OpenJFGLZS)：学生机房管理助手 13.5 的公开逆向还原、行为梳理和文档分析，为本工程对服务、注册表、隐藏副本及解除流程的交叉验证提供线索。
- 其仓库 LICENSE 为 MIT License，版权行：`Copyright (c) 2026 OpenJFGLZS contributors`；本工程保留来源说明，并在 `LICENSE` 中沿用 MIT 许可。
- [jfglzs.com 官方安装说明](https://www.jfglzs.com/c1.html)：用于核对公开产品说明和安装背景。

本工程未把原产品的受版权二进制、驱动或原始源码打包进来；静态分析证据仅用于本地研究、授权环境中的故障恢复与清理。



