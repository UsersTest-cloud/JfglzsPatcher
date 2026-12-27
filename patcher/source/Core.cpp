#include "Core.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>
#include <stdexcept>
#include <aclapi.h>

namespace Patcher {
const wchar_t* kRunName = L"JfglzsPatcher-Enforce";
const wchar_t* kPatchKey = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\JfglzsPatcher";
const wchar_t* kProductCode = L"{68142422-35DE-4908-8379-F6F388D7435A}";

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n);
    return out;
}

std::string WideToUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring Lower(std::wstring s) {
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return (wchar_t)towlower(c); });
    return s;
}

std::wstring WindowsError(DWORD code) {
    LPWSTR p = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, code, 0, (LPWSTR)&p, 0, nullptr);
    std::wstring s = p ? p : L"";
    if (p) LocalFree(p);
    return s;
}

std::wstring ExePath() {
    wchar_t b[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, b, MAX_PATH);
    return b;
}

std::wstring ExeDir() {
    std::wstring p = ExePath();
    size_t i = p.find_last_of(L"\\/");
    return i == std::wstring::npos ? L"." : p.substr(0, i);
}

std::wstring NowStamp() {
    SYSTEMTIME t{};
    GetLocalTime(&t);
    wchar_t b[64];
    swprintf(b, 64, L"%04u%02u%02u-%02u%02u%02u-%03u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    return b;
}

bool IsAdmin() {
    BOOL b = FALSE;
    SID_IDENTIFIER_AUTHORITY a = SECURITY_NT_AUTHORITY;
    PSID sid = nullptr;
    if (!AllocateAndInitializeSid(&a, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &sid)) return false;
    CheckTokenMembership(nullptr, sid, &b);
    FreeSid(sid);
    return b != FALSE;
}

bool ExistsFile(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool ExistsDir(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

void ClearAttributes(const std::wstring& p) {
    if (ExistsFile(p) || ExistsDir(p)) SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
}

std::wstring ProgramDataDir() {
    wchar_t b[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"ProgramData", b, MAX_PATH);
    return n ? std::wstring(b, n) : std::wstring(L"C:\\ProgramData");
}

std::wstring SystemDriveDir() {
    wchar_t b[MAX_PATH] = {};
    GetSystemDirectoryW(b, MAX_PATH);
    std::wstring p(b);
    size_t i = p.find(L':');
    return i == std::wstring::npos ? L"C:" : p.substr(0, i + 1);
}

std::wstring HostsPath() {
    wchar_t b[MAX_PATH] = {};
    GetSystemDirectoryW(b, MAX_PATH);
    return std::wstring(b) + L"\\drivers\\etc\\hosts";
}

std::wstring BackupRoot() { return ProgramDataDir() + L"\\JfglzsPatcher\\backups"; }

std::wstring HotkeyConfigPath() { return ProgramDataDir() + L"\\JfglzsPatcher\\hotkey.txt"; }

namespace fs = std::filesystem;

static const DWORD kDefaultHotkeyVk = 0x38;  // '8'

DWORD LoadHotkeyVk() {
    std::ifstream f{fs::path(HotkeyConfigPath()), std::ios::in};
    if (!f) return kDefaultHotkeyVk;
    std::string line;
    while (std::getline(f, line)) {
        // trim
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        size_t s = 0;
        while (s < line.size() && (line[s] == ' ' || line[s] == '\t')) ++s;
        std::string t = line.substr(s);
        const std::string pfx = "vk=";
        if (t.size() > pfx.size() && t.compare(0, pfx.size(), pfx) == 0) {
            char* end = nullptr;
            unsigned long v = strtoul(t.c_str() + pfx.size(), &end, 0);
            if (end && end != t.c_str() + pfx.size() && v >= 0x08 && v <= 0xFE) return (DWORD)v;
        }
    }
    return kDefaultHotkeyVk;
}

void SaveHotkeyVk(DWORD vk) {
    std::string dir = WideToUtf8(ProgramDataDir() + L"\\JfglzsPatcher");
    CreateDirectoryW((ProgramDataDir() + L"\\JfglzsPatcher").c_str(), nullptr);
    std::ofstream f(fs::path(HotkeyConfigPath()), std::ios::trunc);
    if (!f) return;
    char buf[64];
    snprintf(buf, sizeof(buf), "mod=0x0003\r\nvk=0x%02X\r\n", (unsigned)(vk & 0xFF));
    f << buf;
}

UINT LoadHotkeyMods() { return MOD_ALT; }

static std::wstring DecodeConsoleBytes(const std::string& bytes) {
    if (bytes.empty()) return {};
    int n = MultiByteToWideChar(CP_OEMCP, 0, bytes.data(), (int)bytes.size(), nullptr, 0);
    if (n <= 0) n = MultiByteToWideChar(CP_UTF8, 0, bytes.data(), (int)bytes.size(), nullptr, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(n > 0 ? CP_OEMCP : CP_UTF8, 0, bytes.data(), (int)bytes.size(), out.data(), n);
    return out;
}

bool RunProcess(const std::wstring& exe, const std::wstring& args, const LogFn& log,
                bool required, DWORD timeoutMs, std::wstring* captured) {
    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    HANDLE r = nullptr, w = nullptr;
    if (!CreatePipe(&r, &w, &sa, 0)) {
        std::wstring m = L"CreatePipe 失败: " + WindowsError();
        if (log) log(m);
        if (required) throw std::runtime_error(WideToUtf8(m));
        return false;
    }
    SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = w;
    si.hStdError = w;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    std::wstring command = L"\"" + exe + L"\" " + args;
    std::vector<wchar_t> cmd(command.begin(), command.end());
    cmd.push_back(L'\0');
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        std::wstring m = L"CreateProcess 失败 " + exe + L": " + WindowsError();
        CloseHandle(r); CloseHandle(w);
        if (log) log(m);
        if (required) throw std::runtime_error(WideToUtf8(m));
        return false;
    }
    CloseHandle(w);
    DWORD wait = WaitForSingleObject(pi.hProcess, timeoutMs);
    if (wait == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
        if (log) log(L"命令超时: " + exe + L" " + args);
        CloseHandle(r); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        if (required) throw std::runtime_error(WideToUtf8(L"command timeout"));
        return false;
    }
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    std::string bytes;
    char buf[2048];
    DWORD n = 0;
    while (ReadFile(r, buf, sizeof(buf), &n, nullptr) && n) bytes.append(buf, n);
    CloseHandle(r); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    std::wstring out = DecodeConsoleBytes(bytes);
    if (captured) *captured = out;
    if (!out.empty() && log) log(L"[" + exe + L"] " + out);
    if (code != 0) {
        std::wstring m = L"命令退出 " + std::to_wstring(code) + L": " + exe + L" " + args;
        if (log) log(m);
        if (required) throw std::runtime_error(WideToUtf8(m));
        return false;
    }
    return true;
}

bool RegKeyExists(HKEY root, const std::wstring& sub) {
    HKEY k = nullptr;
    LONG r = RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ, &k);
    if (k) RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

bool RegReadDword(HKEY root, const std::wstring& sub, const std::wstring& name, DWORD& value) {
    HKEY k = nullptr;
    LONG r = RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ, &k);
    if (r != ERROR_SUCCESS) return false;
    DWORD type = 0, size = sizeof(DWORD), tmp = 0;
    r = RegQueryValueExW(k, name.c_str(), nullptr, &type, (LPBYTE)&tmp, &size);
    RegCloseKey(k);
    if (r == ERROR_SUCCESS && type == REG_DWORD) { value = tmp; return true; }
    return false;
}

bool RegReadString(HKEY root, const std::wstring& sub, const std::wstring& name, std::wstring& value) {
    HKEY k = nullptr;
    LONG r = RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ, &k);
    if (r != ERROR_SUCCESS) return false;
    DWORD type = 0, size = 0;
    r = RegQueryValueExW(k, name.c_str(), nullptr, &type, nullptr, &size);
    if (r != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) { RegCloseKey(k); return false; }
    std::wstring tmp(size / sizeof(wchar_t), L'\0');
    r = RegQueryValueExW(k, name.c_str(), nullptr, &type, (LPBYTE)tmp.data(), &size);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS) return false;
    while (!tmp.empty() && tmp.back() == L'\0') tmp.pop_back();
    value = tmp;
    return true;
}

