#include "MainWindow.h"
#include "Patch.h"
#include "Backup.h"
#include <commctrl.h>
#include <shellapi.h>
#include <windows.h>
#include <string>
#include <stdexcept>

namespace Patcher {
static HWND g_window = nullptr;
static HWND g_status = nullptr;
static HWND g_log = nullptr;
static HWND g_buttons[8] = {};
static LogFn g_logger;
static DWORD g_currentVk = 0x38;

const UINT WM_APP_HOTKEY = WM_APP + 1;
static const int HOTKEY_ID = 0x4A46;

static const UINT WM_APP_ACTION_DONE = WM_APP + 2;
struct ActionCtx {
    std::wstring name;
    std::function<void()> action;
};
static ActionCtx* g_action = nullptr;

enum Command {
    CMD_INSTALL = 101,
    CMD_REMOVE_PATCH = 102,
    CMD_REMOVE_PRODUCT = 103,
    CMD_ROLLBACK = 104,
    CMD_VERIFY = 105,
    CMD_OPEN_LOG = 106,
    CMD_HOTKEY = 107
};

static std::wstring KeyNameFromVk(DWORD vk) {
    wchar_t name[64] = {};
    UINT scan = MapVirtualKeyW(vk, 0);
    if (scan && GetKeyNameTextW((LONG)(scan << 16), name, 64) > 0) return name;
    wchar_t b[16];
    swprintf(b, 16, L"0x%02X", (unsigned)vk);
    return b;
}

void ShowMainWindowToFront() {
    if (!g_window) return;
    ShowWindow(g_window, SW_SHOW);
    if (IsIconic(g_window)) ShowWindow(g_window, SW_RESTORE);
    SetForegroundWindow(g_window);
    BringWindowToTop(g_window);
    SetWindowPos(g_window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    SetWindowPos(g_window, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
}

void RegisterTempHotkey(HWND window) {
    UnregisterTempHotkey(window);
    g_currentVk = LoadHotkeyVk();
    if (!RegisterHotKey(window, HOTKEY_ID, LoadHotkeyMods(), g_currentVk)) {
        g_logger(L"临时热键注册失败: Alt+" + KeyNameFromVk(g_currentVk) + L" " + WindowsError());
    } else {
        g_logger(L"临时热键已注册: Alt+" + KeyNameFromVk(g_currentVk));
    }
}

void UnregisterTempHotkey(HWND window) {
    UnregisterHotKey(window, HOTKEY_ID);
}

struct HotkeyDlgState { wchar_t buf[32]; DWORD key; bool ok; };

static LRESULT CALLBACK HotkeyDlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    HotkeyDlgState* st = nullptr;
    if (msg == WM_INITDIALOG) {
        st = (HotkeyDlgState*)lp;
        SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)st);
        if (st) {
            if (st->buf[0]) SetDlgItemTextW(dlg, 1001, st->buf);
            SetFocus(GetDlgItem(dlg, 1001));
        }
        return TRUE;
    }
    st = (HotkeyDlgState*)GetWindowLongPtrW(dlg, GWLP_USERDATA);
    switch (msg) {
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            if (!st) { EndDialog(dlg, IDCANCEL); return 0; }
            wchar_t t[32] = {};
            GetDlgItemTextW(dlg, 1001, t, 32);
            if (!t[0]) { MessageBoxW(dlg, L"请输入主键字符。", L"热键", MB_ICONWARNING); return 0; }
            wchar_t c = t[0];
            DWORD vk = 0;
            if (c >= L'0' && c <= L'9') vk = (DWORD)c;
            else if (c >= L'a' && c <= L'z') vk = (DWORD)(c - L'a' + L'A');
            else if (c >= L'A' && c <= L'Z') vk = (DWORD)c;
            else { MessageBoxW(dlg, L"仅支持 0-9 或 A-Z。", L"热键", MB_ICONWARNING); return 0; }
            st->key = vk;
            st->ok = true;
            EndDialog(dlg, IDOK);
            return 0;
        }
        if (LOWORD(wp) == IDCANCEL) { EndDialog(dlg, IDCANCEL); return 0; }
        break;
    case WM_CLOSE:
        EndDialog(dlg, IDCANCEL);
        return 0;
    }
    return FALSE;
}

static void SetHotkeyFromDialog(HWND hwnd) {
    HotkeyDlgState st{};
    if (g_currentVk >= 0x30 && g_currentVk <= 0x39) st.buf[0] = (wchar_t)g_currentVk;
    else if (g_currentVk >= 0x41 && g_currentVk <= 0x5A) st.buf[0] = (wchar_t)g_currentVk;
    st.key = g_currentVk;
    st.ok = false;
    DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(2000), hwnd, HotkeyDlgProc, (LPARAM)&st);
    if (!st.ok) return;
    DWORD vk = st.key;
    g_currentVk = vk;
    SaveHotkeyVk(vk);
    RegisterTempHotkey(g_window);
    g_logger(L"热键已改为 Alt+" + KeyNameFromVk(vk));
}

