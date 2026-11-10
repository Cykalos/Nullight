#pragma once
#include "effects.h"
#include <windows.h>
#include <functional>
#include <string>
#include <vector>

namespace nl {
// Effect library editor: list, parameters and an animated preview around a screen.
// `live` receives the effect being edited after each change (the strip can follow).
// Returns true when the user chose "Utiliser cet effet"; `selected` is then the
// effect to show. The list is edited in place either way.
bool editEffects(HWND owner, const Config& config, std::vector<Effect>& effects, int& selected,
                 const std::function<void(const Effect&)>& live);
// Opens the editor briefly and returns the controls whose text does not fit.
std::vector<std::wstring> effectsEditorTextOverflows(HWND owner, const Config& config);
}
