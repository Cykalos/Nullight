#include "effects_editor.h"
#include "ui.h"
#include <commctrl.h>
#include <commdlg.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace nl {
namespace {
enum : int { idUse = 1, idClose = 2, idSwatch = 60, idNew = 70, idDuplicate = 71, idDelete = 72, idList = 73,
             idName = 80, idType = 81, idCount = 82, idSpeed = 83, idSize = 84, idReverse = 85 };
constexpr UINT_PTR animationTimer = 1;
constexpr wchar_t windowClass[] = L"NullightEffects", previewClass[] = L"NullightEffectPreview";

struct EffectsEditor {
    HWND window = nullptr, list = nullptr, name = nullptr, type = nullptr, count = nullptr, speed = nullptr, size = nullptr,
         reverse = nullptr, help = nullptr, status = nullptr, preview = nullptr, swatches[4]{};
    HFONT font = nullptr;
    Config config;
    std::vector<Effect> effects;
    int current = 0;
    bool loading = false, done = false, use = false, probe = false;
    std::function<void(const Effect&)> live;
    ULONGLONG started = GetTickCount64();

    HWND add(const wchar_t* cls, const wchar_t* text, int x, int y, int w, int h, int id = 0, DWORD style = 0) {
        HWND control = _wcsicmp(cls, WC_COMBOBOXW) == 0 ? ui::createCombo(window, text, style, x, y, w, h, id)
            : CreateWindowExW(0, cls, text, WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS | style, x, y, w, h, window, reinterpret_cast<HMENU>(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        if (_wcsicmp(cls, L"BUTTON") == 0 && !(style & BS_OWNERDRAW)) ui::style(control, id == idUse ? 1 : 0);
        else if (_wcsicmp(cls, L"STATIC") == 0 || _wcsicmp(cls, L"EDIT") == 0) ui::style(control, 0);
        return control;
    }
    void init() {
        font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        add(L"STATIC", L"MES EFFETS", 24, 22, 236, 24);
        list = add(WC_LISTBOXW, L"", 24, 50, 236, 380, idList, LBS_NOTIFY | WS_VSCROLL | WS_BORDER | WS_TABSTOP | LBS_NOINTEGRALHEIGHT);
        add(L"BUTTON", L"Nouveau", 24, 440, 113, 34, idNew, WS_TABSTOP);
        add(L"BUTTON", L"Dupliquer", 147, 440, 113, 34, idDuplicate, WS_TABSTOP);
        add(L"BUTTON", L"Supprimer", 24, 482, 236, 34, idDelete, WS_TABSTOP);
        add(L"STATIC", L"RÉGLAGES", 290, 22, 390, 24);
        add(L"STATIC", L"Nom", 290, 55, 100, 24);
        name = add(L"EDIT", L"", 400, 52, 280, 26, idName, WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL);
        SendMessageW(name, EM_SETLIMITTEXT, 40, 0);
        add(L"STATIC", L"Type", 290, 95, 100, 24);
        type = add(WC_COMBOBOXW, L"", 400, 90, 280, 300, idType, CBS_DROPDOWNLIST | WS_TABSTOP);
        for (int t = 0; t < EffectTypeCount; ++t) SendMessageW(type, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(effectTypeName(t)));
        add(L"STATIC", L"Couleurs", 290, 137, 100, 24);
        for (int i = 0; i < 4; ++i) {
            swatches[i] = add(L"BUTTON", L"", 400 + i * 72, 132, 62, 32, idSwatch + i, BS_OWNERDRAW | WS_TABSTOP);
            ui::tooltip(swatches[i], L"Clique pour choisir cette couleur.");
        }
        add(L"STATIC", L"Nombre", 290, 177, 100, 24);
        count = add(WC_COMBOBOXW, L"", 400, 172, 120, 200, idCount, CBS_DROPDOWNLIST | WS_TABSTOP);
        for (auto s : {L"1 couleur", L"2 couleurs", L"3 couleurs", L"4 couleurs"}) SendMessageW(count, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        add(L"STATIC", L"Vitesse (%)", 290, 217, 105, 24);
        speed = add(L"EDIT", L"", 400, 214, 105, 26, idSpeed, WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL);
        ui::tooltip(speed, L"10 à 500 %. 100 % = vitesse normale.");
        add(L"STATIC", L"Taille (%)", 290, 257, 105, 24);
        size = add(L"EDIT", L"", 400, 254, 105, 26, idSize, WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL);
        ui::tooltip(size, L"5 à 100 %. Son rôle dépend du type : longueur de traîne, densité, nombre de répétitions ou profondeur.");
        reverse = add(L"BUTTON", L"Sens inverse", 290, 294, 250, 26, idReverse, BS_AUTOCHECKBOX | WS_TABSTOP);
        help = add(L"STATIC", L"", 290, 334, 390, 110);
        add(L"STATIC", L"APERÇU", 710, 22, 266, 24);
        preview = CreateWindowExW(0, previewClass, L"", WS_VISIBLE | WS_CHILD, 710, 52, 266, 190, window, nullptr, GetModuleHandleW(nullptr), this);
        status = add(L"STATIC", L"", 710, 256, 266, 120);
        add(L"BUTTON", L"Utiliser cet effet", 24, 548, 236, 38, idUse, WS_TABSTOP | BS_DEFPUSHBUTTON);
        add(L"BUTTON", L"Fermer", 290, 548, 155, 38, idClose, WS_TABSTOP);
        fillList();
        show(current);
        SetTimer(window, animationTimer, 33, nullptr);
    }
    void fillList() {
        SendMessageW(list, LB_RESETCONTENT, 0, 0);
        for (const auto& e : effects) SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(e.name.c_str()));
    }
    static std::wstring percent(float v) { return std::to_wstring(int(std::lround(v * 100))); }
    void show(int index) {
        if (effects.empty()) effects.push_back(Effect{});
        current = std::clamp(index, 0, int(effects.size()) - 1);
        const auto& e = effects[size_t(current)];
        loading = true;
        SendMessageW(list, LB_SETCURSEL, current, 0);
        ui::setText(name, e.name);
        SendMessageW(type, CB_SETCURSEL, e.type, 0);
        SendMessageW(count, CB_SETCURSEL, e.colors.size() - 1, 0);
        ui::setText(speed, percent(e.speed));
        ui::setText(size, percent(e.size));
        SendMessageW(reverse, BM_SETCHECK, e.reverse ? BST_CHECKED : BST_UNCHECKED, 0);
        loading = false;
        refresh();
    }
    void refresh() {
        const auto& e = effects[size_t(current)];
        ui::setText(help, effectTypeHelp(e.type));
        for (int i = 0; i < 4; ++i) { EnableWindow(swatches[i], i < int(e.colors.size())); InvalidateRect(swatches[i], nullptr, FALSE); }
        ui::setText(status, live ? L"Si le ruban est en mode « Effet lumineux », il suit cet effet en direct.\nSinon, « Utiliser cet effet » l'envoie au ruban."
                                 : L"« Utiliser cet effet » l'envoie au ruban.");
        if (live) live(e);
    }
    // Reads the controls into the current effect; incomplete numbers are ignored
    // until they become valid, so typing never shows an error.
    void read(int changed) {
        if (loading) return;
        auto& e = effects[size_t(current)];
        auto number = [](HWND h, float& target, float low, float high) {
            wchar_t text[16]{}; GetWindowTextW(h, text, 16);
            try { const float v = std::stof(text) / 100; if (v >= low && v <= high) target = v; } catch (...) {}
        };
        if (changed == idName) {
            wchar_t text[64]{}; GetWindowTextW(name, text, 64);
            std::wstring value = text; value.erase(std::remove_if(value.begin(), value.end(), [](wchar_t c) { return c == L'|'; }), value.end());
            if (value.empty()) return;
            e.name = value;
            SendMessageW(list, LB_DELETESTRING, current, 0);
            SendMessageW(list, LB_INSERTSTRING, current, reinterpret_cast<LPARAM>(e.name.c_str()));
            SendMessageW(list, LB_SETCURSEL, current, 0);
            return;
        }
        if (changed == idType) e.type = std::clamp(int(SendMessageW(type, CB_GETCURSEL, 0, 0)), 0, EffectTypeCount - 1);
        if (changed == idCount) {
            const size_t n = size_t(std::clamp(int(SendMessageW(count, CB_GETCURSEL, 0, 0)) + 1, 1, 4));
            const Color extra[]{{1, .35f, 0}, {.2f, .4f, 1}, {1, 0, .6f}};
            while (e.colors.size() < n) e.colors.push_back(extra[(e.colors.size() - 1) % 3]);
            e.colors.resize(n);
        }
        if (changed == idSpeed) number(speed, e.speed, .1f, 5);
        if (changed == idSize) number(size, e.size, .05f, 1);
        if (changed == idReverse) e.reverse = SendMessageW(reverse, BM_GETCHECK, 0, 0) == BST_CHECKED;
        refresh();
    }
    void pickColor(int index) {
        auto& e = effects[size_t(current)];
        if (index >= int(e.colors.size())) return;
        static COLORREF custom[16]{RGB(255, 199, 140), RGB(255, 255, 255), RGB(255, 120, 30), RGB(30, 90, 255), RGB(255, 0, 140), RGB(0, 220, 255), RGB(140, 40, 255), RGB(255, 40, 40)};
        const auto c = e.colors[size_t(index)];
        CHOOSECOLORW dialog{}; dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = window; dialog.lpCustColors = custom;
        dialog.Flags = CC_FULLOPEN | CC_RGBINIT | CC_ANYCOLOR;
        dialog.rgbResult = RGB(int(c.r * 255 + .5f), int(c.g * 255 + .5f), int(c.b * 255 + .5f));
        if (!ChooseColorW(&dialog)) return;
        e.colors[size_t(index)] = {GetRValue(dialog.rgbResult) / 255.f, GetGValue(dialog.rgbResult) / 255.f, GetBValue(dialog.rgbResult) / 255.f};
        refresh();
    }
    void command(int id, int code) {
        if (id == idList && code == LBN_SELCHANGE) { show(int(SendMessageW(list, LB_GETCURSEL, 0, 0))); return; }
        if ((id == idName || id == idSpeed || id == idSize) && code == EN_CHANGE) { read(id); return; }
        if ((id == idType || id == idCount) && code == CBN_SELCHANGE) { read(id); return; }
        if (code != BN_CLICKED) return;
        if (id == idReverse) read(id);
        else if (id >= idSwatch && id < idSwatch + 4) pickColor(id - idSwatch);
        else if (id == idNew || id == idDuplicate) {
            Effect e = id == idNew ? Effect{} : effects[size_t(current)];
            e.name = id == idNew ? L"Nouvel effet" : e.name + L" (copie)";
            if (e.name.size() > 40) e.name.resize(40);
            effects.insert(effects.begin() + current + 1, e);
            fillList(); show(current + 1);
            SetFocus(name); SendMessageW(name, EM_SETSEL, 0, -1);
        } else if (id == idDelete) {
            if (effects.size() <= 1) { MessageBoxW(window, L"Garde au moins un effet dans la liste.", L"Effets", MB_OK | MB_ICONINFORMATION); return; }
            const std::wstring text = L"Supprimer « " + effects[size_t(current)].name + L" » ?";
            if (MessageBoxW(window, text.c_str(), L"Effets", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
            effects.erase(effects.begin() + current);
            fillList(); show(std::min(current, int(effects.size()) - 1));
        } else if (id == idUse) { use = true; DestroyWindow(window); }
        else if (id == idClose) DestroyWindow(window);
    }
    void drawSwatch(const DRAWITEMSTRUCT& item) {
        const int index = int(item.CtlID) - idSwatch;
        const auto& e = effects[size_t(current)];
        RECT r = item.rcItem;
        auto back = CreateSolidBrush(ui::panel); FillRect(item.hDC, &r, back); DeleteObject(back);
        InflateRect(&r, -2, -2);
        if (index < int(e.colors.size())) {
            const auto c = e.colors[size_t(index)];
            auto fill = CreateSolidBrush(RGB(int(c.r * 255 + .5f), int(c.g * 255 + .5f), int(c.b * 255 + .5f)));
            FillRect(item.hDC, &r, fill); DeleteObject(fill);
        }
        auto edge = CreateSolidBrush((item.itemState & ODS_FOCUS) ? ui::accent : ui::edge);
        FrameRect(item.hDC, &r, edge); DeleteObject(edge);
    }
    // Animated ring of LEDs around a 16:9 screen, in the chosen colors.
    void paintPreview(HDC dc, RECT client) const {
        auto back = CreateSolidBrush(ui::panel); FillRect(dc, &client, back); DeleteObject(back);
        const int ring = 12, gap = 4, w = client.right - 2 * (ring + gap) - 8, h = std::min(int(w * 9 / 16), int(client.bottom) - 2 * (ring + gap) - 8);
        const int width = h * 16 / 9, left = (client.right - width) / 2, top = (client.bottom - h) / 2;
        RECT screen{left, top, left + width, top + h};
        auto dark = CreateSolidBrush(RGB(6, 8, 14)); FillRect(dc, &screen, dark); DeleteObject(dark);
        const auto points = physicalPositions(config);
        if (points.empty() || effects.empty()) return;
        std::vector<Color> colors;
        try { colors = renderEffect(effects[size_t(current)], int(points.size()), double(GetTickCount64() - started) / 1000); } catch (...) { return; }
        int perEdge[4]{};
        for (const auto& p : points) { const float d[]{p.y, 1 - p.x, 1 - p.y, p.x}; ++perEdge[std::min_element(d, d + 4) - d]; }
        float spacing = float(ring);
        for (int e = 0; e < 4; ++e) if (perEdge[e]) spacing = std::min(spacing, float(e % 2 == 0 ? width : h) / float(perEdge[e]));
        const int dot = std::clamp(int(spacing) - 1, 2, ring);
        for (size_t i = 0; i < points.size(); ++i) {
            const auto p = points[i];
            const float d[]{p.y, 1 - p.x, 1 - p.y, p.x};
            const int edge = int(std::min_element(d, d + 4) - d), out = gap + ring / 2;
            const int x = screen.left + int(std::clamp(p.x, 0.f, 1.f) * width), y = screen.top + int(std::clamp(p.y, 0.f, 1.f) * h);
            const POINT c = edge == 0 ? POINT{x, screen.top - out} : edge == 1 ? POINT{screen.right + out, y} : edge == 2 ? POINT{x, screen.bottom + out} : POINT{screen.left - out, y};
            RECT r{c.x - dot / 2, c.y - dot / 2, c.x - dot / 2 + dot, c.y - dot / 2 + dot};
            auto brush = CreateSolidBrush(RGB(int(colors[i].r * 255 + .5f), int(colors[i].g * 255 + .5f), int(colors[i].b * 255 + .5f)));
            FillRect(dc, &r, brush); DeleteObject(brush);
        }
        auto frame = CreateSolidBrush(RGB(70, 80, 110)); FrameRect(dc, &screen, frame); DeleteObject(frame);
    }
};

LRESULT CALLBACK previewProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    auto* editor = reinterpret_cast<EffectsEditor*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    if (message == WM_ERASEBKGND) return 1;
    if (message == WM_PAINT && editor) {
        // Drawn off screen and copied in one step: smooth animation, no flicker.
        PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps);
        RECT client{}; GetClientRect(window, &client);
        HDC memory = CreateCompatibleDC(dc); HBITMAP bitmap = CreateCompatibleBitmap(dc, client.right, client.bottom);
        auto old = SelectObject(memory, bitmap);
        editor->paintPreview(memory, client);
        BitBlt(dc, 0, 0, client.right, client.bottom, memory, 0, 0, SRCCOPY);
        SelectObject(memory, old); DeleteObject(bitmap); DeleteDC(memory);
        EndPaint(window, &ps);
        return 0;
    }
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
        case WM_TIMER: if (wp == animationTimer && editor->preview && ui::foregroundVisible(window)) InvalidateRect(editor->preview, nullptr, FALSE); return 0;
        case WM_DRAWITEM: {
            const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if (item.CtlID >= UINT(idSwatch) && item.CtlID < UINT(idSwatch + 4)) editor->drawSwatch(item); else ui::drawButton(item);
            return TRUE;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps);
            ui::bufferedPaint(window, dc, [](HWND h, HDC buffer) { RECT r{}; GetClientRect(h, &r); ui::backgroundPaint(buffer, r.right, r.bottom); ui::card(buffer, {8, 8, r.right - 8, r.bottom - 8}); ui::publishSurface(h, buffer, r.right, r.bottom); });
            EndPaint(window, &ps); return 0;
        }
        case WM_ERASEBKGND: { RECT r{}; GetClientRect(window, &r); auto b = CreateSolidBrush(ui::panel); FillRect(reinterpret_cast<HDC>(wp), &r, b); DeleteObject(b); return 1; }
        case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: return ui::color(message, wp, lp);
        case WM_DESTROY: KillTimer(window, animationTimer); ui::releaseSurface(window); editor->done = true; DeleteObject(editor->font); return 0;
        }
    } catch (const std::exception& e) {
        const std::string what = e.what();
        MessageBoxW(window, std::wstring(what.begin(), what.end()).c_str(), L"Effets", MB_OK | MB_ICONWARNING);
    }
    return DefWindowProcW(window, message, wp, lp);
}

