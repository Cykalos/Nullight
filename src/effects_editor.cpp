#include "effects_editor.h"
#include "ui.h"
#include <commctrl.h>
#include <commdlg.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <stdexcept>

namespace nl {
namespace {
// No control uses id 1 (IDOK): the dialog manager would turn it into a native
// default button and drop its custom drawing. Escape sends idClose (IDCANCEL).
enum : int { idClose = 2, idSwatch = 60, idStopColor = 64, idNew = 70, idDuplicate = 71, idDelete = 72, idList = 73,
             idName = 80, idType = 81, idCount = 82, idSpeed = 83, idSize = 84, idReverse = 85, idSpin = 86,
             idHold = 87, idFade = 88, idSmooth = 89, idUse = 90, idSave = 91, idPlay = 92, idDeleteStop = 93,
             idSceneAdd = 94, idSceneCopy = 95, idSceneDelete = 96, idSceneLeft = 97, idSceneRight = 98 };
constexpr UINT_PTR animationTimer = 1;
constexpr wchar_t windowClass[] = L"NullightEffects", canvasClass[] = L"NullightEffectCanvas", timelineClass[] = L"NullightEffectTimeline";
constexpr int clientWidth = 1240, clientHeight = 760;

COLORREF rgb(Color c) { return RGB(int(std::clamp(c.r, 0.f, 1.f) * 255 + .5f), int(std::clamp(c.g, 0.f, 1.f) * 255 + .5f), int(std::clamp(c.b, 0.f, 1.f) * 255 + .5f)); }
void fill(HDC dc, RECT r, COLORREF color) { auto b = CreateSolidBrush(color); FillRect(dc, &r, b); DeleteObject(b); }
void frame(HDC dc, RECT r, COLORREF color) { auto b = CreateSolidBrush(color); FrameRect(dc, &r, b); DeleteObject(b); }
// Seconds and turns are shown with a French decimal comma; both separators are read.
std::wstring decimal(float v) {
    wchar_t text[32]; swprintf(text, 32, L"%.1f", double(v));
    std::wstring s = text;
    if (s.size() > 2 && s.compare(s.size() - 2, 2, L".0") == 0) s.resize(s.size() - 2);
    std::replace(s.begin(), s.end(), L'.', L',');
    return s;
}
bool readDecimal(HWND edit, float low, float high, float& value) {
    wchar_t text[32]{}; GetWindowTextW(edit, text, 32);
    std::wstring s = text; std::replace(s.begin(), s.end(), L',', L'.');
    try { size_t used = 0; const float v = std::stof(s, &used); if (used == s.size() && v >= low && v <= high) { value = v; return true; } } catch (...) {}
    return false;
}
bool pickColor(HWND owner, Color& color) {
    static COLORREF custom[16]{RGB(255, 199, 140), RGB(255, 255, 255), RGB(255, 120, 30), RGB(30, 90, 255), RGB(255, 0, 140), RGB(0, 220, 255), RGB(140, 40, 255), RGB(255, 40, 40)};
    CHOOSECOLORW dialog{}; dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = owner; dialog.lpCustColors = custom;
    dialog.Flags = CC_FULLOPEN | CC_RGBINIT | CC_ANYCOLOR; dialog.rgbResult = rgb(color);
    if (!ChooseColorW(&dialog)) return false;
    color = {GetRValue(dialog.rgbResult) / 255.f, GetGValue(dialog.rgbResult) / 255.f, GetBValue(dialog.rgbResult) / 255.f};
    return true;
}

// Where things are drawn on the canvas: the screen, one dot per LED in cable order,
// and the handle of each color mark just outside its LED.
struct CanvasLayout {
    RECT screen{};
    std::vector<POINT> dots, outward; // Dot centers and the outward direction of their edge.
    int dot = 8;
};
CanvasLayout layoutCanvas(const Config& config, RECT client) {
    CanvasLayout l;
    const int ring = 14, gap = 6, margin = gap + ring + 22;
    const int availableWidth = client.right - 2 * margin, availableHeight = client.bottom - 2 * margin;
    int width = availableWidth, height = width * 9 / 16;
    if (height > availableHeight) { height = availableHeight; width = height * 16 / 9; }
    const int left = (client.right - width) / 2, top = (client.bottom - height) / 2;
    l.screen = {left, top, left + width, top + height};
    const auto points = physicalPositions(config);
    int perEdge[4]{};
    std::vector<int> edges;
    for (const auto& p : points) {
        const float d[]{p.y, 1 - p.x, 1 - p.y, p.x};
        const int edge = int(std::min_element(d, d + 4) - d);
        edges.push_back(edge); ++perEdge[edge];
    }
    float spacing = float(ring);
    for (int e = 0; e < 4; ++e) if (perEdge[e]) spacing = std::min(spacing, float(e % 2 == 0 ? width : height) / float(perEdge[e]));
    l.dot = std::clamp(int(spacing) - 1, 3, ring);
    const int out = gap + ring / 2;
    for (size_t i = 0; i < points.size(); ++i) {
        const int x = left + int(std::clamp(points[i].x, 0.f, 1.f) * width), y = top + int(std::clamp(points[i].y, 0.f, 1.f) * height);
        const int edge = edges[i];
        l.dots.push_back(edge == 0 ? POINT{x, top - out} : edge == 1 ? POINT{left + width + out, y} : edge == 2 ? POINT{x, top + height + out} : POINT{left - out, y});
        l.outward.push_back(edge == 0 ? POINT{0, -1} : edge == 1 ? POINT{1, 0} : edge == 2 ? POINT{0, 1} : POINT{-1, 0});
    }
    return l;
}

struct EffectsEditor {
    HWND window = nullptr, list = nullptr, name = nullptr, type = nullptr, count = nullptr, speed = nullptr, size = nullptr,
         spin = nullptr, reverse = nullptr, help = nullptr, status = nullptr, canvas = nullptr, timeline = nullptr, play = nullptr,
         hold = nullptr, fade = nullptr, smooth = nullptr, stopColor = nullptr, swatches[4]{};
    // Rows that belong to one kind of effect only; shown or hidden together.
    std::vector<HWND> colorRows, sizeRows, customRows;
    HFONT font = nullptr, small = nullptr;
    Config config;
    std::vector<Effect> effects, saved;
    int current = 0, scene = 0, stop = 0;
    bool loading = false, done = false, use = false, dragging = false;
    std::function<void(const Effect&)> live;
    std::function<void(const std::vector<Effect>&)> save;
    ULONGLONG started = GetTickCount64();

