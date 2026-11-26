#pragma once
#include "common.h"
#include "config.h"
#include "game.h"

struct AimInfo {
    bool  has = false;
    float sx = 0, sy = 0;           // target point, game pixels
    uint32_t addr = 0;
    const wchar_t* state = L"idle";
};

// Closed-loop camera aimbot.
// Each step measures the pixel error between crosshair and target (via the view matrix),
// converts it to radians using the matrix scale and nudges the camera angles.
// Axis directions are verified at runtime: if the error keeps growing after a correction the
// axis sign is flipped, and once it keeps shrinking the axis is marked calibrated (persisted).
class Aimbot {
public:
    void reset() {
        locked = 0;
        snapValid = false;
        for (Axis& a : ax) a = Axis{};
    }

    AimInfo tick(const Memory& m, Config& cfg, const Frame& f, bool active) {
        AimInfo r;
        if (!cfg.aim || !f.valid) { locked = 0; snapValid = false; clearAxes(); return r; }
        if (!active) { locked = 0; snapValid = false; clearAxes(); return r; }

        static const float kBone[3] = { 0.62f, 0.25f, 0.0f }; // head / chest / pelvis offset from ped origin
        const float fovPx = cfg.aimFov / (f.scale > 0.01f ? f.scale : 1.f);

        auto eval = [&](const PedInfo& p, float& sx, float& sy, float& d) -> bool {
            if (p.dist > cfg.aimMaxDist) return false;
            Vec3 a = p.pos;
            a.z += kBone[clampi(cfg.aimBone, 0, 2)];
            if (!w2s(f, a, sx, sy)) return false;
            float dx = sx - f.crossX, dy = sy - f.crossY;
            d = std::sqrt(dx * dx + dy * dy);
            return d <= fovPx;
        };

        const PedInfo* best = nullptr;
        float bsx = 0, bsy = 0;

        if (locked && cfg.aimSticky) {
            for (const PedInfo& p : f.peds) {
                if (p.addr != locked) continue;
                float sx, sy, d;
                if (eval(p, sx, sy, d)) { best = &p; bsx = sx; bsy = sy; }
                break;
            }
            if (!best) locked = 0;
        }
        if (!best) {
            float bestD = 1e9f;
            for (const PedInfo& p : f.peds) {
                float sx, sy, d;
                if (!eval(p, sx, sy, d)) continue;
                if (d < bestD) { bestD = d; best = &p; bsx = sx; bsy = sy; }
            }
            locked = (best && cfg.aimSticky) ? best->addr : 0;
        }
        if (!best) { r.state = L"no target"; clearAxes(); return r; }

        if (best->addr != lastTarget) { clearAxes(); lastTarget = best->addr; }

        r.has = true; r.sx = bsx; r.sy = bsy; r.addr = best->addr;
        r.state = L"locked";

        // ---- camera ----
        int ci = cfg.camIndex;
        if (ci < 0 || ci > 2) {
            uint8_t a = 0;
            if (!m.read(off::ActiveCamIdx, a) || a > 2) a = 0;
            ci = a;
        }
        const uint32_t aV = off::CamVertical0   + (uint32_t)ci * off::CamStride;
        const uint32_t aH = off::CamHorizontal0 + (uint32_t)ci * off::CamStride;
        float h = 0, v = 0;
        if (!m.read(aH, h) || !m.read(aV, v) || !std::isfinite(h) || !std::isfinite(v) ||
            std::fabs(h) > 7.f || std::fabs(v) > 7.f) {
            r.state = L"camera read failed";
            return r;
        }

        const float ex = bsx - f.crossX;
        const float ey = bsy - f.crossY;
        if (std::fabs(ex) < 0.75f && std::fabs(ey) < 0.75f) return r; // already on target

        // pixels per radian from the view matrix
        const float c2 = col(f.vm, 2);
        if (c2 < 1e-4f) return r;
        const float pxX = (float)f.sw * col(f.vm, 0) / c2;
        const float pxY = (float)f.sh * col(f.vm, 1) / c2;
        if (pxX < 50.f || pxY < 50.f) return r;

        // wait until the game rendered a frame with our last write
        const ULONGLONG now = GetTickCount64();
        const bool changed = !snapValid || std::memcmp(snap, f.vm, sizeof(snap)) != 0;
        if (!changed && now - lastWrite < 40) return r;

        bool dirty = false;
        calibrate(0, ex, cfg.calH, cfg.aimInvH, dirty);
        calibrate(1, ey, cfg.calV, cfg.aimInvV, dirty);
        if (dirty) cfg.save();

        const float smooth = clampf(cfg.aimSmooth, 1.f, 30.f);
        const float sgnH = cfg.aimInvH ? 1.f : -1.f;
        const float sgnV = cfg.aimInvV ? 1.f : -1.f;

        float dH = sgnH * (ex / pxX) / smooth;
        float dV = sgnV * (ey / pxY) / smooth;
        dH = clampf(dH, -0.25f, 0.25f);
        dV = clampf(dV, -0.25f, 0.25f);

        float nh = h + dH;
        const float PI = 3.14159265f;
        if (nh > PI) nh -= 2.f * PI;
        if (nh < -PI) nh += 2.f * PI;
        float nv = clampf(v + dV, -1.55f, 1.55f);

        if (dH != 0.f) m.write(aH, nh);
        if (dV != 0.f) m.write(aV, nv);

        ax[0].has = true; ax[0].lastErr = std::fabs(ex); ax[0].lastMove = std::fabs(ex) / smooth;
        ax[1].has = true; ax[1].lastErr = std::fabs(ey); ax[1].lastMove = std::fabs(ey) / smooth;

        std::memcpy(snap, f.vm, sizeof(snap));
        snapValid = true;
        lastWrite = now;
        return r;
    }

private:
    struct Axis {
        float lastErr = 0, lastMove = 0;
        bool  has = false;
        int   worse = 0, good = 0;
    };
    Axis     ax[2];
    uint32_t locked = 0, lastTarget = 0;
    ULONGLONG lastWrite = 0;
    float    snap[16] = {};
    bool     snapValid = false;

    void clearAxes() { for (Axis& a : ax) a.has = false; }

    static float col(const float* m, int c) {
        return std::sqrt(m[c] * m[c] + m[4 + c] * m[4 + c] + m[8 + c] * m[8 + c]);
    }

    void calibrate(int i, float err, bool& calibrated, bool& invert, bool& dirty) {
        Axis& a = ax[i];
        if (!a.has || calibrated || a.lastMove < 3.f) return;
        const float e = std::fabs(err);
        if (e > a.lastErr + 0.5f) {
            a.good = 0;
            if (++a.worse >= 4) { invert = !invert; a.worse = 0; dirty = true; }
        } else if (e < a.lastErr - 0.25f * a.lastMove) {
            a.worse = 0;
            if (++a.good >= 10) { calibrated = true; dirty = true; }
        }
    }
};
