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

    ULONGLONG lastAttach = 0;
    bool prevMenu = false, prevExit = false;
    bool running = true;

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
        if (ok) renderESP(ov, cfg, fr, ai);
        ov.present(rc.left, rc.top);
        ov.show(true);

        Sleep(1);
    }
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