    Effect& effect() { return effects[size_t(current)]; }
    bool custom() const { return effects[size_t(current)].type == EffectCustom; }
    Scene& currentScene() { auto& e = effect(); scene = std::clamp(scene, 0, int(e.scenes.size()) - 1); return e.scenes[size_t(scene)]; }

    HWND add(const wchar_t* cls, const wchar_t* text, int x, int y, int w, int h, int id = 0, DWORD style = 0) {
        HWND control = _wcsicmp(cls, WC_COMBOBOXW) == 0 ? ui::createCombo(window, text, style, x, y, w, h, id)
            : CreateWindowExW(0, cls, text, WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS | style, x, y, w, h, window, reinterpret_cast<HMENU>(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        if (_wcsicmp(cls, L"BUTTON") == 0 && !(style & BS_OWNERDRAW)) ui::style(control, id == idUse ? 1 : 0);
        else if (_wcsicmp(cls, L"STATIC") == 0 || _wcsicmp(cls, L"EDIT") == 0) ui::style(control, 0);
        return control;
    }
    HWND label(const wchar_t* text, int x, int y, int w = 105) { return add(L"STATIC", text, x, y + 3, w, 24); }
    HWND edit(int x, int y, int w, int id) { return add(L"EDIT", L"", x, y, w, 26, id, WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL); }

    void init() {
        font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        small = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        // Effect list.
        add(L"STATIC", L"MES EFFETS", 24, 22, 236, 24);
        list = add(WC_LISTBOXW, L"", 24, 50, 236, 520, idList, LBS_NOTIFY | WS_VSCROLL | WS_BORDER | WS_TABSTOP | LBS_NOINTEGRALHEIGHT);
        ui::tooltip(add(L"BUTTON", L"Nouvelle création", 24, 582, 236, 34, idNew, WS_TABSTOP), L"Crée un effet vide à peindre soi-même, étape par étape.");
        add(L"BUTTON", L"Dupliquer", 24, 624, 113, 34, idDuplicate, WS_TABSTOP);
        add(L"BUTTON", L"Supprimer", 147, 624, 113, 34, idDelete, WS_TABSTOP);
        // Settings shared by every effect.
        add(L"STATIC", L"RÉGLAGES", 290, 22, 390, 24);
        label(L"Nom", 290, 52);
        name = edit(400, 52, 280, idName);
        SendMessageW(name, EM_SETLIMITTEXT, 40, 0);
        label(L"Type", 290, 90);
        type = add(WC_COMBOBOXW, L"", 400, 90, 280, 300, idType, CBS_DROPDOWNLIST | WS_TABSTOP);
        for (int t = 0; t < EffectTypeCount; ++t) SendMessageW(type, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(effectTypeName(t)));
        label(L"Vitesse (%)", 290, 132);
        speed = edit(400, 132, 105, idSpeed);
        ui::tooltip(speed, L"10 à 500 %. 100 % = vitesse normale. Pour une création libre, accélère ou ralentit toute la séquence.");
        reverse = add(L"BUTTON", L"Sens inverse", 290, 294, 250, 26, idReverse, BS_AUTOCHECKBOX | WS_TABSTOP);
        // Ready-made types.
        sizeRows = {label(L"Taille (%)", 290, 172), size = edit(400, 172, 105, idSize)};
        ui::tooltip(size, L"5 à 100 %. Son rôle dépend du type : longueur de traîne, densité, nombre de répétitions ou profondeur.");
        colorRows.push_back(label(L"Couleurs", 290, 212));
        for (int i = 0; i < 4; ++i) {
            swatches[i] = add(L"BUTTON", L"", 400 + i * 72, 210, 62, 32, idSwatch + i, BS_OWNERDRAW | WS_TABSTOP);
            ui::tooltip(swatches[i], L"Clique pour choisir cette couleur.");
            colorRows.push_back(swatches[i]);
        }
        colorRows.push_back(label(L"Nombre", 290, 252));
        count = add(WC_COMBOBOXW, L"", 400, 252, 160, 200, idCount, CBS_DROPDOWNLIST | WS_TABSTOP);
        for (auto s : {L"1 couleur", L"2 couleurs", L"3 couleurs", L"4 couleurs"}) SendMessageW(count, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        colorRows.push_back(count);
        // Free creation.
        customRows.push_back(label(L"Tours/min", 290, 172));
        customRows.push_back(spin = edit(400, 172, 105, idSpin));
        ui::tooltip(spin, L"Fait tourner tout le dessin autour de l'écran : 0 (immobile) à 60 tours par minute.");
        customRows.push_back(add(L"STATIC", L"ÉTAPE SÉLECTIONNÉE", 290, 258, 390, 24));
        customRows.push_back(label(L"Durée (s)", 290, 288));
        customRows.push_back(hold = edit(400, 288, 105, idHold));
        ui::tooltip(hold, L"Temps pendant lequel l'étape reste affichée telle quelle, 0 à 60 s.");
        customRows.push_back(label(L"Fondu (s)", 290, 328));
        customRows.push_back(fade = edit(400, 328, 105, idFade));
        ui::tooltip(fade, L"Durée du passage en fondu vers l'étape suivante, 0 à 60 s. Sans effet avec une seule étape.");
        customRows.push_back(smooth = add(L"BUTTON", L"Dégradé doux entre les repères", 290, 368, 390, 26, idSmooth, BS_AUTOCHECKBOX | WS_TABSTOP));
        ui::tooltip(smooth, L"Coché : les couleurs se fondent d'un repère à l'autre. Décoché : chaque repère garde sa couleur jusqu'au suivant (zones nettes).");
        customRows.push_back(label(L"Couleur", 290, 410));
        customRows.push_back(stopColor = add(L"BUTTON", L"", 400, 408, 62, 32, idStopColor, BS_OWNERDRAW | WS_TABSTOP));
        ui::tooltip(stopColor, L"Couleur du repère sélectionné. Les nouveaux repères prennent cette couleur.");
        customRows.push_back(add(L"BUTTON", L"Supprimer le repère", 472, 407, 208, 34, idDeleteStop, WS_TABSTOP));
        help = add(L"STATIC", L"", 290, 334, 390, 110);
        // Canvas and timeline.
        add(L"STATIC", L"APERÇU", 710, 22, 200, 24);
        play = add(L"BUTTON", L"Lecture", 1096, 20, 120, 26, idPlay, BS_AUTOCHECKBOX | WS_TABSTOP);
        ui::tooltip(play, L"Coché : joue l'effet complet. Décoché : montre l'étape sélectionnée, pour la peindre.");
        canvas = CreateWindowExW(0, canvasClass, L"", WS_VISIBLE | WS_CHILD, 710, 52, 506, 330, window, nullptr, GetModuleHandleW(nullptr), this);
        customRows.push_back(play);
        customRows.push_back(add(L"STATIC", L"ÉTAPES", 710, 398, 200, 24));
        timeline = CreateWindowExW(0, timelineClass, L"", WS_VISIBLE | WS_CHILD, 710, 426, 506, 96, window, nullptr, GetModuleHandleW(nullptr), this);
        customRows.push_back(timeline);
        struct { const wchar_t* text; int x, w, id; const wchar_t* tip; } sceneButtons[]{
            {L"Ajouter", 710, 118, idSceneAdd, L"Ajoute une étape d'une seule couleur après l'étape sélectionnée."},
            {L"Dupliquer", 836, 118, idSceneCopy, L"Copie l'étape sélectionnée, pour n'en changer que quelques repères."},
            {L"Supprimer", 962, 118, idSceneDelete, L"Supprime l'étape sélectionnée."},
            {L"←", 1088, 60, idSceneLeft, L"Avance l'étape d'un cran dans la séquence."},
            {L"→", 1156, 60, idSceneRight, L"Recule l'étape d'un cran dans la séquence."}};
        for (const auto& b : sceneButtons) { HWND h = add(L"BUTTON", b.text, b.x, 532, b.w, 34, b.id, WS_TABSTOP); ui::tooltip(h, b.tip); customRows.push_back(h); }
        // Bottom bar.
        ui::tooltip(add(L"BUTTON", L"Enregistrer", 24, 700, 170, 40, idSave, WS_TABSTOP), L"Enregistre la liste d'effets dans Nullight.effects.");
        ui::tooltip(add(L"BUTTON", L"Utiliser cet effet", 204, 700, 210, 40, idUse, WS_TABSTOP), L"Enregistre et passe le ruban sur l'effet affiché.");
        add(L"BUTTON", L"Fermer", 424, 700, 150, 40, idClose, WS_TABSTOP);
        status = add(L"STATIC", L"", 600, 700, 616, 44);
        SendMessageW(status, WM_SETFONT, reinterpret_cast<WPARAM>(small), TRUE);
        fillList();
        show(current);
        SetTimer(window, animationTimer, 33, nullptr);
    }
    void fillList() {
        SendMessageW(list, LB_RESETCONTENT, 0, 0);
        for (const auto& e : effects) SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(e.name.c_str()));
    }
    void renameInList() {
        loading = true;
        SendMessageW(list, LB_DELETESTRING, current, 0);
        SendMessageW(list, LB_INSERTSTRING, current, reinterpret_cast<LPARAM>(effect().name.c_str()));
        SendMessageW(list, LB_SETCURSEL, current, 0);
        loading = false;
    }
    static std::wstring percent(float v) { return std::to_wstring(int(std::lround(v * 100))); }
    // Shows the controls of the current effect's kind and places the shared ones.
    void arrange() {
        const bool free = custom(), colorsUsed = effectUsesColors(effect().type);
        for (HWND h : colorRows) ShowWindow(h, !free && colorsUsed ? SW_SHOW : SW_HIDE);
        for (HWND h : sizeRows) ShowWindow(h, free ? SW_HIDE : SW_SHOW);
        for (HWND h : customRows) ShowWindow(h, free ? SW_SHOW : SW_HIDE);
        // A plain color does not move: speed and size do nothing there.
        const bool moving = effect().type != EffectStatic;
        EnableWindow(speed, moving); EnableWindow(size, moving);
        SetWindowPos(reverse, nullptr, 290, free ? 212 : (colorsUsed ? 294 : 214), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        SetWindowPos(help, nullptr, 290, free ? 456 : (colorsUsed ? 334 : 254), 390, free ? 130 : 110, SWP_NOZORDER | SWP_NOACTIVATE);
        RECT columns{280, 120, 1230, 690};
        InvalidateRect(window, &columns, FALSE);
        ui::repaintChildren(window);
    }
    void show(int index) {
        if (effects.empty()) effects.push_back(newCustomEffect());
        current = std::clamp(index, 0, int(effects.size()) - 1);
        scene = 0; stop = 0;
        const auto& e = effect();
        loading = true;
        SendMessageW(list, LB_SETCURSEL, current, 0);
        ui::setText(name, e.name);
        SendMessageW(type, CB_SETCURSEL, e.type, 0);
        SendMessageW(count, CB_SETCURSEL, e.colors.size() - 1, 0);
        ui::setText(speed, percent(e.speed));
        ui::setText(size, percent(e.size));
        ui::setText(spin, decimal(e.spin));
        SendMessageW(reverse, BM_SETCHECK, e.reverse ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(play, BM_SETCHECK, BST_UNCHECKED, 0);
        loading = false;
        showScene();
        arrange();
        refresh();
    }
    void showScene() {
        if (!custom()) return;
        auto& s = currentScene();
        stop = std::clamp(stop, 0, int(s.stops.size()) - 1);
        loading = true;
        ui::setText(hold, decimal(s.hold));
        ui::setText(fade, decimal(s.fade));
        SendMessageW(smooth, BM_SETCHECK, s.smooth ? BST_CHECKED : BST_UNCHECKED, 0);
        loading = false;
        InvalidateRect(timeline, nullptr, FALSE);
        InvalidateRect(stopColor, nullptr, FALSE);
    }
    bool dirty() const { return serializeEffects(effects) != serializeEffects(saved); }
    // After each change: help, swatches, canvas, status and the live strip.
    void refresh() {
        const auto& e = effect();
        ui::setText(help, effectTypeHelp(e.type));
        for (int i = 0; i < 4; ++i) { EnableWindow(swatches[i], i < int(e.colors.size())); InvalidateRect(swatches[i], nullptr, FALSE); }
        InvalidateRect(stopColor, nullptr, FALSE);
        InvalidateRect(canvas, nullptr, FALSE);
        InvalidateRect(timeline, nullptr, FALSE);
        std::wstring text = dirty() ? L"Modifications non enregistrées." : L"Tout est enregistré.";
        if (live) text += L"\nSi le ruban est en mode « Effet lumineux », il montre l'effet affiché ici.";
        ui::setText(status, text);
        if (live) live(e);
    }
    void setType(int value) {
        auto& e = effect();
        if (value == e.type) return;
        // A free creation starts from the colors the previous type used.
        if (value == EffectCustom && e.scenes.size() == 1 && e.scenes[0].stops.size() == 1 && effectUsesColors(e.type)) {
            Scene s; s.stops.clear();
            for (size_t i = 0; i < e.colors.size(); ++i) s.stops.push_back({float(i) / float(e.colors.size()), e.colors[i]});
            e.scenes = {s};
        }
        e.type = value;
        show(current);
    }
    void setColorCount(size_t n) {
        auto& e = effect();
        std::vector<Color> all = e.colors;
        all.insert(all.end(), e.spareColors.begin(), e.spareColors.end());
        const Color extra[]{{1, .35f, 0}, {.2f, .4f, 1}, {1, 0, .6f}};
        while (all.size() < n) all.push_back(extra[(all.size() - 1) % 3]);
        all.resize(std::min<size_t>(all.size(), 4));
        e.colors.assign(all.begin(), all.begin() + long(n));
        e.spareColors.assign(all.begin() + long(n), all.end());
    }
    // Reads one control into the effect. Incomplete numbers are ignored until they
    // become valid, so typing never shows an error.
    void read(int changed) {
        if (loading) return;
        auto& e = effect();
        if (changed == idName) {
            wchar_t text[64]{}; GetWindowTextW(name, text, 64);
            std::wstring value = text;
            value.erase(std::remove_if(value.begin(), value.end(), [](wchar_t c) { return c == L'|'; }), value.end());
            if (value.empty()) return;
            e.name = value;
            renameInList();
        } else if (changed == idType) { setType(std::clamp(int(SendMessageW(type, CB_GETCURSEL, 0, 0)), 0, EffectTypeCount - 1)); return; }
        else if (changed == idCount) setColorCount(size_t(std::clamp(int(SendMessageW(count, CB_GETCURSEL, 0, 0)) + 1, 1, 4)));
        else if (changed == idSpeed) { float v = 0; if (!readDecimal(speed, 10, 500, v)) return; e.speed = v / 100; }
        else if (changed == idSize) { float v = 0; if (!readDecimal(size, 5, 100, v)) return; e.size = v / 100; }
        else if (changed == idSpin) { if (!readDecimal(spin, 0, 60, e.spin)) return; }
        else if (changed == idReverse) e.reverse = SendMessageW(reverse, BM_GETCHECK, 0, 0) == BST_CHECKED;
        else if (changed == idHold) { if (!readDecimal(hold, 0, 60, currentScene().hold)) return; }
        else if (changed == idFade) { if (!readDecimal(fade, 0, 60, currentScene().fade)) return; }
        else if (changed == idSmooth) currentScene().smooth = SendMessageW(smooth, BM_GETCHECK, 0, 0) == BST_CHECKED;
        refresh();
    }
    // Saves through the caller; false if writing failed (message already shown).
    bool store() {
        try { if (save) save(effects); saved = effects; refresh(); return true; }
        catch (const std::exception& e) {
            const std::string what = e.what();
            MessageBoxW(window, (L"Enregistrement impossible : " + std::wstring(what.begin(), what.end())).c_str(), L"Effets", MB_OK | MB_ICONWARNING);
            return false;
        }
    }
    // Close: unsaved changes are saved, dropped or kept open, as the user chooses.
    void close() {
        if (dirty()) {
            const int answer = MessageBoxW(window, L"Enregistrer les modifications avant de fermer ?\n\nNon : les modifications depuis le dernier enregistrement sont perdues.", L"Effets", MB_YESNOCANCEL | MB_ICONQUESTION);
            if (answer == IDCANCEL || (answer == IDYES && !store())) return;
        }
        DestroyWindow(window);
    }
    std::wstring uniqueName(std::wstring base) const {
        if (base.size() > 34) base.resize(34);
        auto taken = [&](const std::wstring& n) { return std::any_of(effects.begin(), effects.end(), [&](const Effect& e) { return e.name == n; }); };
        if (!taken(base)) return base;
        for (int i = 2;; ++i) { const auto n = base + L" " + std::to_wstring(i); if (!taken(n)) return n; }
    }
    void insertEffect(Effect e) {
        effects.insert(effects.begin() + current + 1, std::move(e));
        fillList(); show(current + 1);
        SetFocus(name); SendMessageW(name, EM_SETSEL, 0, -1);
    }
    void command(int id, int code) {
        if (id == idList && code == LBN_SELCHANGE) { if (!loading) show(int(SendMessageW(list, LB_GETCURSEL, 0, 0))); return; }
        if ((id == idName || id == idSpeed || id == idSize || id == idSpin || id == idHold || id == idFade) && code == EN_CHANGE) { read(id); return; }
        if ((id == idType || id == idCount) && code == CBN_SELCHANGE) { read(id); return; }
        if (code != BN_CLICKED) return;
        auto& e = effect();
        switch (id) {
        case idReverse: case idSmooth: read(id); return;
        case idPlay: InvalidateRect(canvas, nullptr, FALSE); return;
        case idNew: { Effect n = newCustomEffect(); n.name = uniqueName(n.name); insertEffect(n); return; }
        case idDuplicate: { Effect copy = e; copy.name = uniqueName(e.name + L" (copie)"); insertEffect(copy); return; }
        case idDelete: {
            if (effects.size() <= 1) { MessageBoxW(window, L"La liste doit garder au moins un effet.", L"Effets", MB_OK | MB_ICONINFORMATION); return; }
            const std::wstring text = L"Supprimer « " + e.name + L" » ?";
            if (MessageBoxW(window, text.c_str(), L"Effets", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
            effects.erase(effects.begin() + current);
            fillList(); show(std::min(current, int(effects.size()) - 1));
            return;
        }
        case idStopColor: {
            auto& s = currentScene();
            if (pickColor(window, s.stops[size_t(stop)].color)) refresh();
            return;
        }
        case idDeleteStop: removeStop(stop); return;
        case idSceneAdd: case idSceneCopy: {
            if (e.scenes.size() >= 16) { MessageBoxW(window, L"Une création compte au plus 16 étapes.", L"Effets", MB_OK | MB_ICONINFORMATION); return; }
            Scene next = currentScene();
            if (id == idSceneAdd) next.stops = {{0, next.stops[size_t(stop)].color}};
            e.scenes.insert(e.scenes.begin() + scene + 1, next);
            ++scene; stop = 0; showScene(); refresh();
            return;
        }
        case idSceneDelete:
            if (e.scenes.size() <= 1) { MessageBoxW(window, L"Une création garde au moins une étape.", L"Effets", MB_OK | MB_ICONINFORMATION); return; }
            e.scenes.erase(e.scenes.begin() + scene);
            scene = std::min(scene, int(e.scenes.size()) - 1); stop = 0; showScene(); refresh();
            return;
        case idSceneLeft: case idSceneRight: {
            const int to = scene + (id == idSceneLeft ? -1 : 1);
            if (to < 0 || to >= int(e.scenes.size())) return;
            std::swap(e.scenes[size_t(scene)], e.scenes[size_t(to)]);
            scene = to; showScene(); refresh();
            return;
        }
        case idSave: store(); return;
        case idUse: if (!dirty() || store()) { use = true; DestroyWindow(window); } return;
        case idClose: close(); return;
        }
        if (id >= idSwatch && id < idSwatch + 4) {
            const int index = id - idSwatch;
            if (index < int(e.colors.size()) && pickColor(window, e.colors[size_t(index)])) refresh();
        }
    }
    void drawSwatch(const DRAWITEMSTRUCT& item) {
        RECT r = item.rcItem;
        ui::copyBehind(item.hwndItem, item.hDC);
        InflateRect(&r, -2, -2);
        bool filled = false; Color c{};
        if (item.CtlID == UINT(idStopColor)) {
            if (custom()) { const auto& s = effects[size_t(current)].scenes[size_t(std::clamp(scene, 0, int(effects[size_t(current)].scenes.size()) - 1))]; c = s.stops[size_t(std::clamp(stop, 0, int(s.stops.size()) - 1))].color; filled = true; }
        } else {
            const int index = int(item.CtlID) - idSwatch;
            const auto& e = effects[size_t(current)];
            if (index < int(e.colors.size())) { c = e.colors[size_t(index)]; filled = true; }
        }
        fill(item.hDC, r, filled ? rgb(c) : ui::field);
        frame(item.hDC, r, (item.itemState & ODS_FOCUS) ? ui::accent : ui::edge);
    }

    // ---- Canvas: LEDs around the screen; paints the selected scene of a creation.
    bool animated() const { return !custom() || SendMessageW(play, BM_GETCHECK, 0, 0) == BST_CHECKED; }
    std::vector<Color> canvasColors(size_t n) const {
        const auto& e = effects[size_t(current)];
        if (!animated()) {
            const auto& s = e.scenes[size_t(std::clamp(scene, 0, int(e.scenes.size()) - 1))];
            std::vector<Color> colors(n);
            for (size_t i = 0; i < n; ++i) colors[i] = sceneColor(s, (i + .5) / double(n));
            return colors;
        }
        try { return renderEffect(e, int(n), double(GetTickCount64() - started) / 1000); } catch (...) { return std::vector<Color>(n); }
    }
    POINT handlePoint(const CanvasLayout& l, float position) const {
        const size_t n = l.dots.size();
        const size_t i = size_t(std::clamp(int(std::floor(position * float(n))), 0, int(n) - 1));
        const int push = l.dot / 2 + 12;
        return {l.dots[i].x + l.outward[i].x * push, l.dots[i].y + l.outward[i].y * push};
    }
    void paintCanvas(HDC dc, RECT client) const {
        fill(dc, client, ui::field);
        const auto l = layoutCanvas(config, client);
        fill(dc, l.screen, RGB(6, 8, 14));
        frame(dc, l.screen, RGB(70, 80, 110));
        if (l.dots.empty() || effects.empty()) return;
        const auto colors = canvasColors(l.dots.size());
        for (size_t i = 0; i < l.dots.size(); ++i) {
            const RECT r{l.dots[i].x - l.dot / 2, l.dots[i].y - l.dot / 2, l.dots[i].x - l.dot / 2 + l.dot, l.dots[i].y - l.dot / 2 + l.dot};
            fill(dc, r, rgb(colors[i]));
        }
        RECT note = l.screen; InflateRect(&note, -12, -10);
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, ui::muted);
        auto old = SelectObject(dc, small);
        if (!custom()) DrawTextW(dc, L"Aperçu en direct", -1, &note, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        else if (animated()) DrawTextW(dc, L"Lecture de l'effet complet.\nDécoche « Lecture » pour peindre une étape.", -1, &note, DT_CENTER | DT_WORDBREAK);
        else {
            const auto& all = effects[size_t(current)].scenes;
            const auto& s = all[size_t(std::clamp(scene, 0, int(all.size()) - 1))];
            const std::wstring text = L"Étape " + std::to_wstring(scene + 1) + L" sur " + std::to_wstring(effects[size_t(current)].scenes.size()) +
                L"\n\nClic sur le contour : ajouter un repère\nGlisser : déplacer · Double-clic : couleur\nClic droit : supprimer";
            DrawTextW(dc, text.c_str(), -1, &note, DT_CENTER | DT_WORDBREAK);
            // Color marks: a round handle outside the LED where each one starts.
            for (size_t k = 0; k < s.stops.size(); ++k) {
                const POINT p = handlePoint(l, s.stops[k].position);
                const int radius = int(k) == stop ? 9 : 7;
                auto brush = CreateSolidBrush(rgb(s.stops[k].color));
                auto pen = CreatePen(PS_SOLID, int(k) == stop ? 3 : 2, int(k) == stop ? ui::accent : RGB(230, 235, 245));
                auto oldBrush = SelectObject(dc, brush); auto oldPen = SelectObject(dc, pen);
                Ellipse(dc, p.x - radius, p.y - radius, p.x + radius + 1, p.y + radius + 1);
                SelectObject(dc, oldBrush); SelectObject(dc, oldPen); DeleteObject(brush); DeleteObject(pen);
            }
        }
        SelectObject(dc, old);
    }
    // Nearest LED to a canvas point, or -1 when the point is far from the ring.
    int ledAt(const CanvasLayout& l, POINT p, int reach) const {
        int best = -1; long bestDistance = long(reach) * reach;
        for (size_t i = 0; i < l.dots.size(); ++i) {
            const long dx = p.x - l.dots[i].x, dy = p.y - l.dots[i].y, d = dx * dx + dy * dy;
            if (d <= bestDistance) { bestDistance = d; best = int(i); }
        }
        return best;
    }
    int stopAt(const CanvasLayout& l, POINT p) {
        const auto& s = currentScene();
        int best = -1; long bestDistance = 12 * 12;
        for (size_t k = 0; k < s.stops.size(); ++k) {
            const POINT h = handlePoint(l, s.stops[k].position);
            const long dx = p.x - h.x, dy = p.y - h.y, d = dx * dx + dy * dy;
            if (d <= bestDistance) { bestDistance = d; best = int(k); }
        }
        return best;
    }
    // Moves or adds a mark at an LED, keeping the marks sorted and the selection on it.
    void placeStop(int index, int led, size_t leds) {
        auto& s = currentScene();
        ColorStop mark = index >= 0 ? s.stops[size_t(index)] : ColorStop{0, s.stops[size_t(stop)].color};
        mark.position = std::min((float(led) + .5f) / float(leds), .999f);
        if (index >= 0) s.stops.erase(s.stops.begin() + index);
        const auto at = std::upper_bound(s.stops.begin(), s.stops.end(), mark.position, [](float v, const ColorStop& m) { return v < m.position; });
        stop = int(at - s.stops.begin());
        s.stops.insert(at, mark);
    }
    void removeStop(int index) {
        auto& s = currentScene();
        if (s.stops.size() <= 1) { MessageBoxW(window, L"Une étape garde au moins un repère de couleur.", L"Effets", MB_OK | MB_ICONINFORMATION); return; }
        s.stops.erase(s.stops.begin() + index);
        stop = std::min(index, int(s.stops.size()) - 1);
        refresh();
    }
    void canvasMouse(UINT message, POINT p) {
        if (!custom() || animated()) return;
        RECT client{}; GetClientRect(canvas, &client);
        const auto l = layoutCanvas(config, client);
        if (l.dots.empty()) return;
        auto& s = currentScene();
        if (message == WM_LBUTTONDOWN) {
            int k = stopAt(l, p);
            if (k < 0) {
                const int led = ledAt(l, p, l.dot + 14);
                if (led < 0) return;
                if (s.stops.size() >= 64) { MessageBoxW(window, L"Une étape compte au plus 64 repères.", L"Effets", MB_OK | MB_ICONINFORMATION); return; }
                placeStop(-1, led, l.dots.size());
            } else stop = k;
            dragging = true; SetCapture(canvas);
            refresh();
        } else if (message == WM_MOUSEMOVE && dragging) {
            const int led = ledAt(l, p, 4000);
            const int now = int(std::floor(s.stops[size_t(stop)].position * float(l.dots.size())));
            if (led >= 0 && led != now) { placeStop(stop, led, l.dots.size()); refresh(); }
        } else if (message == WM_LBUTTONUP && dragging) {
            dragging = false; ReleaseCapture();
        } else if (message == WM_LBUTTONDBLCLK) {
            const int k = stopAt(l, p);
            if (k >= 0) { stop = k; if (pickColor(window, s.stops[size_t(k)].color)) refresh(); }
        } else if (message == WM_RBUTTONUP) {
            const int k = stopAt(l, p);
            if (k >= 0) removeStop(k);
        }
    }

    // ---- Timeline: one box per scene, with its colors and timing.
    RECT sceneBox(RECT client, int index, int scenes) const {
        const int gap = 6, width = std::min(120, (int(client.right) - gap * (scenes - 1)) / std::max(1, scenes));
        const int left = index * (width + gap);
        return {left, 0, left + width, client.bottom};
    }
    void paintTimeline(HDC dc, RECT client) const {
        fill(dc, client, ui::panel);
        const auto& e = effects[size_t(current)];
        if (e.type != EffectCustom) return;
        const int n = int(e.scenes.size());
        auto old = SelectObject(dc, small);
        SetBkMode(dc, TRANSPARENT);
        for (int k = 0; k < n; ++k) {
            RECT box = sceneBox(client, k, n);
            fill(dc, box, ui::field);
            RECT strip{box.left + 6, box.top + 8, box.right - 6, box.top + 40};
            for (int x = strip.left; x < strip.right; ++x) {
                const RECT column{x, strip.top, x + 1, strip.bottom};
                fill(dc, column, rgb(sceneColor(e.scenes[size_t(k)], (x - strip.left + .5) / double(strip.right - strip.left))));
            }
            SetTextColor(dc, k == scene ? ui::ink : ui::muted);
            const bool roomy = box.right - box.left >= 90;
            const std::wstring text = roomy ? L"Étape " + std::to_wstring(k + 1) + L"\n" + decimal(e.scenes[size_t(k)].hold) + L" s" + (n > 1 ? L" + " + decimal(e.scenes[size_t(k)].fade) + L" s" : L"")
                                            : std::to_wstring(k + 1);
            RECT label{box.left + 4, strip.bottom + 6, box.right - 4, box.bottom - 2};
            DrawTextW(dc, text.c_str(), -1, &label, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
            if (k == scene) { frame(dc, box, ui::accent); InflateRect(&box, -1, -1); frame(dc, box, ui::accent); }
            else frame(dc, box, ui::edge);
        }
        SelectObject(dc, old);
    }
    void timelineClick(POINT p) {
        if (!custom()) return;
        RECT client{}; GetClientRect(timeline, &client);
        const int n = int(effect().scenes.size());
        for (int k = 0; k < n; ++k) {
            const RECT box = sceneBox(client, k, n);
            if (PtInRect(&box, p)) { scene = k; stop = 0; showScene(); InvalidateRect(canvas, nullptr, FALSE); return; }
        }
    }
};

// Child windows drawn off screen and copied in one step: no flicker.
template <class Paint>
void bufferedChild(HWND window, Paint paint) {
    PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps);
    RECT client{}; GetClientRect(window, &client);
    HDC memory = CreateCompatibleDC(dc); HBITMAP bitmap = CreateCompatibleBitmap(dc, client.right, client.bottom);
    auto old = SelectObject(memory, bitmap);
    paint(memory, client);
    BitBlt(dc, 0, 0, client.right, client.bottom, memory, 0, 0, SRCCOPY);
    SelectObject(memory, old); DeleteObject(bitmap); DeleteDC(memory);
    EndPaint(window, &ps);
}

LRESULT CALLBACK canvasProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NCCREATE) SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    auto* editor = reinterpret_cast<EffectsEditor*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_ERASEBKGND) return 1;
    if (!editor || editor->effects.empty()) return DefWindowProcW(window, message, wp, lp);
    try {
        switch (message) {
        case WM_PAINT: bufferedChild(window, [&](HDC dc, RECT r) { editor->paintCanvas(dc, r); }); return 0;
        case WM_LBUTTONDOWN: case WM_MOUSEMOVE: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK: case WM_RBUTTONUP:
            editor->canvasMouse(message, {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}); return 0;
        case WM_CAPTURECHANGED: editor->dragging = false; return 0;
        case WM_SETCURSOR: SetCursor(LoadCursorW(nullptr, editor->custom() && !editor->animated() ? IDC_HAND : IDC_ARROW)); return TRUE;
        }
    } catch (const std::exception&) {}
    return DefWindowProcW(window, message, wp, lp);
}

LRESULT CALLBACK timelineProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NCCREATE) SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    auto* editor = reinterpret_cast<EffectsEditor*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_ERASEBKGND) return 1;
    if (!editor || editor->effects.empty()) return DefWindowProcW(window, message, wp, lp);
    if (message == WM_PAINT) { bufferedChild(window, [&](HDC dc, RECT r) { editor->paintTimeline(dc, r); }); return 0; }
    if (message == WM_LBUTTONDOWN) { editor->timelineClick({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}); return 0; }
    return DefWindowProcW(window, message, wp, lp);
}

LRESULT CALLBACK editorProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    auto* editor = reinterpret_cast<EffectsEditor*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        editor = static_cast<EffectsEditor*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        editor->window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(editor));
    }
    if (!editor) return DefWindowProcW(window, message, wp, lp);
    try {
        switch (message) {
        case WM_CREATE: ui::darkTitle(window); editor->init(); return 0;
        case WM_COMMAND: editor->command(LOWORD(wp), HIWORD(wp)); return 0;
        case WM_CLOSE: editor->close(); return 0;
        case WM_TIMER:
            if (wp == animationTimer && editor->canvas && editor->animated() && ui::foregroundVisible(window)) InvalidateRect(editor->canvas, nullptr, FALSE);
            return 0;
        case WM_DRAWITEM: {
            const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if ((item.CtlID >= UINT(idSwatch) && item.CtlID < UINT(idSwatch + 4)) || item.CtlID == UINT(idStopColor)) editor->drawSwatch(item); else ui::drawButton(item);
            return TRUE;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps);
            ui::bufferedPaint(window, dc, [](HWND h, HDC buffer) { RECT r{}; GetClientRect(h, &r); ui::backgroundPaint(buffer, r.right, r.bottom); ui::card(buffer, {8, 8, r.right - 8, r.bottom - 8}); ui::publishSurface(h, buffer, r.right, r.bottom); });
            EndPaint(window, &ps); return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: return ui::color(message, wp, lp);
        case WM_DESTROY: KillTimer(window, animationTimer); ui::releaseSurface(window); editor->done = true; DeleteObject(editor->font); DeleteObject(editor->small); return 0;
        }
    } catch (const std::exception& e) {
        const std::string what = e.what();
        MessageBoxW(window, std::wstring(what.begin(), what.end()).c_str(), L"Effets", MB_OK | MB_ICONWARNING);
    }
    return DefWindowProcW(window, message, wp, lp);
}

