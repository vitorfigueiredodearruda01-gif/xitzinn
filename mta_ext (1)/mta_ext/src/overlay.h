#pragma once
#include "common.h"
#include "config.h"
#include "game.h"
#include "aimbot.h"

// Click-through, per-pixel-alpha window drawn with GDI+ on top of the game client area.
class Overlay {
public:
    HWND     hwnd = nullptr;
    int      w = 0, h = 0;
    bool     visible = false;
    Graphics* g = nullptr;
    Font*    font = nullptr;

    bool create(HINSTANCE hi) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = hi;
        wc.lpszClassName = L"MtaExtOverlay";
        RegisterClassExW(&wc);
        hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                               L"MtaExtOverlay", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, hi, nullptr);
        font = new Font(L"Segoe UI", 12.0f, FontStyleRegular, UnitPixel);
        if (!font->IsAvailable()) { delete font; font = new Font(L"Arial", 12.0f, FontStyleRegular, UnitPixel); }
        return hwnd != nullptr;
    }

    ~Overlay() {
        release();
        delete font;
        if (hwnd) DestroyWindow(hwnd);
    }

    void ensure(int nw, int nh) {
        if (bmp && nw == w && nh == h) return;
        release();
        w = nw; h = nh;
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h; // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        HDC scr = GetDC(nullptr);
        mem = CreateCompatibleDC(scr);
        dib = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        ReleaseDC(nullptr, scr);
        old = (HBITMAP)SelectObject(mem, dib);
        bmp = new Bitmap(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)bits);
        g = new Graphics(bmp);
        g->SetSmoothingMode(SmoothingModeAntiAlias);
        g->SetTextRenderingHint(TextRenderingHintAntiAlias);
    }

    DWORD lastErr = 0;

    bool present(int x, int y) {
        if (!bmp) return false;
        POINT dst{ x, y };
        SIZE sz{ w, h };
        POINT src{ 0, 0 };
        BLENDFUNCTION bf{};
        bf.BlendOp = AC_SRC_OVER;
        bf.SourceConstantAlpha = 255;
        bf.AlphaFormat = AC_SRC_ALPHA;
        HDC scr = GetDC(nullptr);
        BOOL ok = UpdateLayeredWindow(hwnd, scr, &dst, &sz, mem, &src, 0, &bf, ULW_ALPHA);
        lastErr = ok ? 0 : GetLastError();
        ReleaseDC(nullptr, scr);
        return ok != FALSE;
    }

    void show(bool v) {
        if (v == visible) return;
        ShowWindow(hwnd, v ? SW_SHOWNOACTIVATE : SW_HIDE);
        visible = v;
    }

private:
    HDC     mem = nullptr;
    HBITMAP dib = nullptr, old = nullptr;
    void*   bits = nullptr;
    Bitmap* bmp = nullptr;

    void release() {
        delete g;   g = nullptr;
        delete bmp; bmp = nullptr;
        if (mem) {
            if (old) SelectObject(mem, old);
            DeleteDC(mem);
        }
        if (dib) DeleteObject(dib);
        mem = nullptr; dib = nullptr; old = nullptr; bits = nullptr;
    }
};

inline void drawLabel(Graphics& g, const Font& font, const wchar_t* s, float x, float y, Color c, bool centered) {
    StringFormat sf;
    sf.SetAlignment(centered ? StringAlignmentCenter : StringAlignmentNear);
    sf.SetFormatFlags(StringFormatFlagsNoWrap);
    const float W = 220.f;
    const float lx = centered ? x - W * 0.5f : x;
    SolidBrush shadow(Color(200, 0, 0, 0));
    SolidBrush brush(c);
    g.DrawString(s, -1, &font, RectF(lx + 1.f, y + 1.f, W, 18.f), &sf, &shadow);
    g.DrawString(s, -1, &font, RectF(lx, y, W, 18.f), &sf, &brush);
}

inline void renderESP(Overlay& ov, const Config& cfg, const Frame& f, const AimInfo& ai) {
    Graphics& g = *ov.g;
    const float S = f.scale;
    const ColorDef& cd = kColors[clampi(cfg.espColor, 0, kColorCount - 1)];
    const Color col(235, cd.r, cd.g, cd.b);

    // aim FOV circle (radius is in overlay pixels)
    if (cfg.aim && cfg.aimFovShow) {
        Pen fp(Color(150, 205, 205, 205), 1.0f);
        const float r = cfg.aimFov;
        g.DrawEllipse(&fp, f.crossX * S - r, f.crossY * S - r, r * 2.f, r * 2.f);
    }

    if (cfg.esp) {
        Pen shadow(Color(190, 0, 0, 0), 3.0f);
        Pen pen(col, 1.5f);
        for (const PedInfo& p : f.peds) {
            if (p.dist > cfg.espMaxDist) continue;

            Vec3 top = p.pos, bot = p.pos;
            top.z += 0.85f;
            bot.z -= 1.00f;
            float tx, ty, bx, by;
            if (!w2s(f, top, tx, ty) || !w2s(f, bot, bx, by)) continue;
            tx *= S; ty *= S; bx *= S; by *= S;

            const float bh = by - ty;
            if (bh < 4.f || bh > 4000.f) continue;
            const float bw = bh * 0.42f;
            const float cx = (tx + bx) * 0.5f;
            const float left = cx - bw * 0.5f;

            if (cfg.espLines) {
                Pen lp(Color(150, cd.r, cd.g, cd.b), 1.0f);
                g.DrawLine(&lp, (float)ov.w * 0.5f, (float)ov.h, cx, by);
            }
            if (cfg.espBox) {
                g.DrawRectangle(&shadow, left, ty, bw, bh);
                g.DrawRectangle(&pen, left, ty, bw, bh);
            }
            if (cfg.espHealth) {
                const float t = clampf(p.hp / 100.f, 0.f, 1.f);
                SolidBrush bg(Color(190, 0, 0, 0));
                SolidBrush fg(Color(255, (BYTE)(220.f * (1.f - t) + 30.f), (BYTE)(60.f + 170.f * t), 60));
                g.FillRectangle(&bg, left - 6.f, ty - 1.f, 4.f, bh + 2.f);
                g.FillRectangle(&fg, left - 5.f, ty + bh * (1.f - t), 2.f, bh * t);
            }
            if (cfg.espArmor && p.armor > 0.f) {
                const float t = clampf(p.armor / 100.f, 0.f, 1.f);
                SolidBrush bg(Color(190, 0, 0, 0));
                SolidBrush fg(Color(255, 170, 185, 205));
                g.FillRectangle(&bg, left + bw + 2.f, ty - 1.f, 4.f, bh + 2.f);
                g.FillRectangle(&fg, left + bw + 3.f, ty + bh * (1.f - t), 2.f, bh * t);
            }
            if (cfg.espDist) {
                wchar_t b[24];
                _snwprintf(b, 23, L"%dm", (int)p.dist);
                drawLabel(g, *ov.font, b, cx, by + 2.f, Color(235, 220, 220, 220), true);
            }
        }
    }

    // aim target indicator
    if (ai.has) {
        Pen lp(Color(190, 235, 235, 235), 1.0f);
        const float tx = ai.sx * S, ty = ai.sy * S;
        g.DrawLine(&lp, f.crossX * S, f.crossY * S, tx, ty);
        g.DrawEllipse(&lp, tx - 4.f, ty - 4.f, 8.f, 8.f);
    }
}
