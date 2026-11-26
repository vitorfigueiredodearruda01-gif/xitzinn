#pragma once
#include "common.h"
#include "memory.h"
#include "offsets.h"

struct Vec3 { float x = 0, y = 0, z = 0; };

struct PedInfo {
    uint32_t addr = 0;
    Vec3  pos;
    float hp = 0, armor = 0, dist = 0;
};

struct Frame {
    bool  valid = false;
    uint32_t localAddr = 0;
    Vec3  localPos;
    float vm[16] = {};
    int   sw = 0, sh = 0;          // game render size
    float crossX = 0, crossY = 0;  // crosshair in game pixels
    float scale = 1.f;             // overlay px per game px (set by main)
    std::vector<PedInfo> peds;
    std::vector<uint8_t> flagBuf;  // scratch
};

inline bool vecOk(const Vec3& v) {
    if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) return false;
    if (std::fabs(v.x) > 20000.f || std::fabs(v.y) > 20000.f || std::fabs(v.z) > 5000.f) return false;
    if (v.x == 0.f && v.y == 0.f && v.z == 0.f) return false;
    return true;
}

// Same math as CSprite::CalcScreenCoors.
inline bool w2s(const Frame& f, const Vec3& w, float& sx, float& sy) {
    const float* m = f.vm;
    float x = w.x * m[0] + w.y * m[4] + w.z * m[8]  + m[12];
    float y = w.x * m[1] + w.y * m[5] + w.z * m[9]  + m[13];
    float z = w.x * m[2] + w.y * m[6] + w.z * m[10] + m[14];
    if (z < 1.0f) return false;
    float inv = 1.0f / z;
    sx = x * inv * (float)f.sw;
    sy = y * inv * (float)f.sh;
    return std::isfinite(sx) && std::isfinite(sy);
}

inline bool pedPosition(const Memory& m, const uint8_t* ped, Vec3& out) {
    uint32_t mat = 0;
    std::memcpy(&mat, ped + off::PedMatrix, 4);
    if (mat > 0x10000) {
        Vec3 p;
        if (m.read(mat + off::MatrixPos, p) && vecOk(p)) { out = p; return true; }
    }
    Vec3 p;
    std::memcpy(&p, ped + off::PedPlacePos, sizeof(p));
    if (!vecOk(p)) return false;
    out = p;
    return true;
}

inline bool readFrame(const Memory& m, Frame& f) {
    f.valid = false;
    f.peds.clear();

    uint32_t local = 0;
    if (!m.read(off::LocalPed, local) || local < 0x10000) return false;
    if (!m.read(off::ViewMatrix, f.vm)) return false;

    int w = 0, h = 0;
    if (!m.read(off::ScreenW, w) || !m.read(off::ScreenH, h)) return false;
    if (w < 200 || h < 200 || w > 16384 || h > 16384) return false;
    f.sw = w; f.sh = h;

    float cx = 0.53f, cy = 0.40f;
    m.read(off::CrossMultX, cx);
    m.read(off::CrossMultY, cy);
    if (!(cx > 0.1f && cx < 0.9f)) cx = 0.53f;
    if (!(cy > 0.1f && cy < 0.9f)) cy = 0.40f;
    f.crossX = cx * (float)w;
    f.crossY = cy * (float)h;

    uint8_t buf[off::PedReadSize];
    if (!m.readRaw(local, buf, sizeof(buf))) return false;
    if (!pedPosition(m, buf, f.localPos)) return false;
    f.localAddr = local;

    uint32_t pool = 0;
    if (!m.read(off::PedPool, pool) || pool < 0x10000) return false;
    uint32_t objs = 0, flags = 0;
    int32_t  size = 0;
    if (!m.read(pool + off::PoolObjects, objs) || !m.read(pool + off::PoolFlags, flags) ||
        !m.read(pool + off::PoolSize, size)) return false;
    if (size <= 0 || size > 4096 || objs < 0x10000 || flags < 0x10000) return false;

    f.flagBuf.resize((size_t)size);
    if (!m.readRaw(flags, f.flagBuf.data(), (size_t)size)) return false;

    for (int32_t i = 0; i < size; ++i) {
        if (f.flagBuf[(size_t)i] & 0x80) continue; // free slot
        uint32_t a = objs + (uint32_t)i * off::PedSize;
        if (a == local) continue;
        if (!m.readRaw(a, buf, sizeof(buf))) continue;

        PedInfo p;
        p.addr = a;
        if (!pedPosition(m, buf, p.pos)) continue;
        std::memcpy(&p.hp, buf + off::PedHealth, 4);
        std::memcpy(&p.armor, buf + off::PedArmour, 4);
        if (!std::isfinite(p.hp) || p.hp <= 0.f || p.hp > 2000.f) continue;
        if (!std::isfinite(p.armor) || p.armor < 0.f || p.armor > 2000.f) p.armor = 0.f;

        float dx = p.pos.x - f.localPos.x, dy = p.pos.y - f.localPos.y, dz = p.pos.z - f.localPos.z;
        p.dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        f.peds.push_back(p);
    }
    f.valid = true;
    return true;
}
