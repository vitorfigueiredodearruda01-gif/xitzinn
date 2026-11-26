#pragma once
#include <cstdint>

// GTA:SA 1.0 US (compact exe) - the executable MTA:SA runs on.
// Addresses are absolute (gta_sa.exe is not relocated).
namespace off {

// --- globals -------------------------------------------------------------
constexpr uint32_t PedPool        = 0xB74490; // CPool<CPed>*            (CPools::ms_pPedPool)
constexpr uint32_t LocalPed       = 0xB6F5F0; // CPlayerPed*             (local player ped)
constexpr uint32_t ViewMatrix     = 0xB6FA2C; // float[16]               (D3D view matrix used by CalcScreenCoors)
constexpr uint32_t ScreenW        = 0xC17044; // int  RsGlobal.maximumWidth
constexpr uint32_t ScreenH        = 0xC17048; // int  RsGlobal.maximumHeight
constexpr uint32_t CrossMultX     = 0xB6EC14; // float  m_f3rdPersonCHairMultX (default 0.53)
constexpr uint32_t CrossMultY     = 0xB6EC10; // float  m_f3rdPersonCHairMultY (default 0.40)

// --- camera --------------------------------------------------------------
constexpr uint32_t TheCamera      = 0xB6F028; // CCamera
constexpr uint32_t ActiveCamIdx   = 0xB6F081; // uint8  TheCamera + 0x59 (m_nActiveCam)
constexpr uint32_t CamVertical0   = 0xB6F248; // float  m_aCams[0].m_fVerticalAngle   (TheCamera + 0x174 + 0xAC)
constexpr uint32_t CamHorizontal0 = 0xB6F258; // float  m_aCams[0].m_fHorizontalAngle (TheCamera + 0x174 + 0xBC)
constexpr uint32_t CamStride      = 0x238;    // sizeof(CCam)

// --- CPool ---------------------------------------------------------------
constexpr uint32_t PoolObjects    = 0x0;      // void*  m_pObjects
constexpr uint32_t PoolFlags      = 0x4;      // uint8* m_byteMap (bit 7 = slot free)
constexpr uint32_t PoolSize       = 0x8;      // int32  m_nSize

// --- CPed ----------------------------------------------------------------
constexpr uint32_t PedSize        = 0x7A4;
constexpr uint32_t PedReadSize    = 0x550;    // bytes copied per ped (covers everything below)
constexpr uint32_t PedPlacePos    = 0x04;     // CPlaceable::m_placement.m_vPosn (used when no matrix)
constexpr uint32_t PedMatrix      = 0x14;     // CPlaceable::m_matrix (CMatrixLink*)
constexpr uint32_t PedHealth      = 0x540;    // float
constexpr uint32_t PedArmour      = 0x548;    // float

// --- CMatrix -------------------------------------------------------------
constexpr uint32_t MatrixPos      = 0x30;     // CVector pos
} // namespace off
