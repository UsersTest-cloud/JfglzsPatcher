#pragma once
#include "Core.h"

namespace Patcher {
void InstallPatch(const LogFn& log);
void RemovePatch(const LogFn& log);
void RemoveProduct(const LogFn& log);
void RollbackLatest(const LogFn& log);
void VerifyState(const LogFn& log);
void RunWatchdog();
void TempDisable(const LogFn& log);
// 在独立线程里执行 msiexec /x；返回线程句柄（由调用方 CloseHandle）
HANDLE StartMsiexecThread(const LogFn& log);
}
