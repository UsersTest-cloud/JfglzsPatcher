#pragma once
#include "Core.h"

namespace Patcher {
std::wstring CreateBackup(const std::wstring& reason, const LogFn& log);
std::wstring LatestBackupDir();
void RestoreBackup(const std::wstring& backupDir, const LogFn& log);
}