void SetStatusText(HWND status, const std::wstring& text) {
    if (status) SetWindowTextW(status, text.c_str());
}

void OpenLogDirectory() {
    std::wstring dir = ProgramDataDir() + L"\\JfglzsPatcher";
    CreateDirectoryW(dir.c_str(), nullptr);
    ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

static void SetBusy(bool busy) {
    for (HWND b : g_buttons) if (b) EnableWindow(b, !busy);
    if (g_window) {
        HCURSOR c = LoadCursorW(nullptr, busy ? IDC_WAIT : IDC_ARROW);
        SetClassLongPtrW(g_window, GCLP_HCURSOR, (LONG_PTR)c);
        UpdateWindow(g_window);
    }
}

static void RunAction(const std::wstring& name, const std::function<void()>& action) {
    if (!IsAdmin()) {
        MessageBoxW(g_window, L"请右键本程序，选择“以管理员身份运行”。", APP_TITLE, MB_ICONWARNING);
        return;
    }
    SetBusy(true);
    SetStatusText(g_status, L"状态：" + name + L" 正在执行……");
    g_logger(name + L" 开始");
    try {
        action();
        SetStatusText(g_status, L"状态：" + name + L" 已完成");
        g_logger(name + L" 完成");
    } catch (const std::exception& e) {
        std::wstring msg = Utf8ToWide(e.what());
        g_logger(L"错误: " + msg);
        SetStatusText(g_status, L"状态：" + name + L" 失败");
        MessageBoxW(g_window, msg.c_str(), name.c_str(), MB_ICONERROR);
    } catch (...) {
        g_logger(L"错误: 未知异常");
        MessageBoxW(g_window, L"发生未知异常。", name.c_str(), MB_ICONERROR);
    }
    SetBusy(false);
}

// 卸载类动作放后台线程执行，主线程保持响应（msiexec 等会阻塞较久）。
static DWORD WINAPI ActionThreadProc(LPVOID param) {
    ActionCtx* ctx = (ActionCtx*)param;
    try {
        ctx->action();
    } catch (...) {
    }
    PostMessageW(g_window, WM_APP_ACTION_DONE, 0, (LPARAM)ctx);
    return 0;
}

static void RunActionAsync(const std::wstring& name, const std::function<void()>& action) {
    if (!IsAdmin()) {
        MessageBoxW(g_window, L"请右键本程序，选择“以管理员身份运行”。", APP_TITLE, MB_ICONWARNING);
        return;
    }
    if (g_action) {
        MessageBoxW(g_window, L"已有操作正在进行，请稍候。", APP_TITLE, MB_ICONINFORMATION);
        return;
    }
    SetBusy(true);
    SetStatusText(g_status, L"状态：" + name + L" 正在执行（后台）……");
    g_logger(name + L" 开始");
    ActionCtx* ctx = new ActionCtx{name, action};
    g_action = ctx;
    HANDLE h = CreateThread(nullptr, 0, ActionThreadProc, ctx, 0, nullptr);
    if (!h) {
        g_action = nullptr;
        delete ctx;
        SetBusy(false);
        SetStatusText(g_status, L"状态：无法启动线程");
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: {
        switch (LOWORD(wp)) {
        case CMD_INSTALL:
            RunAction(L"安装补丁", [&]() { InstallPatch(g_logger); });
            return 0;
        case CMD_REMOVE_PATCH:
            RunActionAsync(L"卸载补丁", [&]() { RemovePatch(g_logger); });
            return 0;
        case CMD_REMOVE_PRODUCT:
            if (MessageBoxW(hwnd, L"这将停止服务、结束进程、删除产品目录、注册表项并恢复限制设置。\n操作前会写入备份。继续？", L"确认暴力卸载", MB_YESNO | MB_ICONWARNING) == IDYES)
                RunActionAsync(L"暴力卸载软件", [&]() { RemoveProduct(g_logger); });
            return 0;
        case CMD_ROLLBACK:
            RunAction(L"回滚", [&]() { RollbackLatest(g_logger); });
            return 0;
        case CMD_VERIFY:
            RunAction(L"验证", [&]() { VerifyState(g_logger); });
            return 0;
        case CMD_OPEN_LOG:
            OpenLogDirectory();
            return 0;
        case CMD_HOTKEY: {
            SetHotkeyFromDialog(hwnd);
            std::wstring s = L"当前热键：Alt+" + KeyNameFromVk(g_currentVk);
            SetWindowTextW(GetDlgItem(g_window, 202), s.c_str());
            return 0;
        }
        }
        break;
    }
    case WM_HOTKEY:
        if (wp == HOTKEY_ID) {
            SetStatusText(g_status, L"状态：热键触发，正在临时关闭……");
            g_logger(L"热键 Alt+" + KeyNameFromVk(g_currentVk) + L" 触发，开始临时关闭");
            try {
                TempDisable(g_logger);
                SetStatusText(g_status, L"状态：临时关闭完成（重启后恢复）");
            } catch (...) {
                g_logger(L"临时关闭异常");
            }
            ShowMainWindowToFront();
            return 0;
        }
        break;
    case WM_APP_ACTION_DONE: {
        ActionCtx* ctx = (ActionCtx*)lp;
        if (ctx) {
            SetStatusText(g_status, L"状态：" + ctx->name + L" 已完成");
            g_logger(ctx->name + L" 完成");
            delete ctx;
        }
        g_action = nullptr;
        SetBusy(false);
        return 0;
    }
    case WM_SIZE:
        if (g_log) {
            MoveWindow(g_log, 18, 190, LOWORD(lp) - 36, HIWORD(lp) - 208, TRUE);
        }
        break;
    case WM_DESTROY:
        UnregisterTempHotkey(hwnd);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void AddButton(HWND parent, int id, const std::wstring& text, int x, int y, int w, HFONT font) {
    HWND h = CreateWindowW(L"BUTTON", text.c_str(), WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                           x, y, w, 32, parent, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(h, WM_SETFONT, (WPARAM)font, TRUE);
    g_buttons[id - CMD_INSTALL] = h;
}

HWND CreateMainWindow(HINSTANCE instance, const LogFn& log) {
    g_logger = log;
    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"JfglzsPatcherWindow";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    RegisterClassW(&wc);

    g_window = CreateWindowExW(0, wc.lpszClassName, APP_TITLE,
                               WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
                               820, 600, nullptr, nullptr, instance, nullptr);
    if (!g_window) return nullptr;

    HFONT ui = CreateFontW(18, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    HFONT uiBold = CreateFontW(26, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    HFONT mono = CreateFontW(18, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");

    HWND title = CreateWindowW(L"STATIC", L"学生机房管理助手 13.5 解除补丁",
                               WS_CHILD | WS_VISIBLE, 18, 12, 700, 36, g_window, nullptr, instance, nullptr);
    SendMessageW(title, WM_SETFONT, (WPARAM)uiBold, TRUE);

    g_status = CreateWindowW(L"STATIC", L"请右键以管理员身份运行。所有操作都会写入日志。",
                             WS_CHILD | WS_VISIBLE | SS_SUNKEN, 18, 52, 760, 48, g_window,
                             (HMENU)200, instance, nullptr);
    SendMessageW(g_status, WM_SETFONT, (WPARAM)ui, TRUE);

    AddButton(g_window, CMD_INSTALL, L"安装补丁（开机自动解除）", 18, 110, 230, ui);
    AddButton(g_window, CMD_REMOVE_PATCH, L"卸载补丁（恢复系统）", 258, 110, 210, ui);
    AddButton(g_window, CMD_REMOVE_PRODUCT, L"暴力卸载软件+残留", 478, 110, 230, ui);
    AddButton(g_window, CMD_ROLLBACK, L"从备份回滚", 18, 150, 150, ui);
    AddButton(g_window, CMD_VERIFY, L"验证状态", 178, 150, 150, ui);
    AddButton(g_window, CMD_OPEN_LOG, L"打开日志目录", 338, 150, 180, ui);
    AddButton(g_window, CMD_HOTKEY, L"设置热键", 528, 150, 150, ui);
    HWND hk = CreateWindowW(L"STATIC", L"当前热键：Alt+8", WS_CHILD | WS_VISIBLE,
                            700, 158, 96, 20, g_window, (HMENU)202, instance, nullptr);
    SendMessageW(hk, WM_SETFONT, (WPARAM)ui, TRUE);

    g_log = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
                            18, 196, 760, 320, g_window, (HMENU)201, instance, nullptr);
    SendMessageW(g_log, WM_SETFONT, (WPARAM)mono, TRUE);

    SetStatusText(g_status, std::wstring(L"管理员：") + (IsAdmin() ? L"是" : L"否（请以管理员身份运行）"));
    g_currentVk = LoadHotkeyVk();
    RegisterTempHotkey(g_window);
    return g_window;
}
}
