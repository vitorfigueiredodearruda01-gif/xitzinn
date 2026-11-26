#pragma once
#include "common.h"
#include "config.h"

// Black / grey control panel, drawn by hand with GDI+ (no external UI library).
class Menu {
public:
    static constexpr int W = 560;
    static constexpr int H = 424;

    HWND hwnd = nullptr;
    bool visible = true;

    bool create(HINSTANCE hi, Config* c, AppStatus* s) {
        cfg = c; st = s;
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = proc;
        wc.hInstance = hi;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"MtaExtPanel";
        RegisterClassExW(&wc);

        int x = (GetSystemMetrics(SM_CXSCREEN) - W) / 2;
        int y = (GetSystemMetrics(SM_CYSCREEN) - H) / 2;
        hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"MtaExtPanel", L"MTA External",
                               WS_POPUP, x, y, W, H, nullptr, nullptr, hi, this);
        if (!hwnd) return false;

        back = new Bitmap(W, H, PixelFormat32bppPARGB);
        G = new Graphics(back);
        G->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        fR = new Font(L"Segoe UI", 12.0f, FontStyleRegular, UnitPixel);
        fB = new Font(L"Segoe UI", 13.0f, FontStyleBold, UnitPixel);
        if (!fR->IsAvailable()) { delete fR; fR = new Font(L"Arial", 12.0f, FontStyleRegular, UnitPixel); }
        if (!fB->IsAvailable()) { delete fB; fB = new Font(L"Arial", 13.0f, FontStyleBold, UnitPixel); }

