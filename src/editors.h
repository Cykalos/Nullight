#pragma once
#include "core.h"
#include <windows.h>
namespace nl {
bool editLayout(HWND owner,Config& config,const std::wstring& profileDirectory);
bool editColors(HWND owner,Config& config);
bool editPerformance(HWND owner,Config& config);
bool editDepth(HWND owner,Config& config);
// Opens each editor briefly and returns the controls whose text does not fit.
std::vector<std::wstring> editorTextOverflows(HWND owner,const Config& config);
}
