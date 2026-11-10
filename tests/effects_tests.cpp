#include "effects.h"
#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {
int failures = 0;
void require(bool ok, const char* what) {
    if (ok) std::cout << "PASS " << what << "\n";
    else { std::cout << "FAIL " << what << "\n"; ++failures; }
}
bool near(float a, float b, float tolerance = 1e-3f) { return std::abs(a - b) <= tolerance; }
}

int main() {
    using namespace nl;
    Effect fixed; fixed.colors = {{1, 0, .5f}};
    for (const auto& c : renderEffect(fixed, 86, 12.3)) require(near(c.r, 1) && near(c.g, 0) && near(c.b, .5f), "fixed color on every LED");
    require(renderEffect(fixed, 0, 1).empty(), "no LED, no color");

    Effect rainbow; rainbow.type = EffectRainbow; rainbow.size = .05f;
    const auto a = renderEffect(rainbow, 120, 0), b = renderEffect(rainbow, 120, 0);
    bool same = true, moved = false, red = false, green = false, blue = false;
    const auto later = renderEffect(rainbow, 120, 2);
    for (size_t i = 0; i < a.size(); ++i) {
        same = same && a[i].r == b[i].r && a[i].g == b[i].g && a[i].b == b[i].b;
        moved = moved || std::abs(a[i].r - later[i].r) > .05f;
        red = red || (a[i].r > .9f && a[i].g < .3f && a[i].b < .3f);
        green = green || (a[i].g > .9f && a[i].r < .3f && a[i].b < .3f);
        blue = blue || (a[i].b > .9f && a[i].r < .3f && a[i].g < .3f);
    }
    require(same, "rendering is deterministic");
    require(moved, "rainbow moves with time");
    require(red && green && blue, "rainbow covers red, green and blue");

    Effect comet; comet.type = EffectComet; comet.colors = {{0, 1, 1}}; comet.size = .1f;
    auto brightest = [](const std::vector<Color>& c) { size_t best = 0; for (size_t i = 1; i < c.size(); ++i) if (c[i].g > c[best].g) best = i; return best; };
    const auto head0 = brightest(renderEffect(comet, 100, 0)), head1 = brightest(renderEffect(comet, 100, 1));
    require(head1 != head0, "comet head travels");
    comet.reverse = true;
    const auto backward = brightest(renderEffect(comet, 100, 1));
    require(backward == 99 - head1, "reverse mirrors the motion");
    size_t dark = 0;
    comet.reverse = false;
    for (const auto& c : renderEffect(comet, 100, 0)) dark += c.g < .02f;
    require(dark > 40, "comet leaves most of the strip dark");

    Effect breathing; breathing.type = EffectBreathing; breathing.colors = {{1, 1, 1}, {1, 0, 0}}; breathing.size = 1;
    require(renderEffect(breathing, 10, 0)[0].r < .02f && renderEffect(breathing, 10, 2)[0].g > .98f, "breathing goes from dark to full");
    require(renderEffect(breathing, 10, 6)[0].g < .02f && renderEffect(breathing, 10, 6)[0].r > .98f, "second breath takes the second color");

    Effect sparkle; sparkle.type = EffectTwinkle; sparkle.colors = {{1, 1, 1}}; sparkle.size = 1;
    float peak = 0, low = 1;
    for (double t = 0; t < 4; t += .1) for (const auto& c : renderEffect(sparkle, 60, t)) { peak = std::max(peak, c.r); low = std::min(low, c.r); }
    require(peak > .9f && low < .3f, "twinkle has dim background and bright sparks");

    Effect fire = defaultEffects().back();
    bool flicker = false;
    const auto f0 = renderEffect(fire, 30, 0), f1 = renderEffect(fire, 30, .5);
    for (size_t i = 0; i < f0.size(); ++i) flicker = flicker || std::abs(f0[i].r - f1[i].r) > .05f;
    for (const auto& c : f0) require(c.r >= c.g && c.g >= c.b - .01f, "fire stays warm");
    require(flicker, "fire flickers");

    auto library = defaultEffects();
    library[0].name = L"Mon | effet\nspécial";
    library[1].reverse = true;
    const auto parsed = parseEffects(serializeEffects(library) + L"ligne cassée\n||\n");
    require(parsed.size() == library.size(), "effects round trip, broken lines skipped");
    require(parsed[0].name == L"Mon  effetspécial" && parsed[1].reverse && parsed[3].colors.size() == 3, "names cleaned, options kept");
    require(near(parsed[3].speed, .5f) && near(parsed[3].colors[1].r, library[3].colors[1].r, 1 / 255.f), "values kept");
    Color c{};
    require(parseColorHex(L"#ff8000", c) && near(c.g, 128 / 255.f) && !parseColorHex(L"ff8000", c) && colorHex({1, .5f, 0}) == L"#FF8000", "hex colors");
    Effect bad; bad.speed = 9;
    bool rejected = false;
    try { renderEffect(bad, 3, 0); } catch (...) { rejected = true; }
    require(rejected, "invalid speed rejected");
    std::cout << (failures ? "FAILED\n" : "All effect tests passed\n");
    return failures ? 1 : 0;
}
