#include "Backup.h"
#include <filesystem>
#include <fstream>
#include <vector>
#include <algorithm>

namespace fs = std::filesystem;

namespace Patcher {
static void CopyFromTo(const std::wstring& src, const std::wstring& dst, const LogFn& log) {
    if (!ExistsFile(src)) return;
    try {
        fs::create_directories(fs::path(dst).parent_path());
        ClearAttributes(dst);
        if (!CopyFileW(src.c_str(), dst.c_str(), FALSE)) log(L"复制备份失败: " + src + L" -> " + dst);
    } catch (const std::exception& e) {
        log(L"复制备份异常: " + Utf8ToWide(e.what()));
    }
}

std::wstring CreateBackup(const std::wstring& reason, const LogFn& log) {
    std::wstring dir = BackupRoot() + L"\\" + NowStamp() + L"-" + reason;
    std::error_code ec;
    fs::create_directories(dir, ec);
    log(L"创建备份: " + dir);

    CopyFromTo(HostsPath(), dir + L"\\hosts", log);
    CopyFromTo(SystemDriveDir() + L"\\Windows\\System32\\drivers\\etc\\hosts-bak", dir + L"\\hosts-bak", log);

    const std::vector<std::pair<HKEY, std::wstring>> keys = {
        {HKEY_LOCAL_MACHINE, L"HKLM\\SYSTEM\\CurrentControlSet\\Services\\usbstor"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SYSTEM\\ControlSet001\\Services\\usbstor"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SYSTEM\\ControlSet002\\Services\\usbstor"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SYSTEM\\ControlSet003\\Services\\usbstor"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SYSTEM\\CurrentControlSet\\Control\\SafeBoot\\Network"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SYSTEM\\CurrentControlSet\\Services\\SharedAccess\\Parameters\\FirewallPolicy"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SYSTEM\\CurrentControlSet\\Control\\Keyboard Layout"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SOFTWARE\\Policies"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SYSTEM\\CurrentControlSet\\Services\\Tcpip6\\Parameters"},
        {HKEY_LOCAL_MACHINE, L"HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced\\Folder\\Hidden\\SHOWALL"},
        {HKEY_CURRENT_USER, L"HKCU\\Software\\jfglzs"},
        {HKEY_CURRENT_USER, L"HKCU\\Software\\n"},
        {HKEY_CURRENT_USER, L"HKCU\\Software\\Policies\\Microsoft\\Windows\\System"},
        {HKEY_CURRENT_USER, L"HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Policies"},
        {HKEY_CURRENT_USER, L"HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced"},
        {HKEY_CURRENT_USER, L"HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings\\Zones\\3"}
    };
    int idx = 0;
    for (const auto& key : keys) {
        std::wstring out = dir + L"\\reg-" + std::to_wstring(++idx) + L".reg";
        RunProcess(L"reg.exe", L"export \"" + key.second + L"\" \"" + out + L"\" /y", log, false, 15000);
    }

    DWORD lua = 1;
    RegReadDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System", L"EnableLUA", lua);
    std::ofstream fr(fs::path(dir) / "enablelua.txt");
    fr << lua;

    DWORD usb = 0;
    RegReadDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\usbstor", L"Start", usb);
    std::ofstream fu(fs::path(dir) / "usbstor-start.txt");
    fu << usb;

    std::ofstream fi(fs::path(dir) / "snapshot.txt");
    fi << WideToUtf8(L"created=" + NowStamp() + L"\nreason=" + reason);

    std::wstring captured;
    RunProcess(L"sc.exe", L"qc zmserv", log, false, 5000, &captured);
    if (!captured.empty()) {
        std::ofstream fs(fs::path(dir) / "sc-zmserv.txt");
        fs << WideToUtf8(captured);
    }
    RunProcess(L"sc.exe", L"qc usbstor", log, false, 5000, &captured);
    if (!captured.empty()) {
        std::ofstream fs(fs::path(dir) / "sc-usbstor.txt");
        fs << WideToUtf8(captured);
    }
    RunProcess(L"bcdedit.exe", L"/enum", log, false, 5000, &captured);
    if (!captured.empty()) {
        std::ofstream fs(fs::path(dir) / "bcdedit.txt");
        fs << WideToUtf8(captured);
    }
    return dir;
}

std::wstring LatestBackupDir() {
    std::vector<std::pair<std::wstring, std::wstring>> dirs;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(BackupRoot(), ec)) {
        if (e.is_directory()) dirs.push_back({e.path().wstring(), e.path().filename().wstring()});
    }
    std::sort(dirs.begin(), dirs.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    return dirs.empty() ? L"" : dirs.front().first;
}

void RestoreBackup(const std::wstring& dir, const LogFn& log) {
    if (dir.empty() || !ExistsDir(dir)) throw std::runtime_error("没有可用备份。");
    log(L"回滚: " + dir);

    std::vector<fs::path> regs;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        if (e.is_regular_file() && fs::is_directory(dir) && e.path().extension() == L".reg") regs.push_back(e.path());
    }
    std::sort(regs.begin(), regs.end(), [](const fs::path& a, const fs::path& b) { return a.wstring() < b.wstring(); });
    // 恢复前先修 ACL，否则 reg import 可能被 regini 改过的 DACL 拒绝
    for (auto sub : {L"SOFTWARE", L"SOFTWARE\\Microsoft\\Internet Explorer\\MAIN",
                     L"SYSTEM\\CurrentControlSet\\Control\\SafeBoot\\Network"})
        GrantRegKeyFullControl(HKEY_LOCAL_MACHINE, sub);
    GrantRegKeyFullControl(HKEY_CURRENT_USER, L"Software\\Microsoft\\Internet Explorer\\Main");
    for (const auto& r : regs) {
        RunProcess(L"reg.exe", L"import \"" + r.wstring() + L"\"", log, false, 20000);
    }

    std::wstring hostBackup = dir + L"\\hosts";
    if (ExistsFile(hostBackup)) {
        ClearAttributes(HostsPath());
        CopyFileW(hostBackup.c_str(), HostsPath().c_str(), FALSE);
        SetFileAttributesW(HostsPath().c_str(), FILE_ATTRIBUTE_NORMAL);
        log(L"hosts 已回滚");
    }

    std::ifstream fl(fs::path(dir) / "enablelua.txt", std::ios::in);
    DWORD lua = 1;
    if (fl >> lua) RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System", L"EnableLUA", lua);

    std::ifstream fu(fs::path(dir) / "usbstor-start.txt");
    DWORD usb = 3;
    if (fu >> usb) {
        auto keys = {L"SYSTEM\\CurrentControlSet\\Services\\usbstor", L"SYSTEM\\ControlSet001\\Services\\usbstor",
                     L"SYSTEM\\ControlSet002\\Services\\usbstor", L"SYSTEM\\ControlSet003\\Services\\usbstor"};
        for (auto k : keys) RegWriteDword(HKEY_LOCAL_MACHINE, k, L"Start", usb);
    }
    RunProcess(L"ipconfig.exe", L"/flushdns", log, false, 5000);
}
}
