#include "effects.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <stdexcept>

namespace nl {
namespace {
constexpr double tau = 6.283185307179586;
double fract(double v) { return v - std::floor(v); }
uint32_t hash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
float random01(uint32_t a, uint32_t b) { return float(hash(a * 0x9E3779B1U ^ hash(b + 0x632BE5ABU)) & 0xFFFFFF) / float(0x1000000); }
// Smooth 1D value noise, for the fire flicker.
float noise(uint32_t seed, double x) {
    const double i = std::floor(x), f = x - i;
    const float a = random01(seed, uint32_t(int64_t(i))), b = random01(seed, uint32_t(int64_t(i) + 1));
    const float s = float(f * f * (3 - 2 * f));
    return a + (b - a) * s;
}
Color mix(Color a, Color b, float t) {
    // Blend in linear light so mixes of two colors keep their brightness.
    auto lin = [](float v) { return srgbToLinear(v); };
    return {linearToSrgb(lin(a.r) + (lin(b.r) - lin(a.r)) * t), linearToSrgb(lin(a.g) + (lin(b.g) - lin(a.g)) * t), linearToSrgb(lin(a.b) + (lin(b.b) - lin(a.b)) * t)};
}
Color scale(Color c, float k) { return {linearToSrgb(srgbToLinear(c.r) * k), linearToSrgb(srgbToLinear(c.g) * k), linearToSrgb(srgbToLinear(c.b) * k)}; }
// Cyclic palette: position 0..1 walks through every color and back to the first.
Color palette(const std::vector<Color>& colors, double position) {
    if (colors.size() == 1) return colors[0];
    const double p = fract(position) * colors.size();
    const size_t i = size_t(p) % colors.size();
    return mix(colors[i], colors[(i + 1) % colors.size()], float(p - std::floor(p)));
}
Color hue(double h) {
    const double r = std::clamp(std::abs(fract(h) * 6 - 3) - 1, 0.0, 1.0), g = std::clamp(2 - std::abs(fract(h) * 6 - 2), 0.0, 1.0), b = std::clamp(2 - std::abs(fract(h) * 6 - 4), 0.0, 1.0);
    return {float(r), float(g), float(b)};
}
}

const wchar_t* effectTypeName(int type) {
    static const wchar_t* names[]{L"Couleur fixe", L"Respiration", L"Arc-en-ciel", L"Dégradé animé", L"Comète", L"Scintillement", L"Feu", L"Création libre"};
    return type >= 0 && type < EffectTypeCount ? names[type] : L"?";
}
const wchar_t* effectTypeHelp(int type) {
    static const wchar_t* help[]{
        L"Une couleur sur tout le ruban. Avec plusieurs couleurs, un dégradé fixe fait le tour de l'écran. Vitesse et taille sans effet.",
        L"La lumière monte et descend doucement. Avec plusieurs couleurs, chaque respiration prend la suivante. Taille : profondeur de la variation.",
        L"Toutes les teintes défilent autour de l'écran. Les couleurs choisies sont ignorées. Taille : nombre d'arcs-en-ciel autour de l'écran.",
        L"Tes couleurs se fondent les unes dans les autres et tournent autour de l'écran. Taille : nombre de répétitions du dégradé.",
        L"Une ou plusieurs comètes (une par couleur) tournent autour de l'écran. Taille : longueur de la traîne.",
        L"Des LED s'allument et s'éteignent au hasard sur un fond très doux. Taille : densité des étincelles.",
        L"Des flammes vacillantes. Les couleurs vont de la plus froide à la plus chaude (par défaut rouge, orange, jaune). Taille : intensité.",
        L"Peins tes propres étapes autour de l'écran. Clic sur le contour : ajoute un repère de couleur. Glisser : le déplace. Double-clic : change sa couleur. Clic droit : le supprime. Les étapes s'enchaînent avec un fondu.",
    };
    return type >= 0 && type < EffectTypeCount ? help[type] : L"";
}

bool effectUsesColors(int type) { return type != EffectRainbow && type != EffectCustom; }

Color sceneColor(const Scene& scene, double position) {
    const auto& stops = scene.stops;
    if (stops.empty()) return {};
    if (stops.size() == 1) return stops[0].color;
    const double x = fract(position);
    // Last mark at or before x, going around the loop.
    size_t before = stops.size() - 1;
    for (size_t i = 0; i < stops.size(); ++i) if (stops[i].position <= x) before = i;
    if (!scene.smooth) return stops[before].color;
    const size_t after = (before + 1) % stops.size();
    const double from = stops[before].position, span = fract(stops[after].position - from);
    if (span <= 1e-6) return stops[before].color;
    return mix(stops[before].color, stops[after].color, float(std::clamp(fract(x - from) / span, 0.0, 1.0)));
}

namespace {
// Marks sorted by position: rendering and the editor rely on it.
bool sortedStops(const Scene& scene) {
    for (size_t i = 1; i < scene.stops.size(); ++i) if (scene.stops[i].position < scene.stops[i - 1].position) return false;
    return true;
}
bool validColor(Color c) { return c.r >= 0 && c.r <= 1 && c.g >= 0 && c.g <= 1 && c.b >= 0 && c.b <= 1; }
}

void Effect::validate() const {
    if (type < 0 || type >= EffectTypeCount) throw std::runtime_error("Type d'effet inconnu.");
    if (spareColors.size() > 3) throw std::runtime_error("Couleurs de reserve invalides.");
    for (const auto& c : spareColors) if (!validColor(c)) throw std::runtime_error("Couleur d'effet invalide.");
    if (!(spin >= 0 && spin <= 60)) throw std::runtime_error("Rotation : 0 a 60 tours par minute attendus.");
    if (scenes.empty() || scenes.size() > 16) throw std::runtime_error("Une creation utilise de 1 a 16 etapes.");
    for (const auto& scene : scenes) {
        if (scene.stops.empty() || scene.stops.size() > 64) throw std::runtime_error("Une etape utilise de 1 a 64 reperes.");
        if (!sortedStops(scene)) throw std::runtime_error("Reperes d'etape non tries.");
        for (const auto& stop : scene.stops) if (!(stop.position >= 0 && stop.position < 1) || !validColor(stop.color)) throw std::runtime_error("Repere d'etape invalide.");
        if (!(scene.hold >= 0 && scene.hold <= 60 && scene.fade >= 0 && scene.fade <= 60)) throw std::runtime_error("Duree d'etape : 0 a 60 s attendus.");
    }
    if (colors.empty() || colors.size() > 4) throw std::runtime_error("Un effet utilise de 1 a 4 couleurs.");
    for (const auto& c : colors) if (!(c.r >= 0 && c.r <= 1 && c.g >= 0 && c.g <= 1 && c.b >= 0 && c.b <= 1)) throw std::runtime_error("Couleur d'effet invalide.");
    if (!(speed >= .1f && speed <= 5)) throw std::runtime_error("Vitesse : 10 a 500 % attendus.");
    if (!(size >= .05f && size <= 1)) throw std::runtime_error("Taille : 5 a 100 % attendus.");
}

std::vector<Color> renderEffect(const Effect& e, int count, double seconds) {
    e.validate();
    std::vector<Color> out(size_t(std::max(0, count)));
    const double t = seconds * e.speed;
    if (e.type == EffectCustom) {
        // Where the timeline is: scene k shown, then fading into scene k + 1.
        double total = 0;
        for (const auto& scene : e.scenes) total += scene.hold + (e.scenes.size() > 1 ? scene.fade : 0);
        size_t k = 0; float blend = 0;
        if (e.scenes.size() > 1 && total > 1e-3) {
            double at = fract(t / total) * total;
            for (k = 0; k < e.scenes.size(); ++k) {
                const auto& scene = e.scenes[k];
                if (at < scene.hold) break;
                at -= scene.hold;
                if (at < scene.fade) { blend = float(at / scene.fade); break; }
                at -= scene.fade;
            }
            k = std::min(k, e.scenes.size() - 1);
        }
        const auto& current = e.scenes[k];
        const auto& next = e.scenes[(k + 1) % e.scenes.size()];
        const double turn = fract(t * e.spin / 60) * (e.reverse ? -1 : 1);
        for (int led = 0; led < count; ++led) {
            const double x = (led + .5) / count - turn;
            Color c = sceneColor(current, x);
            if (blend > 0) c = mix(c, sceneColor(next, x), blend);
            out[size_t(led)] = {std::clamp(c.r, 0.f, 1.f), std::clamp(c.g, 0.f, 1.f), std::clamp(c.b, 0.f, 1.f)};
        }
        return out;
    }
    for (int led = 0; led < count; ++led) {
        const int i = e.reverse ? count - 1 - led : led;
        const double x = (i + .5) / count; // Position around the loop, 0..1.
        Color c{};
        switch (e.type) {
        case EffectStatic: c = palette(e.colors, x); break;
        case EffectBreathing: {
            const double period = 4.0, phase = t / period;
            // Dimmest at each breath boundary, so the color changes while the light is low.
            const float level = float(1 - e.size * (.5 + .5 * std::cos(tau * phase)));
            c = scale(e.colors[size_t(std::floor(phase)) % e.colors.size()], level);
            break;
        }
        case EffectRainbow: c = hue(x * (.5 + e.size * 3.5) + t * .1); break;
        case EffectGradient: c = palette(e.colors, x * (.5 + e.size * 3.5) + t * .1); break;
        case EffectComet: {
            const double tail = .03 + e.size * .45;
            float best = 0; Color head{};
            for (size_t k = 0; k < e.colors.size(); ++k) {
                const double front = fract(t * .25 + double(k) / e.colors.size());
                const double behind = fract(front - x); // Distance behind the head, along the motion.
                const float level = behind <= tail ? float(std::pow(1 - behind / tail, 2.2)) : 0.f;
                if (level > best) { best = level; head = e.colors[k]; }
            }
            c = scale(head, best);
            break;
        }
        case EffectTwinkle: {
            const double period = 1.6, local = t / period + random01(uint32_t(i), 7);
            const uint32_t cycle = uint32_t(int64_t(std::floor(local)));
            const bool lit = random01(uint32_t(i), cycle) < e.size * .6;
            const float spark = lit ? float(std::pow(std::sin(fract(local) * tau / 2), 4)) : 0.f;
            const Color color = e.colors[hash(uint32_t(i) * 31 + cycle) % e.colors.size()];
            c = mix(scale(e.colors[0], .04f), color, spark);
            break;
        }
        case EffectFire: {
            const float heat = std::clamp(noise(uint32_t(i), t * 2.2) * .7f + noise(uint32_t(i) + 977, t * 6.1) * .3f, 0.f, 1.f);
            const float level = std::clamp(heat * (.45f + e.size * .9f), 0.f, 1.f);
            // Palette from cold to hot: the hottest LEDs reach the last color.
            const double p = level * (e.colors.size() - 1);
            const size_t k = std::min(size_t(p), e.colors.size() - 1);
            const Color warm = e.colors.size() == 1 ? e.colors[0] : mix(e.colors[k], e.colors[std::min(k + 1, e.colors.size() - 1)], float(p - k));
            c = scale(warm, .15f + .85f * level);
            break;
        }
        }
        out[size_t(led)] = {std::clamp(c.r, 0.f, 1.f), std::clamp(c.g, 0.f, 1.f), std::clamp(c.b, 0.f, 1.f)};
    }
    return out;
}

namespace {
// A free creation shipped as an example: two painted scenes, slowly turning.
Effect aurora() {
    Effect e = newCustomEffect();
    e.name = L"Aurore (création libre)";
    e.spin = 2;
    e.scenes = {
        Scene{{{0, {0, .9f, .5f}}, {.33f, {.1f, .3f, 1}}, {.66f, {.6f, .1f, .9f}}}, 4, 3, true},
        Scene{{{0, {.1f, .3f, 1}}, {.5f, {0, .85f, .7f}}}, 4, 3, true},
    };
    return e;
}
}

std::vector<Effect> defaultEffects() {
    auto make = [](const wchar_t* name, int type, std::vector<Color> colors, float speed, float size) { Effect e; e.name = name; e.type = type; e.colors = std::move(colors); e.speed = speed; e.size = size; return e; };
    return {
        make(L"Blanc chaud", EffectStatic, {{1, .78f, .55f}}, 1, .5f),
        make(L"Respiration bleue", EffectBreathing, {{.1f, .35f, 1}}, 1, .8f),
        make(L"Arc-en-ciel", EffectRainbow, {{1, 0, 0}}, 1, .2f),
        make(L"Coucher de soleil", EffectGradient, {{1, .45f, .1f}, {.95f, .2f, .45f}, {.45f, .15f, .7f}}, .5f, .3f),
        make(L"Comètes néon", EffectComet, {{0, .9f, 1}, {1, 0, .8f}}, 1, .4f),
        make(L"Ciel étoilé", EffectTwinkle, {{.55f, .65f, 1}, {1, .95f, .8f}}, .8f, .5f),
        make(L"Feu de cheminée", EffectFire, {{.6f, .05f, 0}, {1, .35f, 0}, {1, .75f, .2f}}, 1, .6f),
        aurora(),
    };
}

Effect newCustomEffect() {
    Effect e;
    e.name = L"Ma création";
    e.type = EffectCustom;
    e.scenes = {Scene{{{0, {1, .35f, .05f}}, {.5f, {.15f, .3f, 1}}}, 3, 1.5f, true}};
    return e;
}

std::wstring colorHex(Color c) {
    wchar_t text[8];
    swprintf(text, 8, L"#%02X%02X%02X", int(std::lround(std::clamp(c.r, 0.f, 1.f) * 255)), int(std::lround(std::clamp(c.g, 0.f, 1.f) * 255)), int(std::lround(std::clamp(c.b, 0.f, 1.f) * 255)));
    return text;
}
bool parseColorHex(const std::wstring& text, Color& c) {
    if (text.size() != 7 || text[0] != L'#') return false;
    unsigned value = 0;
    for (size_t i = 1; i < 7; ++i) {
        const wchar_t ch = text[i];
        const int digit = ch >= L'0' && ch <= L'9' ? ch - L'0' : ch >= L'A' && ch <= L'F' ? ch - L'A' + 10 : ch >= L'a' && ch <= L'f' ? ch - L'a' + 10 : -1;
        if (digit < 0) return false;
        value = value * 16 + unsigned(digit);
    }
    c = {((value >> 16) & 255) / 255.f, ((value >> 8) & 255) / 255.f, (value & 255) / 255.f};
    return true;
}

namespace {
// Splits on `separator`; an empty text gives no parts.
std::vector<std::wstring> split(const std::wstring& text, wchar_t separator) {
    std::vector<std::wstring> parts;
    if (text.empty()) return parts;
    size_t start = 0;
    for (size_t at; (at = text.find(separator, start)) != std::wstring::npos; start = at + 1) parts.push_back(text.substr(start, at - start));
    parts.push_back(text.substr(start));
    return parts;
}
}

std::wstring serializeEffects(const std::vector<Effect>& effects) {
    std::wostringstream out;
    for (const auto& e : effects) {
        std::wstring name;
        for (auto ch : e.name) if (ch != L'|' && ch != L'\n' && ch != L'\r') name.push_back(ch);
        out << name << L'|' << e.type << L'|';
        for (size_t i = 0; i < e.colors.size(); ++i) out << (i ? L"," : L"") << colorHex(e.colors[i]);
        out << L'|' << int(std::lround(e.speed * 100)) << L'|' << int(std::lround(e.size * 100)) << L'|' << (e.reverse ? 1 : 0) << L'|';
        for (size_t i = 0; i < e.spareColors.size(); ++i) out << (i ? L"," : L"") << colorHex(e.spareColors[i]);
        out << L'|' << int(std::lround(e.spin * 1000)) << L'|';
        for (size_t k = 0; k < e.scenes.size(); ++k) {
            const auto& scene = e.scenes[k];
            out << (k ? L";" : L"") << int(std::lround(scene.hold * 1000)) << L':' << int(std::lround(scene.fade * 1000)) << L':' << (scene.smooth ? 1 : 0) << L':';
            for (size_t i = 0; i < scene.stops.size(); ++i) out << (i ? L"," : L"") << int(std::lround(scene.stops[i].position * 1000)) << L'@' << colorHex(scene.stops[i].color);
        }
        out << L'\n';
    }
    return out.str();
}
std::vector<Effect> parseEffects(const std::wstring& text) {
    std::vector<Effect> effects;
    std::wistringstream lines(text);
    std::wstring line;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        std::vector<std::wstring> parts;
        size_t start = 0;
        for (size_t at; (at = line.find(L'|', start)) != std::wstring::npos; start = at + 1) parts.push_back(line.substr(start, at - start));
        parts.push_back(line.substr(start));
        if ((parts.size() != 6 && parts.size() != 9) || parts[0].empty()) continue;
        try {
            Effect e;
            e.name = parts[0];
            e.type = std::stoi(parts[1]);
            e.colors.clear();
            size_t from = 0;
            while (from <= parts[2].size()) {
                const size_t comma = parts[2].find(L',', from);
                Color c{};
                if (!parseColorHex(parts[2].substr(from, comma == std::wstring::npos ? std::wstring::npos : comma - from), c)) throw std::runtime_error("color");
                e.colors.push_back(c);
                if (comma == std::wstring::npos) break;
                from = comma + 1;
            }
            e.speed = std::stoi(parts[3]) / 100.f;
            e.size = std::stoi(parts[4]) / 100.f;
            e.reverse = parts[5] == L"1";
            if (parts.size() == 9) {
                e.spareColors.clear();
                for (const auto& hex : split(parts[6], L',')) { Color c{}; if (!parseColorHex(hex, c)) throw std::runtime_error("color"); e.spareColors.push_back(c); }
                e.spin = std::stoi(parts[7]) / 1000.f;
                e.scenes.clear();
                for (const auto& sceneText : split(parts[8], L';')) {
                    const auto fields = split(sceneText, L':');
                    if (fields.size() != 4) throw std::runtime_error("scene");
                    Scene scene;
                    scene.hold = std::stoi(fields[0]) / 1000.f;
                    scene.fade = std::stoi(fields[1]) / 1000.f;
                    scene.smooth = fields[2] == L"1";
                    scene.stops.clear();
                    for (const auto& mark : split(fields[3], L',')) {
                        const size_t at = mark.find(L'@');
                        if (at == std::wstring::npos) throw std::runtime_error("stop");
                        ColorStop stop;
                        stop.position = std::clamp(std::stoi(mark.substr(0, at)) / 1000.f, 0.f, .999f);
                        if (!parseColorHex(mark.substr(at + 1), stop.color)) throw std::runtime_error("color");
                        scene.stops.push_back(stop);
                    }
                    std::stable_sort(scene.stops.begin(), scene.stops.end(), [](const ColorStop& a, const ColorStop& b) { return a.position < b.position; });
                    e.scenes.push_back(std::move(scene));
                }
            }
            e.validate();
            effects.push_back(std::move(e));
        } catch (...) {
        }
    }
    return effects;
}
}
