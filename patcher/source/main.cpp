#include "Core.h"
#include "Patch.h"
#include "MainWindow.h"
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <fstream>
#include <filesystem>

using namespace Patcher;
namespace fs = std::filesystem;

static std::wstring g_logFile;

static std::wstring NowText() {
    SYSTEMTIME t{};
    GetLocalTime(&t);
    wchar_t b[64];
    swprintf(b, 64, L"%04u-%02u-%02u %02u:%02u:%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return b;
}

static bool IsWatchMode() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool watch = false;
    for (int i = 1; i < argc; ++i) if (_wcsicmp(argv[i], L"--watch") == 0) watch = true;
    LocalFree(argv);
    return watch;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) {
    if (IsWatchMode()) {
        RunWatchdog();
        return 0;
    }

    g_logFile = ProgramDataDir() + L"\\JfglzsPatcher\\patcher.log";
    CreateDirectoryW((ProgramDataDir() + L"\\JfglzsPatcher").c_str(), nullptr);

    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);
    SetProcessDPIAware();

    LogFn logger = [](const std::wstring& text) {
        std::wstring line = L"[" + NowText() + L"] " + text + L"\r\n";
        std::wofstream f(fs::path(g_logFile), std::ios::app);
        f << line;
        if (HWND w = FindWindowW(L"JfglzsPatcherWindow", nullptr)) {
            HWND edit = GetDlgItem(w, 201);
            if (edit) {
                int len = GetWindowTextLengthW(edit);
                if (len > 1000000) SetWindowTextW(edit, L"");
                SendMessageW(edit, EM_SETSEL, len, len);
                SendMessageW(edit, EM_REPLACESEL, FALSE, (LPARAM)line.c_str());
            }
        }
    };

    HWND window = CreateMainWindow(instance, logger);
    if (!window) return 1;
    logger(L"Patcher 启动；管理员=" + std::wstring(IsAdmin() ? L"是" : L"否"));
    logger(L"工作目录: " + ExeDir());
    logger(L"不会执行被删除的产品程序。");
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
