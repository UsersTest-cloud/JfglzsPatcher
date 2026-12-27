#pragma once
#include <windows.h>
#include "Core.h"

namespace Patcher {
inline const wchar_t* APP_TITLE = L"JfglzsPatcher 13.5";
HWND CreateMainWindow(HINSTANCE instance, const Patcher::LogFn& log);
void SetStatusText(HWND status, const std::wstring& text);
void OpenLogDirectory();

void ShowMainWindowToFront();
void RegisterTempHotkey(HWND window);
void UnregisterTempHotkey(HWND window);
void CreateHotkeyDialog();
}