void RegWriteDword(HKEY root, const std::wstring& sub, const std::wstring& name, DWORD value) {
    HKEY k = nullptr;
    LONG r = RegCreateKeyExW(root, sub.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr);
    if (r != ERROR_SUCCESS) {
        // ACL 被 regini 改动时这里会失败；交给调用方的 RepairAcl 处理
        return;
    }
    RegSetValueExW(k, name.c_str(), 0, REG_DWORD, (LPBYTE)&value, sizeof(value));
    RegCloseKey(k);
}

void RegWriteString(HKEY root, const std::wstring& sub, const std::wstring& name, const std::wstring& value) {
    HKEY k = nullptr;
    if (RegCreateKeyExW(root, sub.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(k, name.c_str(), 0, REG_SZ, (LPBYTE)value.c_str(), (DWORD)((value.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(k);
    }
}

void RegDeleteValue(HKEY root, const std::wstring& sub, const std::wstring& name) {
    HKEY k = nullptr;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        RegDeleteValueW(k, name.c_str());
        RegCloseKey(k);
    }
}

void RegDeleteTree(HKEY root, const std::wstring& sub) { RegDeleteTreeW(root, sub.c_str()); }

// 产品用 regini 改过这些键的 ACL（HKLM\SOFTWARE [1 7 17] 等）。
// 以管理员身份重新打开并写入 DACL：授予 Administrators 完全控制，并去掉 DENY。
bool GrantRegKeyFullControl(HKEY root, const std::wstring& sub) {
    HKEY k = nullptr;
    LONG r = RegOpenKeyExW(root, sub.c_str(), 0, READ_CONTROL | WRITE_DAC, &k);
    if (r != ERROR_SUCCESS) return false;

    DWORD len = 0;
    r = RegGetKeySecurity(k, DACL_SECURITY_INFORMATION, nullptr, &len);
    bool ok = false;
    if (r == ERROR_INSUFFICIENT_BUFFER && len > 0) {
        std::vector<BYTE> buf(len);
        r = RegGetKeySecurity(k, DACL_SECURITY_INFORMATION, (PSECURITY_DESCRIPTOR)buf.data(), &len);
        if (r == ERROR_SUCCESS) {
            PACL oldDacl = nullptr;
            BOOL present = FALSE, defaulted = FALSE;
            if (GetSecurityDescriptorDacl((PSECURITY_DESCRIPTOR)buf.data(), &present, &oldDacl, &defaulted)) {
                SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
                PSID admins = nullptr;
                if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS,
                                             0, 0, 0, 0, 0, 0, &admins)) {
                    PEXPLICIT_ACCESS_W ea = nullptr;
                    ea = (PEXPLICIT_ACCESS_W)LocalAlloc(LMEM_ZEROINIT, sizeof(EXPLICIT_ACCESS_W));
                    if (ea) {
                        ea->grfAccessPermissions = GENERIC_ALL;
                        ea->grfAccessMode = GRANT_ACCESS;
                        ea->grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
                        ea->Trustee.TrusteeForm = TRUSTEE_IS_SID;
                        ea->Trustee.TrusteeType = TRUSTEE_IS_GROUP;
                        ea->Trustee.ptstrName = (LPWSTR)admins;
                        PACL newDacl = nullptr;
                        if (SetEntriesInAclW(1, ea, oldDacl, &newDacl) == ERROR_SUCCESS && newDacl) {
                            SECURITY_DESCRIPTOR nsd{};
                            if (InitializeSecurityDescriptor(&nsd, SECURITY_DESCRIPTOR_REVISION) &&
                                SetSecurityDescriptorDacl(&nsd, TRUE, newDacl, FALSE)) {
                                ok = (RegSetKeySecurity(k, DACL_SECURITY_INFORMATION, &nsd) == ERROR_SUCCESS);
                            }
                            LocalFree(newDacl);
                        }
                        LocalFree(ea);
                    }
                    FreeSid(admins);
                }
            }
        }
    }
    RegCloseKey(k);
    return ok;
}
}