        ShowWindow(hwnd, SW_SHOW);
        SetTimer(hwnd, 1, 16, nullptr);
        return true;
    }

    ~Menu() {
        if (hwnd) { KillTimer(hwnd, 1); DestroyWindow(hwnd); }
        delete G; delete back; delete fR; delete fB;
    }

    void toggle() {
        visible = !visible;
        ShowWindow(hwnd, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
    }

    bool binding() const { return bindId >= 0; }

    // call every loop: captures the next key while a bind box is armed
    void poll() {
        if (bindId < 0) return;
        if (!bindArmed) {
            for (int vk = 2; vk < 255; ++vk)
                if (GetAsyncKeyState(vk) & 0x8000) return; // wait until everything is released
            bindArmed = true;
            return;
        }
        for (int vk = 2; vk < 255; ++vk) {
            if (!(GetAsyncKeyState(vk) & 0x8000)) continue;
            if (vk == VK_ESCAPE) { bindId = -1; return; }
            if (bindTarget) *bindTarget = vk;
            bindId = -1;
            return;
        }
    }

private:
    Config*    cfg = nullptr;
    AppStatus* st = nullptr;
    Bitmap*    back = nullptr;
    Graphics*  G = nullptr;
    Font*      fR = nullptr;
    Font*      fB = nullptr;

    // input
    float mx = -1, my = -1;
    bool  down = false, pressed = false;
    int   idc = 0, activeSlider = -1;
    int   bindId = -1;
    bool  bindArmed = false;
    int*  bindTarget = nullptr;
    int   tab = 0;

    // layout cursor
    float cx = 0, cy = 0, cw = 0;

    // palette: black + grey
    const Color cBG      { 255, 13, 13, 13 };
    const Color cTitle   { 255, 9, 9, 9 };
    const Color cSide    { 255, 17, 17, 17 };
    const Color cSideHot { 255, 24, 24, 24 };
    const Color cBorder  { 255, 44, 44, 44 };
    const Color cWidget  { 255, 30, 30, 30 };
    const Color cHot     { 255, 42, 42, 42 };
    const Color cAccent  { 255, 205, 205, 205 };
    const Color cMid     { 255, 120, 120, 120 };
    const Color cText    { 255, 210, 210, 210 };
    const Color cDim     { 255, 112, 112, 112 };

    // ---------------------------------------------------------------- helpers
    bool hit(float x, float y, float w, float h) const { return mx >= x && mx < x + w && my >= y && my < y + h; }

    void fill(float x, float y, float w, float h, const Color& c) {
        SolidBrush b(c);
        G->FillRectangle(&b, x, y, w, h);
    }
    void outline(float x, float y, float w, float h, const Color& c) {
        Pen p(c, 1.0f);
        G->DrawRectangle(&p, x, y, w - 1.f, h - 1.f);
    }
    void text(const wchar_t* s, float x, float y, float w, const Color& c,
              StringAlignment al = StringAlignmentNear, bool bold = false) {
        StringFormat sf;
        sf.SetAlignment(al);
        sf.SetFormatFlags(StringFormatFlagsNoWrap);
        SolidBrush b(c);
        G->DrawString(s, -1, bold ? fB : fR, RectF(x, y, w, 20.f), &sf, &b);
    }

    static std::wstring keyName(int vk) {
        switch (vk) {
        case 0: return L"none";
        case VK_LBUTTON: return L"Mouse 1";
        case VK_RBUTTON: return L"Mouse 2";
        case VK_MBUTTON: return L"Mouse 3";
        case VK_XBUTTON1: return L"Mouse 4";
        case VK_XBUTTON2: return L"Mouse 5";
        default: break;
        }
        LONG sc = (LONG)MapVirtualKeyW((UINT)vk, MAPVK_VK_TO_VSC) << 16;
        switch (vk) {
        case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
        case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_RCONTROL: case VK_RMENU:
            sc |= (1 << 24); break;
        default: break;
        }
        wchar_t b[32] = {};
        if (GetKeyNameTextW(sc, b, 31) > 0) return b;
        wchar_t t[16];
        _snwprintf(t, 15, L"VK 0x%02X", vk);
        return t;
    }

    // ---------------------------------------------------------------- widgets
    void header(const wchar_t* s) {
        text(s, cx, cy + 4, cw, cDim, StringAlignmentNear, true);
        fill(cx, cy + 24, cw, 1, cBorder);
        cy += 30;
    }

    void checkbox(const wchar_t* label, bool& v) {
        const float rh = 30.f;
        bool hot = hit(cx, cy, cw, rh);
        if (hot) fill(cx - 6, cy, cw + 12, rh, cSideHot);
        text(label, cx, cy + 6, cw - 50, cText);

        float sx = cx + cw - 38.f, sy = cy + 7.f;
        fill(sx, sy, 34, 16, v ? cMid : cWidget);
        outline(sx, sy, 34, 16, cBorder);
        fill(v ? sx + 34 - 14 : sx + 2, sy + 2, 12, 12, v ? cAccent : Color(255, 85, 85, 85));

        if (hot && pressed) { v = !v; pressed = false; }
        cy += rh;
    }

    void slider(const wchar_t* label, float& v, float mn, float mxv, const wchar_t* unit, int dec = 0) {
        const float rh = 44.f;
        const int id = ++idc;
        text(label, cx, cy + 4, cw, cText);

        wchar_t b[48];
        if (dec == 0) _snwprintf(b, 47, L"%d%ls", (int)(v + 0.5f), unit);
        else          _snwprintf(b, 47, L"%.1f%ls", (double)v, unit);
        text(b, cx, cy + 4, cw, cAccent, StringAlignmentFar);

        const float tx = cx, ty = cy + 31.f, tw = cw;
        if (pressed && hit(cx, cy + 22, cw, 20)) { activeSlider = id; pressed = false; }
        if (activeSlider == id) {
            if (down) {
                float t = clampf((mx - tx) / tw, 0.f, 1.f);
                v = mn + t * (mxv - mn);
                if (dec == 0) v = std::floor(v + 0.5f);
            } else activeSlider = -1;
        }
        const float t = clampf((v - mn) / (mxv - mn), 0.f, 1.f);
        fill(tx, ty, tw, 4, cWidget);
        fill(tx, ty, tw * t, 4, cMid);
        G->SetSmoothingMode(SmoothingModeAntiAlias);
        SolidBrush kb(cAccent);
        G->FillEllipse(&kb, tx + tw * t - 6.f, ty + 2.f - 6.f, 12.f, 12.f);
        G->SetSmoothingMode(SmoothingModeNone);
        cy += rh;
    }

    void combo(const wchar_t* label, int& v, const wchar_t* const* items, int n) {
        const float rh = 30.f;
        text(label, cx, cy + 6, cw - 140, cText);
        float bx = cx + cw - 130.f, by = cy + 3.f;
        bool hot = hit(bx, by, 130, 24);
        fill(bx, by, 130, 24, hot ? cHot : cWidget);
        outline(bx, by, 130, 24, cBorder);
        text(items[clampi(v, 0, n - 1)], bx, by + 3, 130, cAccent, StringAlignmentCenter);
        if (hot && pressed) { v = (v + 1) % n; pressed = false; }
        cy += rh;
    }

    void keybind(const wchar_t* label, int& vk) {
        const float rh = 30.f;
        const int id = ++idc;
        text(label, cx, cy + 6, cw - 140, cText);
        float bx = cx + cw - 130.f, by = cy + 3.f;
        bool hot = hit(bx, by, 130, 24);
        bool wait = (bindId == id);
        fill(bx, by, 130, 24, hot || wait ? cHot : cWidget);
        outline(bx, by, 130, 24, wait ? cMid : cBorder);
        std::wstring n = wait ? L"press a key..." : keyName(vk);
        text(n.c_str(), bx, by + 3, 130, wait ? cText : cAccent, StringAlignmentCenter);
        if (hot && pressed) { bindId = id; bindArmed = false; bindTarget = &vk; pressed = false; }
        cy += rh;
    }

    bool button(const wchar_t* label) {
        const float rh = 32.f;
        bool hot = hit(cx, cy + 2, cw, 26);
        fill(cx, cy + 2, cw, 26, hot ? cHot : cWidget);
        outline(cx, cy + 2, cw, 26, cBorder);
        text(label, cx, cy + 7, cw, cText, StringAlignmentCenter);
        bool clicked = hot && pressed;
        if (clicked) pressed = false;
        cy += rh + 4.f;
        return clicked;
    }

    // ---------------------------------------------------------------- frame
    void draw() {
        idc = 0;
        G->SetSmoothingMode(SmoothingModeNone);
        G->Clear(cBG);

        // title bar
        fill(0, 0, W, 36, cTitle);
        fill(0, 35, W, 1, cBorder);
        text(L"MTA  EXTERNAL", 16, 9, 220, cText, StringAlignmentNear, true);

        {   // close (hides the panel)
            float x = W - 34.f, y = 4.f;
            bool hot = hit(x, y, 28, 28);
            if (hot) fill(x, y, 28, 28, cHot);
            Pen p(hot ? cAccent : cDim, 1.0f);
            G->DrawLine(&p, x + 9, y + 9, x + 19, y + 19);
            G->DrawLine(&p, x + 19, y + 9, x + 9, y + 19);
            if (hot && pressed) { pressed = false; visible = false; ShowWindow(hwnd, SW_HIDE); }
        }

        // sidebar
        fill(0, 36, 132, H - 36, cSide);
        fill(132, 36, 1, H - 36, cBorder);
        static const wchar_t* tabs[3] = { L"ESP", L"AIMBOT", L"SETTINGS" };
        for (int i = 0; i < 3; ++i) {
            float y = 50.f + i * 36.f;
            bool sel = (tab == i), hot = hit(0, y, 132, 34);
            if (sel) fill(0, y, 132, 34, cWidget);
            else if (hot) fill(0, y, 132, 34, cSideHot);
            if (sel) fill(0, y, 3, 34, cAccent);
            text(tabs[i], 18, y + 8, 100, sel ? cText : cDim, StringAlignmentNear, sel);
            if (hot && pressed) { tab = i; pressed = false; }
        }

        // status block
        {
            float y = H - 112.f;
            fill(14, y - 8, 104, 1, cBorder);
            fill(14, y + 4, 6, 6, st->attached ? cAccent : cDim);
            const wchar_t* l1 = st->attached ? L"attached"
                              : (st->err == ERROR_ACCESS_DENIED ? L"run as admin" : L"waiting for game");
            text(l1, 26, y, 100, st->attached ? cText : cDim);
            wchar_t b[48];
            _snwprintf(b, 47, L"%ls", st->inGame ? L"in game" : L"not in game");
            text(b, 14, y + 20, 110, cDim);
            _snwprintf(b, 47, L"players: %d", st->peds);
            text(b, 14, y + 40, 110, cDim);
            _snwprintf(b, 47, L"aim: %ls", st->aimState);
            text(b, 14, y + 60, 116, cDim);
        }

        // content
        cx = 154.f; cy = 50.f; cw = (float)W - 154.f - 22.f;
        if (tab == 0) tabEsp();
        else if (tab == 1) tabAim();
        else tabSettings();

        outline(0, 0, W, H, cBorder);
        pressed = false;
    }

    void tabEsp() {
        header(L"VISUALS");
        checkbox(L"Enable ESP", cfg->esp);
        checkbox(L"Box", cfg->espBox);
        checkbox(L"Health bar", cfg->espHealth);
        checkbox(L"Armor bar", cfg->espArmor);
        checkbox(L"Distance", cfg->espDist);
        checkbox(L"Snaplines", cfg->espLines);
        slider(L"ESP distance", cfg->espMaxDist, 20.f, 1000.f, L" m");
        static const wchar_t* names[kColorCount] = { kColors[0].name, kColors[1].name, kColors[2].name, kColors[3].name, kColors[4].name };
        combo(L"Color", cfg->espColor, names, kColorCount);
    }

    void tabAim() {
        header(L"AIMBOT");
        checkbox(L"Enable aimbot", cfg->aim);
        keybind(L"Aim key", cfg->aimKey);
        static const wchar_t* bones[3] = { L"Head", L"Chest", L"Pelvis" };
        combo(L"Target bone", cfg->aimBone, bones, 3);
        slider(L"FOV", cfg->aimFov, 10.f, 800.f, L" px");
        checkbox(L"Draw FOV circle", cfg->aimFovShow);
        slider(L"Aim distance", cfg->aimMaxDist, 10.f, 500.f, L" m");
        slider(L"Smoothing", cfg->aimSmooth, 1.f, 30.f, L"", 1);
        checkbox(L"Sticky target", cfg->aimSticky);
    }

    void tabSettings() {
        header(L"SETTINGS");
        keybind(L"Show / hide panel", cfg->menuKey);
        keybind(L"Unload", cfg->exitKey);
        cy += 8.f;
        if (button(L"Save config")) cfg->save();
        if (button(L"Reset aim calibration")) {
            cfg->aimInvH = cfg->aimInvV = false;
            cfg->calH = cfg->calV = false;
            st->resetCal = true;
        }
        if (button(L"Unload")) st->quit = true;
        cy += 6.f;
        wchar_t b[96];
        _snwprintf(b, 95, L"axis calibration:  H %ls   V %ls",
                   cfg->calH ? L"locked" : L"learning", cfg->calV ? L"locked" : L"learning");
        text(b, cx, cy, cw, cDim);
    }

    void blit(HDC dc) {
        Graphics sg(dc);
        sg.DrawImage(back, 0, 0);
    }

    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        Menu* self = (Menu*)GetWindowLongPtrW(h, GWLP_USERDATA);
        if (m == WM_NCCREATE) {
            self = (Menu*)((CREATESTRUCTW*)l)->lpCreateParams;
            SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
        }
        if (!self || !self->G) return DefWindowProcW(h, m, w, l);

        switch (m) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            self->draw();
            self->blit(dc);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_TIMER:
            if (self->visible) {
                self->draw();
                HDC dc = GetDC(h);
                self->blit(dc);
                ReleaseDC(h, dc);
            }
            return 0;
        case WM_MOUSEMOVE:
            self->mx = (float)(short)LOWORD(l);
            self->my = (float)(short)HIWORD(l);
            return 0;
        case WM_LBUTTONDOWN:
            self->mx = (float)(short)LOWORD(l);
            self->my = (float)(short)HIWORD(l);
            self->down = true;
            self->pressed = true;
            SetCapture(h);
            return 0;
        case WM_LBUTTONUP:
            self->down = false;
            ReleaseCapture();
            return 0;
        case WM_NCHITTEST: {
            POINT p{ (short)LOWORD(l), (short)HIWORD(l) };
            ScreenToClient(h, &p);
            if (p.y >= 0 && p.y < 36 && p.x < W - 40) return HTCAPTION;
            return HTCLIENT;
        }
        default: break;
        }
        return DefWindowProcW(h, m, w, l);
    }
};
