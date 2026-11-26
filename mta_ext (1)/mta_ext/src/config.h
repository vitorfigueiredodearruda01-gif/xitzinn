#pragma once
#include "common.h"

struct ColorDef { const wchar_t* name; BYTE r, g, b; };
inline const ColorDef kColors[] = {
    { L"White",  235, 235, 235 },
    { L"Red",    255,  70,  70 },
    { L"Green",   90, 230, 120 },
    { L"Cyan",    80, 220, 240 },
    { L"Yellow", 250, 220,  80 },
};
constexpr int kColorCount = 5;

struct Config {
    // ---- ESP ----
    bool  esp = true, espBox = true, espHealth = true, espArmor = true, espDist = true, espLines = false;
    float espMaxDist = 300.f;
    int   espColor = 0;

    // ---- Aimbot ----
    bool  aim = true, aimFovShow = true, aimSticky = true;
    float aimFov = 150.f;        // radius in screen pixels
    float aimMaxDist = 120.f;    // meters
    float aimSmooth = 5.f;       // 1 = instant, higher = slower
    int   aimBone = 0;           // 0 head, 1 chest, 2 pelvis
    int   aimKey = VK_RBUTTON;

    // ---- keys ----
    int menuKey = VK_INSERT;
    int exitKey = VK_END;

    // ---- aim axis calibration (learned at runtime, persisted) ----
    bool aimInvH = false, aimInvV = false;
    bool calH = false, calV = false;
    int  camIndex = -1;          // -1 = follow TheCamera.m_nActiveCam, 0..2 = force

    std::wstring path;

    void init() {
        wchar_t b[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, b, MAX_PATH);
        wchar_t* s = wcsrchr(b, L'\\');
        if (s) *(s + 1) = 0;
        path = std::wstring(b) + L"mta_ext.ini";
    }

    void load() {
        for (const Field& f : table()) {
            wchar_t buf[64] = {};
            GetPrivateProfileStringW(L"cfg", f.key, L"", buf, 64, path.c_str());
            if (!buf[0]) continue;
            switch (f.kind) {
            case 'b': *(bool*)f.p  = wcstol(buf, nullptr, 10) != 0; break;
            case 'i': *(int*)f.p   = (int)wcstol(buf, nullptr, 10); break;
            case 'f': *(float*)f.p = (float)wcstod(buf, nullptr);   break;
            }
        }
        espMaxDist = clampf(espMaxDist, 20.f, 1000.f);
        aimFov     = clampf(aimFov, 10.f, 800.f);
        aimMaxDist = clampf(aimMaxDist, 10.f, 500.f);
        aimSmooth  = clampf(aimSmooth, 1.f, 30.f);
        aimBone    = clampi(aimBone, 0, 2);
        espColor   = clampi(espColor, 0, kColorCount - 1);
        camIndex   = clampi(camIndex, -1, 2);
    }

    void save() const {
        for (const Field& f : table()) {
            wchar_t buf[64] = {};
            switch (f.kind) {
            case 'b': _snwprintf(buf, 63, L"%d", *(const bool*)f.p ? 1 : 0); break;
            case 'i': _snwprintf(buf, 63, L"%d", *(const int*)f.p);          break;
            case 'f': _snwprintf(buf, 63, L"%.3f", (double)*(const float*)f.p); break;
            }
            WritePrivateProfileStringW(L"cfg", f.key, buf, path.c_str());
        }
    }

private:
    struct Field { const wchar_t* key; char kind; const void* p; };

    std::vector<Field> table() const {
        return {
            { L"esp", 'b', &esp }, { L"esp_box", 'b', &espBox }, { L"esp_health", 'b', &espHealth },
            { L"esp_armor", 'b', &espArmor }, { L"esp_dist", 'b', &espDist }, { L"esp_lines", 'b', &espLines },
            { L"esp_max_dist", 'f', &espMaxDist }, { L"esp_color", 'i', &espColor },
            { L"aim", 'b', &aim }, { L"aim_fov_show", 'b', &aimFovShow }, { L"aim_sticky", 'b', &aimSticky },
            { L"aim_fov", 'f', &aimFov }, { L"aim_max_dist", 'f', &aimMaxDist }, { L"aim_smooth", 'f', &aimSmooth },
            { L"aim_bone", 'i', &aimBone }, { L"aim_key", 'i', &aimKey },
            { L"menu_key", 'i', &menuKey }, { L"exit_key", 'i', &exitKey },
            { L"aim_inv_h", 'b', &aimInvH }, { L"aim_inv_v", 'b', &aimInvV },
            { L"aim_cal_h", 'b', &calH }, { L"aim_cal_v", 'b', &calV },
            { L"cam_index", 'i', &camIndex },
        };
    }
};

// state shared between the main loop and the panel
struct AppStatus {
    bool    attached = false;
    DWORD   pid = 0;
    DWORD   err = 0;
    bool    inGame = false;
    int     peds = 0;
    const wchar_t* aimState = L"idle";
    bool    quit = false;
    bool    resetCal = false;
};
