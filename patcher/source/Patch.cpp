#include "Patch.h"
#include "Backup.h"
#include <tlhelp32.h>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <vector>
#include <stdexcept>

namespace fs = std::filesystem;

namespace Patcher {

static const wchar_t* RunKey64 = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* RunKey32 = L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* UsbKey = L"SYSTEM\\CurrentControlSet\\Services\\usbstor";

static bool ContainsText(const std::wstring& p, const std::string& needle) {
    std::ifstream f(fs::path(p), std::ios::binary);
    if (!f) return false;
    std::string data((std::istreambuf_iterator<char>(f)), {});
    return data.find(needle) != std::string::npos;
}

static bool IsRandomProcessStem(const std::wstring& s) {
    // 产品随机名为 f~o 的 4~5 个小写字母
    return s.size() >= 4 && s.size() <= 5 &&
           std::all_of(s.begin(), s.end(), [](wchar_t c) { return c >= L'f' && c <= L'o'; });
}

static void KillProcesses(const LogFn& log) {
    const std::vector<std::wstring> names = {L"jfglzsn.exe", L"przs.exe", L"about.exe", L"set.exe", L"zy.exe", L"zmserv.exe"};
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            bool match = false;
            for (const auto& n : names) if (_wcsicmp(pe.szExeFile, n.c_str()) == 0) { match = true; break; }
            if (!match) {
                // 随机名副本进程（f~o 4~5 个字母，如 fdoo.exe）
                std::wstring stem = pe.szExeFile;
                size_t dot = stem.find_last_of(L'.');
                if (dot != std::wstring::npos) stem = stem.substr(0, dot);
                if (IsRandomProcessStem(stem)) match = true;
            }
            if (!match) continue;
            HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
            if (h) {
                if (TerminateProcess(h, 1)) log(L"结束进程: " + std::wstring(pe.szExeFile) + L" pid=" + std::to_wstring(pe.th32ProcessID));
                CloseHandle(h);
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

static void StopDeleteService(const LogFn& log) {
    RunProcess(L"sc.exe", L"stop zmserv", log, false, 8000);
    RunProcess(L"sc.exe", L"config zmserv start= disabled", log, false, 5000);
    RunProcess(L"sc.exe", L"delete zmserv", log, false, 8000);
}

static void DeleteProductRun(const LogFn& log) {
    for (auto sub : {RunKey64, RunKey32}) {
        RegDeleteValue(HKEY_LOCAL_MACHINE, sub, L"prozs");
        RegDeleteValue(HKEY_LOCAL_MACHINE, sub, L"jfglzsn");
    }
    log(L"已删除产品 Run 项 (64/32 位)");
}

static std::wstring WindowsDir() { wchar_t b[MAX_PATH] = {}; GetWindowsDirectoryW(b, MAX_PATH); return b; }

static void DeleteHiddenBackup(const LogFn& log) {
    std::wstring d = WindowsDir() + L"\\jf";
    if (!ExistsDir(d)) return;
    ClearAttributes(d);
    std::error_code ec;
    for (const auto& e : fs::recursive_directory_iterator(d, ec)) ClearAttributes(e.path().wstring());
    fs::remove_all(d, ec);
    log(L"已删除隐藏备份: " + d);
}

static bool IsRandomStem(const std::wstring& s) {
    return s.size() >= 4 && std::all_of(s.begin(), s.end(), [](wchar_t c) { return c >= L'f' && c <= L'o'; });
}

static void DeleteRandomCopies(const LogFn& log) {
    std::vector<std::wstring> roots;
    wchar_t buf[MAX_PATH];
    if (GetEnvironmentVariableW(L"ProgramFiles(x86)", buf, MAX_PATH)) roots.push_back(buf);
    if (GetEnvironmentVariableW(L"ProgramFiles", buf, MAX_PATH)) roots.push_back(buf);
    for (const auto& root : roots) {
        std::error_code ec;
        if (!ExistsDir(root)) continue;
        for (const auto& e : fs::directory_iterator(root, ec)) {
            if (e.is_directory() && IsRandomStem(e.path().filename().wstring())) {
                bool marked = false;
                std::error_code rec;
                for (const auto& f : fs::directory_iterator(e.path(), rec)) {
                    if (f.is_regular_file() && (ContainsText(f.path().wstring(), "jfglzsn") ||
                                                ContainsText(f.path().wstring(), "przs") ||
                                                ContainsText(f.path().wstring(), "zmserv"))) {
                        marked = true;
                        break;
                    }
                }
                if (marked) {
                    ClearAttributes(e.path().wstring());
                    for (const auto& f : fs::recursive_directory_iterator(e.path(), rec)) ClearAttributes(f.path().wstring());
                    fs::remove_all(e.path(), rec);
                    log(L"已删除随机副本目录: " + e.path().wstring());
                }
            } else if (e.is_regular_file() && IsRandomStem(e.path().stem().wstring()) &&
                       (ContainsText(e.path().wstring(), "jfglzsn") ||
                        ContainsText(e.path().wstring(), "przs") ||
                        ContainsText(e.path().wstring(), "zmserv"))) {
                ClearAttributes(e.path().wstring());
                std::error_code re;
                fs::remove(e.path(), re);
                log(L"已删除随机副本: " + e.path().wstring());
            }
        }
    }
}

static void RestoreHostsFromBackup(const std::wstring& backup, const LogFn& log) {
    std::wstring bak = backup + L"\\hosts";
    if (!ExistsFile(bak)) { log(L"备份不含 hosts，保留当前 hosts"); return; }
    ClearAttributes(HostsPath());
    if (CopyFileW(bak.c_str(), HostsPath().c_str(), FALSE)) {
        SetFileAttributesW(HostsPath().c_str(), FILE_ATTRIBUTE_NORMAL);
        log(L"hosts 已从备份恢复");
    } else log(L"hosts 恢复失败: " + WindowsError());
    RunProcess(L"ipconfig.exe", L"/flushdns", log, false, 5000);
}

namespace {
struct MsiexecCtx {
    LogFn log;
    std::wstring code;
};
DWORD WINAPI MsiexecThreadProc(LPVOID param) {
    MsiexecCtx* ctx = (MsiexecCtx*)param;
    ctx->log(L"msiexec 后台开始: /x " + ctx->code);
    RunProcess(L"msiexec.exe", L"/x " + ctx->code + L" /qn /norestart", ctx->log, false, 60000);
    ctx->log(L"msiexec 后台结束");
    delete ctx;
    return 0;
}
}

HANDLE StartMsiexecThread(const LogFn& log) {
    MsiexecCtx* ctx = new MsiexecCtx{log, std::wstring(kProductCode)};
    HANDLE h = CreateThread(nullptr, 0, MsiexecThreadProc, ctx, 0, nullptr);
    if (!h) delete ctx;
    return h;
}

static void RepairAcl(const LogFn& log) {
    // regini 改过 ACL 的键：HKLM\SOFTWARE / IE / SafeBoot\Network
    struct Target { HKEY root; const wchar_t* sub; };
    const Target targets[] = {
        {HKEY_LOCAL_MACHINE, L"SOFTWARE"},
        {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Internet Explorer\\MAIN"},
        {HKEY_CURRENT_USER, L"Software\\Microsoft\\Internet Explorer\\Main"},
        {HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\SafeBoot\\Network"},
    };
    int ok = 0;
    for (const auto& t : targets) {
        if (GrantRegKeyFullControl(t.root, t.sub)) ++ok;
    }
    log(L"已修复注册表 ACL（HKLM\\SOFTWARE / IE / SafeBoot\\Network）成功 " + std::to_wstring(ok) + L"/4");
}

static void RestoreAccess(const LogFn& log) {
    RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System", L"EnableLUA", 1);
    RegDeleteValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System", L"HideFastUserSwitching");
    RegWriteDword(HKEY_CURRENT_USER, L"Software\\Policies\\Microsoft\\Windows\\System", L"DisableCMD", 0);
    RegWriteDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\System", L"DisableRegistryTools", 0);
    RegWriteDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\System", L"DisableLockWorkstation", 0);
    for (auto n : {L"NoRun", L"NoFolderOptions", L"NoTrayContextMenu"})
        RegWriteDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer", n, 0);
    RegDeleteValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Keyboard Layout", L"Scancode Map");
    RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\Tcpip6\\Parameters", L"DisabledComponents", 0);
    RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced\\Folder\\Hidden\\SHOWALL", L"CheckedValue", 1);
    log(L"已恢复 UAC/CMD/注册表工具/锁屏/键盘映射/IPv6 访问策略");
}

static void RestoreUsb(const LogFn& log) {
    for (auto k : {UsbKey, L"SYSTEM\\ControlSet001\\Services\\usbstor", L"SYSTEM\\ControlSet002\\Services\\usbstor", L"SYSTEM\\ControlSet003\\Services\\usbstor"})
        RegWriteDword(HKEY_LOCAL_MACHINE, k, L"Start", 3);
    RunProcess(L"sc.exe", L"config usbstor start= demand", log, false, 5000);
    log(L"已恢复 usbstor Start=3");
}

static void RestoreNetwork(const LogFn& log) {
    RunProcess(L"netsh.exe", L"advfirewall set allprofiles state on", log, false, 10000);
    for (auto p : {L"StandardProfile", L"PublicProfile", L"DomainProfile"})
        RegWriteDword(HKEY_LOCAL_MACHINE, std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\SharedAccess\\Parameters\\FirewallPolicy\\") + p, L"EnableFirewall", 1);
    log(L"已恢复防火墙");
}

static void RestoreBrowserPolicies(const LogFn& log) {
    RegWriteDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings\\Zones\\3", L"1803", 0);
    RegWriteDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings\\Zones\\3", L"2200", 0);
    RegWriteDword(HKEY_CURRENT_USER, L"Software\\Policies\\Microsoft\\Internet Explorer\\Restrictions", L"NoBrowserSaveAs", 0);
    for (auto k : {L"SOFTWARE\\Policies\\Microsoft\\Edge", L"SOFTWARE\\Policies\\Google\\Chrome"}) {
        RegWriteDword(HKEY_LOCAL_MACHINE, k, L"DownloadRestrictions", 0);
        RegWriteDword(HKEY_LOCAL_MACHINE, k, L"SaveAs", 1);
        RegWriteDword(HKEY_LOCAL_MACHINE, k, L"DeveloperToolsAvailability", 0);
    }
    RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Edge", L"AllowSurfGame", 1);
    RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Google\\Chrome", L"AllowDinosaurEasterEgg", 1);
    RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Mozilla\\Firefox", L"DisableDownloads", 0);
    RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Mozilla\\Firefox", L"BlockAboutDownloads", 0);
    RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Mozilla\\Firefox", L"DeveloperToolsAvailability", 0);
    log(L"已恢复浏览器下载/开发者工具策略");
}

// 产品通过 yl.wav 的注册表脚本删过这些 runas 右键菜单键（运行/以管理员身份运行入口）。
// 恢复它们，否则用户无法再“以管理员身份运行”补丁。
static void RestoreRunAsMenu(const LogFn& log) {
    // HKCR\*\shell\runas -> command: "runas"
    struct Entry { const wchar_t* key; const wchar_t* icon; const wchar_t* command; };
    const Entry entries[] = {
        {L"*\\shell\\runas", nullptr, L"\"%1\" %*"},
        {L"exefile\\shell\\runas2", nullptr, L"\"%1\" %*"},
        {L"Directory\\shell\\runas", nullptr, L"\"%V\""},
    };
    int fixed = 0;
    for (const auto& e : entries) {
        HKEY k = nullptr;
        if (RegCreateKeyExW(HKEY_CLASSES_ROOT, e.key, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
            const wchar_t label[] = L"runas";
            RegSetValueExW(k, nullptr, 0, REG_SZ, (LPBYTE)label, (DWORD)(sizeof(label)));
            const wchar_t empty[] = L"";
            RegSetValueExW(k, L"hasLUAShield", 0, REG_SZ, (LPBYTE)empty, (DWORD)(sizeof(empty)));
            RegCloseKey(k);
            ++fixed;
        }
        std::wstring cmdKey = std::wstring(e.key) + L"\\command";
        RegWriteString(HKEY_CLASSES_ROOT, cmdKey, L"", e.command);
        RegWriteDword(HKEY_CLASSES_ROOT, std::wstring(e.key), L"NoOpen", 0);
    }
    log(L"已恢复 runas/runas2 右键菜单键 " + std::to_wstring(fixed) + L"/3");
}

static void DeleteIFEO(const LogFn& log) {
    for (auto n : {L"sidebar.exe", L"Chess.exe", L"FreeCell.exe", L"Hearts.exe", L"Minesweeper.exe", L"PurblePlace.exe", L"Mahjong.exe", L"SpiderSolitaire.exe", L"bckgzm.exe", L"chkrzm.exe", L"shvlzm.exe", L"Solitaire.exe", L"winmine.exe", L"winmine", L"Magnify.exe", L"sethc.exe", L"taskmgr.exe", L"taskkill.exe", L"route.exe"}) {
        std::wstring p = std::wstring(L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\") + n;
        std::wstring debugger;
        if (RegReadString(HKEY_LOCAL_MACHINE, p, L"Debugger", debugger) && Lower(debugger) == L"null")
            RegDeleteValue(HKEY_LOCAL_MACHINE, p, L"Debugger");
    }
    log(L"已清理 IFEO Debugger=null 项");
}

static void DeleteDirectories(const LogFn& log) {
    std::vector<std::wstring> dirs = {WindowsDir() + L"\\jf"};
    wchar_t b[MAX_PATH];
    if (GetEnvironmentVariableW(L"ProgramFiles(x86)", b, MAX_PATH)) dirs.push_back(std::wstring(b) + L"\\ZM软件工作室");
    dirs.push_back(ProgramDataDir() + L"\\ZM软件工作室");
    for (const auto& d : dirs) {
        if (!ExistsDir(d)) continue;
        ClearAttributes(d);
        std::error_code ec;
        for (const auto& e : fs::recursive_directory_iterator(d, ec)) ClearAttributes(e.path().wstring());
        fs::remove_all(d, ec);
        log(L"删除目录: " + d);
    }
}

static void DeleteProductKeys(const LogFn& log) {
    RegDeleteTree(HKEY_LOCAL_MACHINE, L"SOFTWARE\\ZM软件工作室\\学生机房管理助手");
    RegDeleteTree(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Caphyon\\Advanced Installer\\LZMA\\{68142422-35DE-4908-8379-F6F388D7435A}");
    RegDeleteTree(HKEY_CURRENT_USER, L"Software\\jfglzs");
    RegDeleteValue(HKEY_CURRENT_USER, L"Software", L"n");
    log(L"已删除产品注册表键");
}

static void SetPatchState(bool installed, const LogFn& log) {
    RegWriteDword(HKEY_LOCAL_MACHINE, kPatchKey, L"Installed", installed ? 1 : 0);
    if (installed) {
        std::wstring command = L"\"" + ExePath() + L"\" --watch";
        RegWriteString(HKEY_LOCAL_MACHINE, kPatchKey, L"Command", command);
        RegWriteString(HKEY_LOCAL_MACHINE, RunKey64, kRunName, command);
        log(L"已写入补丁开机启动: " + command);
    } else {
        RegDeleteValue(HKEY_LOCAL_MACHINE, RunKey64, kRunName);
        log(L"已移除补丁开机启动");
    }
}

void InstallPatch(const LogFn& log) {
    log(L"=== 安装补丁 ===");
    std::wstring backup = CreateBackup(L"install", log);
    StopDeleteService(log);
    KillProcesses(log);
    DeleteProductRun(log);
    DeleteHiddenBackup(log);
    DeleteRandomCopies(log);
    RepairAcl(log);
    RestoreRunAsMenu(log);
    DeleteProductKeys(log);
    RestoreHostsFromBackup(backup, log);
    RestoreAccess(log);
    RestoreUsb(log);
    RestoreNetwork(log);
    RestoreBrowserPolicies(log);
    SetPatchState(true, log);
    log(L"安装完成。备份: " + backup);
}

void RemovePatch(const LogFn& log) {
    log(L"=== 卸载补丁：停止对抗并恢复系统正常状态 ===");
    std::wstring backup = CreateBackup(L"remove_patch", log);
    SetPatchState(false, log);
    StopDeleteService(log);
    KillProcesses(log);
    DeleteProductRun(log);
    DeleteHiddenBackup(log);
    DeleteRandomCopies(log);
    RepairAcl(log);
    RestoreRunAsMenu(log);
    RestoreHostsFromBackup(backup, log);
    RestoreAccess(log);
    RestoreUsb(log);
    RestoreNetwork(log);
    RestoreBrowserPolicies(log);
    log(L"补丁已卸载：产品进程/自启已停止，系统访问、USB、防火墙、hosts 和浏览器策略已恢复。产品文件保留。");
}

void RemoveProduct(const LogFn& log) {
    log(L"=== 暴力卸载软件 ===");
    std::wstring backup = CreateBackup(L"remove_product", log);
    SetPatchState(false, log);
    StopDeleteService(log);
    KillProcesses(log);
    DeleteProductRun(log);
    DeleteHiddenBackup(log);
    DeleteRandomCopies(log);
    RepairAcl(log);
    RestoreRunAsMenu(log);
    DeleteDirectories(log);
    RestoreHostsFromBackup(backup, log);
    RestoreAccess(log);
    RestoreUsb(log);
    RestoreNetwork(log);
    RestoreBrowserPolicies(log);
    DeleteProductKeys(log);
    DeleteIFEO(log);
    HANDLE h = StartMsiexecThread(log);
    if (h) CloseHandle(h);
    log(L"暴力卸载完成（MSI 卸载在后台执行）。备份: " + backup);
}

void RollbackLatest(const LogFn& log) {
    std::wstring b = LatestBackupDir();
    if (b.empty()) throw std::runtime_error("没有可用备份。");
    SetPatchState(false, log);
    RestoreBackup(b, log);
    log(L"回滚完成: " + b + L"（被删除的产品文件需手工从其他备份恢复）");
}

void VerifyState(const LogFn& log) {
    log(L"=== 状态检查 ===");
    log(std::wstring(L"zmserv: ") + (RegKeyExists(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\zmserv") ? L"存在" : L"不存在"));
    DWORD usb = 0;
    bool ok = RegReadDword(HKEY_LOCAL_MACHINE, UsbKey, L"Start", usb);
    log(std::wstring(L"usbstor Start: ") + (ok ? std::to_wstring(usb) : L"缺失"));
    log(std::wstring(L"HKCU\\Software\\jfglzs: ") + (RegKeyExists(HKEY_CURRENT_USER, L"Software\\jfglzs") ? L"存在" : L"不存在"));
    std::wstring v;
    bool exists = RegReadString(HKEY_LOCAL_MACHINE, RunKey64, L"jfglzsn", v);
    log(std::wstring(L"Run\\jfglzsn: ") + (exists ? L"存在" : L"不存在"));
    exists = RegReadString(HKEY_LOCAL_MACHINE, RunKey64, L"prozs", v);
    log(std::wstring(L"Run\\prozs: ") + (exists ? L"存在" : L"不存在"));
    exists = RegReadString(HKEY_LOCAL_MACHINE, RunKey64, kRunName, v);
    log(std::wstring(L"补丁开机项: ") + (exists ? v : L"不存在"));
    log(std::wstring(L"SafeBoot\\Network: ") + (RegKeyExists(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\SafeBoot\\Network") ? L"存在" : L"不存在"));
    log(std::wstring(L"C:\\Windows\\jf: ") + (ExistsDir(WindowsDir() + L"\\jf") ? L"存在" : L"不存在"));
}

void TempDisable(const LogFn& log) {
    log(L"=== 临时关闭（不删除 Run 项、不改策略、不写持久项）===");
    for (int round = 0; round < 6; ++round) {
        StopDeleteService(log);
        KillProcesses(log);
        // 产品会从隐藏副本/随机副本自恢复，隔一点时间再杀一轮，直到稳定
        if (round < 5) Sleep(400);
    }
    log(L"已临时关闭产品进程与服务（含随机名副本）；Run 项与策略保持不变，重启后恢复。");
}

void RunWatchdog() {
    for (;;) {
        Sleep(700);
        DWORD installed = 0;
        if (!RegReadDword(HKEY_LOCAL_MACHINE, kPatchKey, L"Installed", installed) || installed == 0) return;
        const LogFn none = [](const std::wstring&) {};
        StopDeleteService(none);
        KillProcesses(none);
        DeleteProductRun(none);
        RestoreUsb(none);
        RestoreBrowserPolicies(none);
    }
}
}
