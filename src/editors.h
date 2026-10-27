#pragma once
#include "core.h"
#include <windows.h>
namespace nl {
bool editLayout(HWND owner,Config& config,const std::wstring& profileDirectory);
bool editColors(HWND owner,Config& config);
bool editPerformance(HWND owner,Config& config);
bool editDepth(HWND owner,Config& config);
}
