#pragma once
#include "effects.h"
#include <windows.h>
#include <functional>
#include <string>
#include <vector>

namespace nl {
// Effects editor: the effect list, settings for the ready-made types, a painting
// canvas and a scene timeline for free creations, and an animated preview.
// - `live` receives the effect on display after each change, so a strip already
//   running an effect can follow it.
// - `save` receives the whole list when the user saves (button, "use", or the
//   question on close). On return, `effects` is the list as last saved.
// - Returns true when the user chose "Utiliser cet effet"; `selected` is then that
//   effect's index. Otherwise `selected` is left unchanged.
bool editEffects(HWND owner, const Config& config, std::vector<Effect>& effects, int& selected,
                 const std::function<void(const Effect&)>& live,
                 const std::function<void(const std::vector<Effect>&)>& save);
// Opens the editor briefly (a ready-made effect, then a free creation) and returns
// the controls whose text does not fit.
std::vector<std::wstring> effectsEditorTextOverflows(HWND owner, const Config& config);
}