// Diagnostics: with NULLIGHT_SNAPSHOTS set to a folder, the layout probe saves each
// state of the window there as a 32-bit BMP.
void snapshot(HWND window, const std::wstring& what) {
    wchar_t folder[MAX_PATH]{};
    if (!GetEnvironmentVariableW(L"NULLIGHT_SNAPSHOTS", folder, MAX_PATH)) return;
    RECT r{}; GetClientRect(window, &r);
    const int w = r.right, h = r.bottom;
    HDC screen = GetDC(nullptr), memory = CreateCompatibleDC(screen);
    BITMAPINFO info{}; info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); info.bmiHeader.biWidth = w; info.bmiHeader.biHeight = h;
    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap) {
        auto old = SelectObject(memory, bitmap);
        PrintWindow(window, memory, PW_CLIENTONLY | 0x2 /* PW_RENDERFULLCONTENT */);
        SelectObject(memory, old);
        GdiFlush();
        const std::wstring path = std::wstring(folder) + L"\\effects-" + what + L".bmp";
        FILE* f = nullptr;
        if (_wfopen_s(&f, path.c_str(), L"wb") == 0 && f) {
            const DWORD size = DWORD(w) * DWORD(h) * 4;
            BITMAPFILEHEADER header{}; header.bfType = 0x4D42; header.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER); header.bfSize = header.bfOffBits + size;
            fwrite(&header, sizeof(header), 1, f); fwrite(&info.bmiHeader, sizeof(BITMAPINFOHEADER), 1, f); fwrite(bits, size, 1, f);
            fclose(f);
        }
        DeleteObject(bitmap);
    }
    DeleteDC(memory); ReleaseDC(nullptr, screen);
}

