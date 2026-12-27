# JfglzsPatcher 13.5 更新说明

## 2026-12-27（语义修正）

- “卸载补丁”重新定义为：停止产品相关进程/服务与自启、清除隐藏自恢复入口、恢复系统访问策略；重启后补丁不再开机对抗。
- “卸载补丁”保留产品主体文件，不执行 MSI 产品卸载；要删除产品文件应使用“暴力卸载软件+残留”。
- 新增“卸载补丁”动作内的产品 Run 项、隐藏副本、随机副本清理和 hosts/USB/防火墙/浏览器策略恢复。

- 将初始 C# 草稿完全移除，改为 C++17 / Win32 多模块实现。
- 拆分模块：
  - `main.cpp`：窗口启动、`--watch`、日志入口；
  - `Core.cpp`：注册表、进程、编码、路径和管理员权限；
  - `Backup.cpp`：快照、回滚；
  - `Patch.cpp`：补丁安装、补丁卸载、暴力卸载、验证和守护；
  - `MainWindow.cpp`：Win32 界面。
- 新增 `build.ps1`、`app.rc` 和可执行产物。
- 新增两个详细文档：`README.md`（patcher）和 `README_M.md`（原软件机制）。
- 安装补丁后的开机项为 `JfglzsPatcher-Enforce`，运行参数 `--watch`。
- 卸载补丁会停止产品进程、删除产品 Run 项、清理隐藏 `.dat`/随机副本，并恢复系统访问策略；删除补丁开机项后重启不再开机对抗。
- 暴力卸载会删除产品文件、服务、Run 项、注册表、隐藏 `.dat`、随机副本，并恢复系统访问策略。
- 所有破坏性按钮在动作前创建 `%ProgramData%\JfglzsPatcher\backups` 时间戳备份。

最终 C++ 构建 SHA-256（13.5 初版）：

```text
87A0CB2DC01CD8FFB3A8F94D82CD821278D6205F885197695ACE8C3BCDF6D6C4
```

## 2026-12-27（临时热键 + release 伪装包）

- 新增全局热键 **Alt+8**：patcher 主窗口打开期间注册；按下后立即执行“临时关闭”，并把主窗口激活到前台。
- 新增 `TempDisable()`：只停止 `zmserv` 服务、结束 `jfglzsn`/`przs`/`about`/`set`/`zy` 进程；**不删除产品 Run 项、不改系统策略、不写持久项**，重启后恢复。
- 热键可自定义：主窗口新增“设置热键”按钮与 `hotkey.rc` 对话框（Alt+0~9 / Alt+A~Z），配置写入 `%ProgramData%\JfglzsPatcher\hotkey.txt`（`vk=0x38` 为默认 8）。
- 新增 release 图片伪装包：`binary\JfglzsPatcher-13.5-Packed.jpg`，实为 AES-256 加密 ZIP（密码 `123`），内含 `JfglzsPatcher.exe` 与一张图片；改后缀为 `.zip`、输入密码 `123` 解压即可。
- `build.ps1` 新增编译 `hotkey.rc` → `hotkey.res`，并与 `app.res` 一起链接。
- 修复“设置热键”点击无反应：此前 `hotkey.res` 编译后未重新链接进 EXE，`.rsrc` 里没有 DIALOG 资源；同时为 `hotkey.rc` 添加 `#pragma code_page(65001)` 防止中文乱码。
- 修复设置热键点“确定”后崩溃（0xc0000005）：`HotkeyDlgProc` 原先在 `WM_NCCREATE` 里取 `lpCreateParams`，但 `DialogBoxParamW` 的参数是通过 `WM_INITDIALOG` 的 `lParam` 传入的，导致 `GWLP_USERDATA` 为空指针；改为在 `WM_INITDIALOG` 保存状态。
- 修复“安装后要重启才生效”：产品用 `regini` 改过 `HKLM\SOFTWARE`、IE、`SafeBoot\Network` 的注册表 ACL，补丁写策略被静默拒绝。新增 `GrantRegKeyFullControl()` + `RepairAcl()`，在安装/卸载/暴力卸载/回滚前先修 ACL。
- 恢复被产品删除的 `runas`/`runas2` 右键菜单键（`RestoreRunAsMenu()`）。
- `cmd.exe /c bcdedit /enum` 改为直接 `bcdedit.exe /enum`（`cmd` 被 `DisableCMD=1` 禁用）。
- 暴力卸载的 `msiexec /x` 放到后台线程（`StartMsiexecThread()`），不再阻塞主线程；卸载补丁/暴力卸载改为 `RunActionAsync()` 后台执行，主界面继续响应。
- 重新生成 release 图片伪装包（含新 EXE）并覆盖上传。
- 火绒等杀毒软件可能误报（改注册表 ACL、写 runas 键属于敏感行为）。请在火绒“信任区”里把 `JfglzsPatcher.exe` 加入白名单，或暂时关闭防护后再运行。
- 最新构建 SHA-256：

```text
8CBB1EE53B6E6FBAF407211AD23138658CEDF794D24A8871F9CA298325292F6A
```


## 文档许可更新

- README.md、README_M.md、README_INDEX.md 已追加公开逆向分析来源致谢。
- 依据参考项目 YaoMaoCat/OpenJFGLZS 的 MIT LICENSE，本项目采用 MIT License，并保留其版权和来源说明。
- 新增项目根目录 LICENSE。


