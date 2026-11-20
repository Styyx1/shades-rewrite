#pragma once
#define NOMINMAX
#include <RE/Skyrim.h>

#include <SKSE/SKSE.h>

#include <REX/REX/TOML.h>
#include <SimpleIni.h>
#include <styyx-utils.h>

#include "SKSE/Impl/PCH.h"
#define NOMINMAX
using namespace StyyxUtil;
using namespace std::literals;
namespace logs = SKSE::log;


#if defined(SKYRIM_SUPPORT_AE) || defined(ENABLE_SKYRIM_AE)
#define SKSE_TEMPLATE_SKYRIM_AE 1
#elif defined(SKYRIM_SUPPORT_VR) || defined(ENABLE_SKYRIM_VR)
#define SKSE_TEMPLATE_SKYRIM_VR 1
#else
#define SKSE_TEMPLATE_SKYRIM_SE 1
#endif

#ifdef SKSE_TEMPLATE_SKYRIM_AE
#define REL_ID(se, ae) REL::ID(ae)
#define REL_ID_3(se, ae, vr) REL::ID(ae)
#define OFFSET(se, ae) ae
#define OFFSET_3(se, ae, vr) ae
#elif defined(SKSE_TEMPLATE_SKYRIM_VR)
#define REL_ID(se, ae) REL::ID(se)
#define REL_ID_3(se, ae, vr) REL::ID(vr)
#define OFFSET(se, ae) se
#define OFFSET_3(se, ae, vr) vr
#else
#define REL_ID(se, ae) REL::ID(se)
#define REL_ID_3(se, ae, vr) REL::ID(se)
#define OFFSET(se, ae) se
#define OFFSET_3(se, ae, vr) se
#endif

#define DLLEXPORT __declspec(dllexport)

namespace SOM
{
namespace GLOBALS
{
inline constexpr float MAX_STRESS         = 100.f;
inline constexpr float MIN_STRESS         = 0.0f;
inline constexpr int32_t MIN_GOLD_REMOVED = 50;
inline constexpr auto RESURRECT_WORD      = "DoResurrect";
inline constexpr auto CURE_KEYWORD        = "CureInjury";
inline constexpr float BLEEDOUT_TIME      = 20.f;
} // namespace GLOBALS
} // namespace SOM

namespace HOOK
{
inline static auto g_IDPlayerPotion     = RELOCATION_ID(39604, 40690);
inline static auto g_OffsetPlayerPotion = OFFSET(0x15, 0x15);
} // namespace HOOK
