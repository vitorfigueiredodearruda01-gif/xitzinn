#include "common.h"
#include "config.h"
#include "memory.h"
#include "game.h"
#include "aimbot.h"
#include "overlay.h"
#include "menu.h"

static bool keyDown(int vk) { return vk > 0 && (GetAsyncKeyState(vk) & 0x8000) != 0; }

static void runApp(HINSTANCE hi) {
    Config cfg;
    cfg.init();
    cfg.load();

    AppStatus st;
    Overlay ov;
    Menu    menu;
    Memory  mem;
    Aimbot  aim;
    Frame   fr;

    ov.create(hi);
    menu.create(hi, &cfg, &st);

    ULONGLONG lastAttach = 0, lastTop = 0, lastLog = 0;
    bool prevMenu = false, prevExit = false;
    bool running = true;
    static bool kprev[256] = {};
    auto edge = [&](int vk) {
        const bool d = keyDown(vk);
        const bool e = d && !kprev[vk];
        kprev[vk] = d;
        return e;
    };
    FILE* lg = _wfopen((cfg.path + L".log").c_str(), L"w");

    while (running && !st.quit) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) running = false;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        menu.poll();

        const bool km = keyDown(cfg.menuKey), ke = keyDown(cfg.exitKey);
        if (km && !prevMenu && !menu.binding()) menu.toggle();
        if (ke && !prevExit && !menu.binding()) running = false;
        prevMenu = km; prevExit = ke;

        // in-game hotkeys (numpad) - no mouse needed
        if (edge(VK_NUMPAD1)) cfg.esp = !cfg.esp;
        if (edge(VK_NUMPAD2)) cfg.aim = !cfg.aim;
        if (edge(VK_NUMPAD4)) cfg.aimFov = clampf(cfg.aimFov - 10.f, 10.f, 800.f);
        if (edge(VK_NUMPAD6)) cfg.aimFov = clampf(cfg.aimFov + 10.f, 10.f, 800.f);
        if (edge(VK_NUMPAD7)) cfg.espMaxDist = clampf(cfg.espMaxDist - 25.f, 20.f, 1000.f);
        if (edge(VK_NUMPAD9)) cfg.espMaxDist = clampf(cfg.espMaxDist + 25.f, 20.f, 1000.f);
        if (edge(VK_NUMPAD5)) cfg.aimMaxDist = clampf(cfg.aimMaxDist - 10.f, 10.f, 500.f);
        if (edge(VK_NUMPAD8)) cfg.aimMaxDist = clampf(cfg.aimMaxDist + 10.f, 10.f, 500.f);

        if (st.resetCal) { aim.reset(); st.resetCal = false; }

        const ULONGLONG now = GetTickCount64();

        // ---- attach ----
        if (!mem.attached()) {
            st.attached = false; st.inGame = false; st.peds = 0; st.aimState = L"idle";
            ov.show(false);
            if (now - lastAttach > 1000) {
                lastAttach = now;
                mem.attach();
                st.err = mem.lastErr;
            }
            Sleep(20);
            continue;
        }
        if (!mem.alive()) { mem.detach(); continue; }
        st.attached = true; st.pid = mem.pid; st.err = 0;

        // ---- window ----
        mem.refreshWindow();
        RECT rc{};
        const bool haveWin = mem.wnd && !IsIconic(mem.wnd) && mem.clientRect(rc);
        HWND fgw = GetForegroundWindow();
        const bool gameFg = (fgw == mem.wnd);
        const bool show = haveWin && (gameFg || fgw == menu.hwnd || fgw == ov.hwnd);
        const int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
        if (!show || cw < 64 || ch < 64) {
            ov.show(false);
            st.inGame = false; st.peds = 0; st.aimState = L"idle";
            aim.reset();
            Sleep(30);
            continue;
        }

        // ---- world ----
        const bool ok = readFrame(mem, fr);
        st.inGame = ok;
        AimInfo ai;
        if (ok) {
            fr.scale = (float)cw / (float)fr.sw;
            st.peds = (int)fr.peds.size();
            const bool aimDown = gameFg && cfg.aimKey != 0 && keyDown(cfg.aimKey);
            ai = aim.tick(mem, cfg, fr, aimDown);
        } else {
            st.peds = 0;
        }
        st.aimState = ai.state;

        // ---- draw ----
        ov.ensure(cw, ch);
        ov.g->Clear(Color(0, 0, 0, 0));
        {   // test marker: if this magenta tag is not visible on the game, the overlay window is not on screen
            SolidBrush mb(Color(230, 255, 0, 255));
            ov.g->FillRectangle(&mb, 8.f, 8.f, 120.f, 22.f);
            drawLabel(*ov.g, *ov.font, L"OVERLAY OK", 68.f, 11.f, Color(255, 0, 0, 0), true);
        }
        if (ok) renderESP(ov, cfg, fr, ai);
        const bool pres = ov.present(rc.left, rc.top);
        ov.show(true);

        // keep the overlay and panel above the game window
        if (now - lastTop > 250) {
            lastTop = now;
            SetWindowPos(ov.hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            if (menu.visible) SetWindowPos(menu.hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }

        // diagnostics -> mta_ext.ini.log (once per second)
        if (lg && now - lastLog > 1000) {
            lastLog = now;
            float sx = -1, sy = -1;
            bool pj = false;
            if (ok && !fr.peds.empty()) pj = w2s(fr, fr.peds[0].pos, sx, sy);
            fwprintf(lg, L"present=%d err=%lu ovVisible=%d rc=%ld,%ld %dx%d game=%dx%d scale=%.3f inGame=%d peds=%d w2s=%d sx=%.1f sy=%.1f local=%.1f,%.1f,%.1f vm=%.3f,%.3f,%.3f,%.3f\n",
                     pres ? 1 : 0, ov.lastErr, IsWindowVisible(ov.hwnd) ? 1 : 0, rc.left, rc.top, cw, ch,
                     fr.sw, fr.sh, (double)fr.scale, ok ? 1 : 0, (int)fr.peds.size(), pj ? 1 : 0,
                     (double)sx, (double)sy, (double)fr.localPos.x, (double)fr.localPos.y, (double)fr.localPos.z,
                     (double)fr.vm[0], (double)fr.vm[1], (double)fr.vm[2], (double)fr.vm[3]);
            fflush(lg);
        }

        Sleep(1);
    }
    if (lg) fclose(lg);
    cfg.save();
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int) {
    SetProcessDPIAware();
    HANDLE single = CreateMutexW(nullptr, TRUE, L"Local\\MtaExtSingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    GdiplusStartupInput gsi;
    ULONG_PTR token = 0;
    if (GdiplusStartup(&token, &gsi, nullptr) != Ok) return 1;
    runApp(hi); // every GDI+ object lives inside this call
    GdiplusShutdown(token);

    if (single) CloseHandle(single);
    return 0;
}