bool run(HWND owner, const Config& config, std::vector<Effect>& effects, int& selected, const std::function<void(const Effect&)>& live,
         const std::function<void(const std::vector<Effect>&)>& save, std::vector<std::wstring>* probe) {
    WNDCLASSW cls{}; cls.hInstance = GetModuleHandleW(nullptr); cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    cls.lpfnWndProc = editorProc; cls.lpszClassName = windowClass; RegisterClassW(&cls);
    cls.lpfnWndProc = timelineProc; cls.lpszClassName = timelineClass; RegisterClassW(&cls);
    cls.style = CS_DBLCLKS; cls.lpfnWndProc = canvasProc; cls.lpszClassName = canvasClass; RegisterClassW(&cls);
    EffectsEditor editor; editor.config = config; editor.effects = effects; editor.current = selected; editor.live = live; editor.save = save;
    if (editor.effects.empty()) editor.effects = defaultEffects();
    editor.saved = editor.effects;
    RECT size{0, 0, clientWidth, clientHeight}; AdjustWindowRect(&size, WS_CAPTION | WS_SYSMENU, FALSE);
    const int width = size.right - size.left, height = size.bottom - size.top;
    MONITORINFO monitor{sizeof(monitor)}; GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor);
    RECT parent{}; GetWindowRect(owner, &parent);
    const int x = std::clamp(int((parent.left + parent.right - width) / 2), int(monitor.rcWork.left), std::max(int(monitor.rcWork.left), int(monitor.rcWork.right) - width));
    const int y = std::clamp(int((parent.top + parent.bottom - height) / 2), int(monitor.rcWork.top), std::max(int(monitor.rcWork.top), int(monitor.rcWork.bottom) - height));
    HWND window = CreateWindowExW(WS_EX_DLGMODALFRAME, windowClass, L"Effets lumineux", WS_CAPTION | WS_SYSMENU | WS_VISIBLE | WS_CLIPCHILDREN, x, y, width, height, owner, nullptr, cls.hInstance, &editor);
    if (!window) throw std::runtime_error("Impossible d'ouvrir l'editeur d'effets.");
    if (probe) {
        // Each kind of effect: one with colors, the rainbow (no colors), a free creation.
        auto check = [&](int index, const wchar_t* what) {
            editor.show(index);
            UpdateWindow(window);
            for (const auto& problem : ui::textOverflows(window)) probe->push_back(std::wstring(L"Effets lumineux (") + what + L") : " + problem);
            snapshot(window, what);
        };
        check(0, L"couleur fixe");
        for (size_t i = 0; i < editor.effects.size(); ++i) if (editor.effects[i].type == EffectRainbow) { check(int(i), L"arc-en-ciel"); break; }
        for (size_t i = 0; i < editor.effects.size(); ++i) if (editor.effects[i].type == EffectCustom) { check(int(i), L"création libre"); break; }
        DestroyWindow(window);
        return false;
    }
    EnableWindow(owner, FALSE);
    MSG msg{};
    while (!editor.done) {
        const int result = GetMessageW(&msg, nullptr, 0, 0);
        if (result <= 0) { if (result == 0) PostQuitMessage(int(msg.wParam)); DestroyWindow(window); break; }
        if (!IsDialogMessageW(window, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    EnableWindow(owner, TRUE); SetForegroundWindow(owner);
    effects = editor.saved;
    if (editor.use) selected = editor.current;
    return editor.use;
}
}

bool editEffects(HWND owner, const Config& config, std::vector<Effect>& effects, int& selected, const std::function<void(const Effect&)>& live,
                 const std::function<void(const std::vector<Effect>&)>& save) {
    return run(owner, config, effects, selected, live, save, nullptr);
}
std::vector<std::wstring> effectsEditorTextOverflows(HWND owner, const Config& config) {
    std::vector<std::wstring> problems;
    auto effects = defaultEffects(); int selected = 0;
    run(owner, config, effects, selected, nullptr, nullptr, &problems);
    return problems;
}
}