bool run(HWND owner, const Config& config, std::vector<Effect>& effects, int& selected, const std::function<void(const Effect&)>& live, std::vector<std::wstring>* probe) {
    WNDCLASSW cls{}; cls.hInstance = GetModuleHandleW(nullptr); cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    cls.lpfnWndProc = editorProc; cls.lpszClassName = windowClass; RegisterClassW(&cls);
    cls.lpfnWndProc = previewProc; cls.lpszClassName = previewClass; RegisterClassW(&cls);
    EffectsEditor editor; editor.config = config; editor.effects = effects; editor.current = selected; editor.live = live; editor.probe = probe != nullptr;
    if (editor.effects.empty()) editor.effects = defaultEffects();
    RECT size{0, 0, 1000, 606}; AdjustWindowRect(&size, WS_CAPTION | WS_SYSMENU, FALSE);
    const int width = size.right - size.left, height = size.bottom - size.top;
    MONITORINFO monitor{sizeof(monitor)}; GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor);
    RECT parent{}; GetWindowRect(owner, &parent);
    const int x = std::clamp(int((parent.left + parent.right - width) / 2), int(monitor.rcWork.left), std::max(int(monitor.rcWork.left), int(monitor.rcWork.right) - width));
    const int y = std::clamp(int((parent.top + parent.bottom - height) / 2), int(monitor.rcWork.top), std::max(int(monitor.rcWork.top), int(monitor.rcWork.bottom) - height));
    HWND window = CreateWindowExW(WS_EX_DLGMODALFRAME, windowClass, L"Effets lumineux", WS_CAPTION | WS_SYSMENU | WS_VISIBLE | WS_CLIPCHILDREN, x, y, width, height, owner, nullptr, cls.hInstance, &editor);
    if (!window) throw std::runtime_error("Impossible d'ouvrir l'editeur d'effets.");
    if (probe) {
        for (const auto& problem : ui::textOverflows(window)) probe->push_back(L"Effets lumineux : " + problem);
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
    effects = editor.effects;
    selected = editor.current;
    return editor.use;
}
}

bool editEffects(HWND owner, const Config& config, std::vector<Effect>& effects, int& selected, const std::function<void(const Effect&)>& live) {
    return run(owner, config, effects, selected, live, nullptr);
}
std::vector<std::wstring> effectsEditorTextOverflows(HWND owner, const Config& config) {
    std::vector<std::wstring> problems;
    auto effects = defaultEffects(); int selected = 0;
    run(owner, config, effects, selected, nullptr, &problems);
    return problems;
}
}
