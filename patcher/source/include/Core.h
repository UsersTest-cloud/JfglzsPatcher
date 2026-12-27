#pragma once
#include <windows.h>
#include <string>
#include <functional>

namespace Patcher {
using LogFn = std::function<void(const std::wstring&)>;

extern const wchar_t* kRunName;
extern const wchar_t* kPatchKey;
extern const wchar_t* kProductCode;

std::wstring Utf8ToWide(const std::string& s);
std::string WideToUtf8(const std::wstring& s);
std::wstring Lower(std::wstring s);
std::wstring WindowsError(DWORD code = GetLastError());
std::wstring ExePath();
std::wstring ExeDir();
std::wstring NowStamp();
bool IsAdmin();
bool ExistsFile(const std::wstring& path);
bool ExistsDir(const std::wstring& path);
void ClearAttributes(const std::wstring& path);
std::wstring ProgramDataDir();
std::wstring SystemDriveDir();
std::wstring HostsPath();
std::wstring BackupRoot();

std::wstring HotkeyConfigPath();
DWORD LoadHotkeyVk();
UINT LoadHotkeyMods();
void SaveHotkeyVk(DWORD vk);

bool RunProcess(const std::wstring& exe, const std::wstring& args, const LogFn& log,
                bool required = false, DWORD timeoutMs = 15000, std::wstring* captured = nullptr);

bool RegKeyExists(HKEY root, const std::wstring& sub);
bool GrantRegKeyFullControl(HKEY root, const std::wstring& sub);
bool RegReadDword(HKEY root, const std::wstring& sub, const std::wstring& name, DWORD& value);
bool RegReadString(HKEY root, const std::wstring& sub, const std::wstring& name, std::wstring& value);
void RegWriteDword(HKEY root, const std::wstring& sub, const std::wstring& name, DWORD value);
void RegWriteString(HKEY root, const std::wstring& sub, const std::wstring& name, const std::wstring& value);
void RegDeleteValue(HKEY root, const std::wstring& sub, const std::wstring& name);
void RegDeleteTree(HKEY root, const std::wstring& sub);
}
