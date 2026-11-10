#pragma once
#include "core.h"
#include <string>
#include <vector>

namespace nl {
// Lighting effects for using the strip as ordinary lighting, without screen capture.
// Colors are chosen in sRGB like on screen; the output still goes through the LED
// profile, gains, gamma and brightness so a chosen white looks white on the wall.
// The first seven types are generators with a few settings. EffectCustom is a free
// creation: scenes painted around the screen, played in turn with fades and rotation.
enum EffectType { EffectStatic, EffectBreathing, EffectRainbow, EffectGradient, EffectComet, EffectTwinkle, EffectFire, EffectCustom, EffectTypeCount };
const wchar_t* effectTypeName(int type);
const wchar_t* effectTypeHelp(int type);
// Whether a type reads the effect's color list (the rainbow and free creations do not).
bool effectUsesColors(int type);
// A color mark on the loop around the screen; position 0..1 in cable order.
struct ColorStop { float position = 0; Color color{1, 1, 1}; };
// One painted picture of the loop. Colors blend between marks (smooth) or each mark
// holds its color up to the next one (sharp).
struct Scene {
    std::vector<ColorStop> stops{{0, {1, .78f, .55f}}};
    float hold = 2;    // Seconds shown as is, 0 .. 60.
    float fade = 1;    // Seconds of crossfade into the next scene, 0 .. 60.
    bool smooth = true;
};
Color sceneColor(const Scene& scene, double position);
struct Effect {
    std::wstring name = L"Nouvel effet";
    int type = EffectStatic;
    std::vector<Color> colors{{1, .78f, .55f}}; // sRGB 0..1, 1 to 4 colors.
    float speed = 1;    // 0.1 .. 5 (1 = 100 %).
    float size = .5f;   // 0.05 .. 1: tail, density, number of repeats, depth (by type).
    bool reverse = false;
    // Colors hidden by lowering the color count, restored when it goes back up.
    std::vector<Color> spareColors;
    // Free creation (EffectCustom) only.
    std::vector<Scene> scenes{Scene{}};
    float spin = 0;     // Turns of the whole picture per minute, 0 .. 60.
    void validate() const;
};
// Colors of `count` LEDs in physical (cable) order at `seconds`, sRGB 0..1. The strip
// is treated as a loop, as it runs all around the screen. Deterministic in time.
std::vector<Color> renderEffect(const Effect& effect, int count, double seconds);
std::vector<Effect> defaultEffects();
// A new free creation, ready to paint.
Effect newCustomEffect();
// One effect per line:
//   name|type|#RRGGBB,...|speed%|size%|reverse|spare #RRGGBB,...|spin‰|scenes
// scenes: hold‰s:fade‰s:smooth:pos‰@#RRGGBB,pos‰@#RRGGBB;next scene...
// Lines from 0.13.0 (6 fields) still load. Unknown or broken lines are skipped; '|'
// and line breaks are removed from names.
std::wstring serializeEffects(const std::vector<Effect>& effects);
std::vector<Effect> parseEffects(const std::wstring& text);
std::wstring colorHex(Color srgb);
bool parseColorHex(const std::wstring& text, Color& srgb);
}
