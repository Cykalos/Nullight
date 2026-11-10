#pragma once
#include "core.h"
#include <string>
#include <vector>

namespace nl {
// Lighting effects for using the strip as ordinary lighting, without screen capture.
// Colors are chosen in sRGB like on screen; the output still goes through the LED
// profile, gains, gamma and brightness so a chosen white looks white on the wall.
enum EffectType { EffectStatic, EffectBreathing, EffectRainbow, EffectGradient, EffectComet, EffectTwinkle, EffectFire, EffectTypeCount };
const wchar_t* effectTypeName(int type);
const wchar_t* effectTypeHelp(int type);
struct Effect {
    std::wstring name = L"Nouvel effet";
    int type = EffectStatic;
    std::vector<Color> colors{{1, .78f, .55f}}; // sRGB 0..1, 1 to 4 colors.
    float speed = 1;    // 0.1 .. 5 (1 = 100 %).
    float size = .5f;   // 0.05 .. 1: tail, density, number of repeats, depth (by type).
    bool reverse = false;
    void validate() const;
};
// Colors of `count` LEDs in physical (cable) order at `seconds`, sRGB 0..1. The strip
// is treated as a loop, as it runs all around the screen. Deterministic in time.
std::vector<Color> renderEffect(const Effect& effect, int count, double seconds);
std::vector<Effect> defaultEffects();
// One effect per line: name|type|#RRGGBB,#RRGGBB|speed|size|reverse. Unknown or
// broken lines are skipped; '|' and line breaks are removed from names.
std::wstring serializeEffects(const std::vector<Effect>& effects);
std::vector<Effect> parseEffects(const std::wstring& text);
std::wstring colorHex(Color srgb);
bool parseColorHex(const std::wstring& text, Color& srgb);
}
