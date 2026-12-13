#include "pch.h"

#include <algorithm>
#include <cstdint>
#include <numeric>
#include <string>
#include <string_view>
#include <thread>

#include "DeathDefianceSystemAPI.h"
#include "RE/A/ActorValueList.h"
#include "RE/B/BSExtraData.h"
#include "RE/F/FormTypes.h"
#include "RE/T/TESGlobal.h"
#include "REX/REX/TOML.h"
#include "SKSE/Impl/PCH.h"
#include "imgui.h"
#include "st-misc.h"
#define NOMINMAX
#include "st-fui.h"
#include "st-hooks.h"

namespace SOM
{
namespace CONF
{
namespace LOAD
{
inline constexpr auto TOML_D  = "Data/SKSE/Plugins/shades.toml";
inline constexpr auto TOML_C  = "Data/SKSE/Plugins/shades_custom.toml";
inline constexpr auto SEC_SET = "Settings";

// defaults
inline constexpr uint32_t DEF_PERC_PEN              = 50;
inline constexpr uint32_t DEF_PERCENT_GOLD          = 20;
inline constexpr float DEF_STRESS_INCREASE          = 15.f;
inline constexpr float DEF_MIN_HOURS_SLEEP          = 8.0f;
inline constexpr uint32_t DEF_LOCATION_DIFF         = 2;
inline constexpr uint32_t DEF_HEAL_PERCENTAGE_ENEMY = 100;
inline constexpr bool DEF_SHOW_NOTIF                = true;
inline constexpr bool DEF_ALLOW_GHOST               = true;
inline constexpr bool DEF_REVIVE_CELL               = true;
inline constexpr bool DEF_DIE_WHEN_GHOST            = true;
inline constexpr float DEF_BLEEDOUT_TIME            = 20.f;

} // namespace LOAD

// maybe add an extra option for the "notification" duration, but for now, 8 seconds are fine
// could also add one for the bleedout duration, but i don't think it'll serve any purpose if added
// old version of the mod had a death counter, i don't think I'll add this one again
inline REX::TOML::U32 percentage_penalty{LOAD::SEC_SET, "uPenaltyPercentage", LOAD::DEF_PERC_PEN};
inline REX::TOML::U32 percentage_gold_loss{LOAD::SEC_SET, "uPercentageGoldLost", LOAD::DEF_PERCENT_GOLD};
inline REX::TOML::F32 stress_increase{LOAD::SEC_SET, "fStressIncrease", LOAD::DEF_STRESS_INCREASE};
inline REX::TOML::F32 min_sleep_hours{LOAD::SEC_SET, "fMinSleepDuration", LOAD::DEF_MIN_HOURS_SLEEP};
inline REX::TOML::U32 location_difficulty{LOAD::SEC_SET, "uLocationDifficulty", LOAD::DEF_LOCATION_DIFF};
inline REX::TOML::U32 heal_percentage_enemies{LOAD::SEC_SET, "uEnemyHealPercent", LOAD::DEF_HEAL_PERCENTAGE_ENEMY};
inline REX::TOML::Bool show_notification{LOAD::SEC_SET, "bShowNotifications", LOAD::DEF_SHOW_NOTIF};
inline REX::TOML::Bool allow_ghost_form{LOAD::SEC_SET, "bAllowGhostForm", LOAD::DEF_ALLOW_GHOST};
inline REX::TOML::Bool revive_cell{LOAD::SEC_SET, "bReviveCell", LOAD::DEF_REVIVE_CELL};
inline REX::TOML::Bool die_as_ghost{LOAD::SEC_SET, "bDieAsGhost", LOAD::DEF_DIE_WHEN_GHOST};
inline REX::TOML::F32 chance_of_tp_stone{LOAD::SEC_SET, "fChanceTeleportToken", 100.f};
inline REX::TOML::F32 bleedout_time{LOAD::SEC_SET, "fBleedoutTime", 20.f};

void Update(const bool a_save = false)
{
    auto t = REX::Singleton<REX::TOML::SettingStore>::GetSingleton();
    t->Init(LOAD::TOML_D, LOAD::TOML_C);
    if (a_save)
    {
        t->Save();
        return;
    }
    t->Load();
}

} // namespace CONF

namespace FORM
{

namespace STRESS
{

inline RE::TESGlobal* stress_enabled_glob{nullptr};
inline RE::TESGlobal* stress_total_glob{nullptr};
inline constexpr auto STRESS_ENABLED_GLOBAL = "Stress_Enabled";
inline constexpr auto STRESS_TOTAL_GLOBAL   = "Stress_Total";
inline bool g_stressDisabled{false};

void FillGlobals()
{
    stress_enabled_glob = RE::TESForm::LookupByEditorID<RE::TESGlobal>(STRESS_ENABLED_GLOBAL);
    stress_total_glob   = RE::TESForm::LookupByEditorID<RE::TESGlobal>(STRESS_TOTAL_GLOBAL);
}

} // namespace STRESS

namespace LOAD
{

inline RE::FormID HEALTH_SPELL    = 0x7;
inline RE::FormID STAM_SPELL      = 0x8;
inline RE::FormID MAG_SPELL       = 0x9;
inline RE::FormID PERCENT_GLOBAL  = 0xa;
inline RE::FormID REVIVE_TOKEN    = 0xb;
inline RE::FormID GOLD_AMOUNT     = 0xd;
inline RE::FormID STRESS_MESSAGE  = 0xe;
inline RE::FormID EXTRA_SPELL     = 0x13;
inline RE::FormID CHANCE_TP_STONE = 0x16;
inline auto MOD_NAME              = "shadesofmortality.esm";


} // namespace LOAD

inline RE::SpellItem* g_HealthSpell{nullptr};
inline RE::SpellItem* g_StaminaSpell{nullptr};
inline RE::SpellItem* g_MagickaSpell{nullptr};
inline RE::TESGlobal* g_PenaltyPercent{nullptr};
inline RE::TESObjectMISC* g_goldItem{nullptr};
inline RE::TESObjectMISC* g_reviveToken{nullptr};
inline RE::BGSKeyword* g_cureKeyword{nullptr};
inline RE::TESGlobal* g_goldRemoveAmount{nullptr};
inline RE::BGSMessage* g_stressMessage{nullptr};
inline RE::SpellItem* g_extraSpellOnDeath{nullptr};
inline RE::TESGlobal* g_chanceTPStone{nullptr};


void LogFailure()
{

    std::vector<std::pair<RE::TESForm*, std::string_view>> logNames{
        {g_HealthSpell, "Health Spell"},
        {g_StaminaSpell, "Stamina Spell"},
        {g_MagickaSpell, "Magicka Spell"},
        {g_PenaltyPercent, "Penalty Percent"},
        {g_goldItem, "Gold Item"},
        {g_reviveToken, "Revive Token"},
        {g_cureKeyword, "Cure Keyword"},
        {g_goldRemoveAmount, "Gold Remove Amount"},
        {g_stressMessage, "Stress Message"},
        {g_extraSpellOnDeath, "Extra Spell"},
        {g_chanceTPStone, "TP Stone Chance"},
    };

    for (auto& f : logNames)
    {
        if (!f.first)
        {
            logs::info("can not resolve {}", f.second);
        }
        else
        {
            auto type = f.first->GetFormType();
            switch (type)
            {
                case RE::FormType::Keyword:
                case RE::FormType::Global:
                    logs::info("resolved {} to {}", f.second, f.first->GetFormEditorID());
                    break;
                default:
                    logs::info("resolved {} to {}", f.second, f.first->GetName());
                    break;
            }
        }
    }
}

void AdjustChanceGlobal()
{
    g_chanceTPStone->value = 100.f - CONF::chance_of_tp_stone.GetValue();
}

void AdjustPercGlobal(){
    g_PenaltyPercent->value = CONF::percentage_penalty.GetValue();
}

void LoadForms()
{
    logs::info("starting to resolve forms");
    if (!MiscUtil::IsModLoaded(LOAD::MOD_NAME))
    {
        auto MSG = std::format("Can not load {}, make sure it is enabled!", LOAD::MOD_NAME);
        SKSE::stl::report_and_fail(MSG);
    }

    const auto dh       = RE::TESDataHandler::GetSingleton();
    g_HealthSpell       = dh->LookupForm<RE::SpellItem>(LOAD::HEALTH_SPELL, LOAD::MOD_NAME);
    g_StaminaSpell      = dh->LookupForm<RE::SpellItem>(LOAD::STAM_SPELL, LOAD::MOD_NAME);
    g_MagickaSpell      = dh->LookupForm<RE::SpellItem>(LOAD::MAG_SPELL, LOAD::MOD_NAME);
    g_PenaltyPercent    = dh->LookupForm<RE::TESGlobal>(LOAD::PERCENT_GLOBAL, LOAD::MOD_NAME);
    g_reviveToken       = dh->LookupForm<RE::TESObjectMISC>(LOAD::REVIVE_TOKEN, LOAD::MOD_NAME);
    g_goldRemoveAmount  = dh->LookupForm<RE::TESGlobal>(LOAD::GOLD_AMOUNT, LOAD::MOD_NAME);
    g_stressMessage     = dh->LookupForm<RE::BGSMessage>(LOAD::STRESS_MESSAGE, LOAD::MOD_NAME);
    g_extraSpellOnDeath = dh->LookupForm<RE::SpellItem>(LOAD::EXTRA_SPELL, LOAD::MOD_NAME);
    g_chanceTPStone     = dh->LookupForm<RE::TESGlobal>(LOAD::CHANCE_TP_STONE, LOAD::MOD_NAME);
    g_cureKeyword       = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(GLOBALS::CURE_KEYWORD);


    // vanilla
    g_goldItem = dh->LookupForm<RE::TESObjectMISC>(0xf, "Skyrim.esm");

    LogFailure();

    AdjustChanceGlobal();
    AdjustPercGlobal();

    // check if S&F is loaded without failing to load.
    if (MiscUtil::IsModLoaded("Stress and Fear.esp"))
    {
        STRESS::FillGlobals();
    }
    else
    {
        STRESS::g_stressDisabled = true;
        logs::info("Stress and Fear not loaded, proceed without stress integration");
    }
}

} // namespace FORM

// this is the ingame menu with FLICK. SKSE Menu Framework is not and won't be supported anymore. No reason to.
namespace MENU
{

inline std::string g_goldMessage{};

namespace DEFINE
{
// Menu definitions
// LAB = label
// HEL = help text
// TIT = title
namespace TIT
{
inline constexpr auto MENU_NAME = "Shades of Mortality";
}
namespace LAB
{
inline constexpr auto PEN_PERC{"Percent Penalty"};
inline constexpr auto GOLD_PERC{"Gold Percent"};
inline constexpr auto STRESS_INCR{"Stress Increase"};
inline constexpr auto SLEEP_DUR{"Min Sleep Duration"};
inline constexpr auto LOC_DIFF{"Location Difficulty"};
inline constexpr auto HEAL_PERC_ENEM{"Enemy Heal Percent"};
inline constexpr auto SHOW_NOTIF{"Show Notifications"};
inline constexpr auto ALLOW_GHOST{"Allow Ghost Form"};
inline constexpr auto PREPARE_UNINSTALL{"Prepare Uninstall"};
inline constexpr auto REVIVE_CELL{"Revive Cell"};
inline constexpr auto DIE_AS_GHOST{"Die as Ghost"};
inline constexpr auto CHANCE_TP_STONE{"Chance Teleport Stone"};
inline constexpr auto BLEEDOUT_TIME{"Bleedout Time"};
} // namespace LAB
namespace HEL
{
inline constexpr auto PEN_PERC{"Decrease of Health, Magicka and Stamina in percent"};
inline constexpr auto GOLD_PERC{"Gold amount lost per death. In Percent!"};
inline constexpr auto STRESS_INCR{"Amount of stress increase per death"};
inline constexpr auto SLEEP_DUR{"Minimum hours required for sleep to cure injuries"};
inline constexpr auto LOC_DIFF{"Location where sleep can cure injuries\n0 = Anywhere\n1 = Only in safe locations "
                               "(non-dungeons)\n2 = Only in Inns/Player Homes"};
inline constexpr auto HEAL_PERC_ENEM{"Amount of health restored for nearby enemies when you die. In percent"};
inline constexpr auto SHOW_NOTIF{"Show notification for stress increase and gold loss"};
inline constexpr auto ALLOW_GHOST{"Allow ghost form (toggle only has effect if you aren't a ghost already)"};
inline constexpr auto PREPARE_UNINSTALL{
    "Prepares your character for uninstalling of the mod. This removes the spells added to the player by this mod"};
inline constexpr auto REVIVE_CELL{"Revive all NON-BOSS enemies in the cell you die in"};
inline constexpr auto DIE_AS_GHOST{"If you die while in ghost form, you will die for real"};
inline constexpr auto CHANCE_TP_STONE{"Set the chance of a teleport stone to appear on vendors"};
inline constexpr auto BLEEDOUT_TIME{"Time until bleedout ends on its own"};
} // namespace HEL
} // namespace DEFINE

// poor-men's notifications cause in bleedout mode, notifications are not shown
struct NotifOverlay : FUCK::IWindow
{
    const char* Id() const override { return "NotifOverride"; }
    const char* Title() const override { return "DeathNotifs"; }
    void Draw() override;
    bool IsOpen() const override { return _isOpen; }
    void SetOpen(bool a_open) override { _isOpen = a_open; };

    FUCK::WindowFlags GetFlags() const override
    {
        return FUCK::WindowFlags::kNoDecoration | FUCK::WindowFlags::kPassInputToGame |
               FUCK::WindowFlags::kNoBackground;
    }
    ImVec2 GetDefaultPos() const override;
    ImVec2 GetDefaultSize() const override { return ImVec2(300, 300); }

    void OnInit();

    bool _isOpen = false;
    std::string message_text{};
};
void NotifOverlay::Draw()
{
    FUCK::SetWindowFontScale(1.25);
    FUCK::Text(message_text.c_str());
    FUCK::Text(g_goldMessage.c_str());
}
ImVec2 NotifOverlay::GetDefaultPos() const
{
    // until i know how to get the notification box position, this will do
    return ImVec2(20, 15);
}

// cache the string cause it is read from a message record which can't really change while the game is running
// easy to translate if needed, easy to change via xedit
void NotifOverlay::OnInit()
{
    RE::BSString text{};
    FORM::g_stressMessage->GetDescription(text, FORM::g_stressMessage);
    message_text = text;
}


struct IGMenu : FUCK::ITool
{
    const char* PluginName() const override { return "styyx-shades"; }
    const char* Name() const override { return "Shades of Mortality"; }
    const char* Group() const override { return "Gameplay"; }
    void Draw() override;
    void OnOpen() override;
    void OnClose() override;

    enum class LocationDiff : uint32_t
    {
        kAnywhere  = 0u,
        kSafePlace = 1u,
        kInns      = 2u,
    };

  private:
    void DrawMenu();
    void DrawSystem();
    void LoadSettings();
    void ResetSettings();
    void SafeRemoveSpell(RE::SpellItem* a_spell);
    void UninstallPrepare();

    uint32_t percentage_penalty{50};
    uint32_t percentage_gold_loss{20};
    float stress_increase{15.f};
    float min_sleep_hours{8.0f};
    uint32_t location_difficulty{2};
    uint32_t heal_percentage_enemies{100};
    bool show_notification{true};
    bool allow_ghost_form{true};
    bool revive_cell{true};
    bool die_as_ghost{true};
    float chance_of_tp_stone{100.f};
    float bleedout_time{20.f};
    std::vector<std::string> diffi{"Anywhere", "Safe Places", "Inns & Homes"};
};
void IGMenu::Draw()
{
    if (FUCK::CollapsingHeader("Settings", ImGuiTreeNodeFlags_DefaultOpen))
    {
        DrawMenu();
    }
    if (FUCK::CollapsingHeader("System", ImGuiTreeNodeFlags_DefaultOpen))
    {
        DrawSystem();
    }
}
void IGMenu::OnOpen()
{
    LoadSettings();
}
void IGMenu::OnClose()
{
    FORM::AdjustChanceGlobal();
    FORM::AdjustPercGlobal();
    CONF::Update(true);
}

void IGMenu::DrawMenu()
{
    using namespace DEFINE;
    FUCKUtil::SliderInt<uint32_t>(LAB::PEN_PERC, percentage_penalty, CONF::percentage_penalty, 0, 99, HEL::PEN_PERC,
                                  "%d%%");
    FUCKUtil::SliderInt<uint32_t>(LAB::GOLD_PERC, percentage_gold_loss, CONF::percentage_gold_loss, 0, 100,
                                  HEL::GOLD_PERC, "%d%%");
    FUCKUtil::SliderFloat(LAB::STRESS_INCR, stress_increase, CONF::stress_increase, 0.f, 50.f, HEL::STRESS_INCR);
    FUCKUtil::SliderFloat(LAB::SLEEP_DUR, min_sleep_hours, CONF::min_sleep_hours, 0.5f, 24.0f, HEL::SLEEP_DUR, "%.1fh");
    FUCKUtil::FEnumStepper(LAB::LOC_DIFF, &location_difficulty, diffi, CONF::location_difficulty, HEL::LOC_DIFF, 0,
                           false);
    FUCKUtil::SliderInt<uint32_t>(LAB::HEAL_PERC_ENEM, heal_percentage_enemies, CONF::heal_percentage_enemies, 0, 100,
                                  HEL::HEAL_PERC_ENEM, "%d%%");
    FUCKUtil::SliderFloat(LAB::CHANCE_TP_STONE, chance_of_tp_stone, CONF::chance_of_tp_stone, 0.0f, 100.0f,
                          HEL::CHANCE_TP_STONE, "%.2f%%");
    FUCKUtil::SliderFloat(LAB::BLEEDOUT_TIME, bleedout_time, CONF::bleedout_time, 5.f, 40.f, HEL::BLEEDOUT_TIME,
                          "%.2fsec");
    FUCKUtil::Checkbox(LAB::SHOW_NOTIF, show_notification, CONF::show_notification, HEL::SHOW_NOTIF);
    FUCKUtil::Checkbox(LAB::ALLOW_GHOST, allow_ghost_form, CONF::allow_ghost_form, HEL::ALLOW_GHOST);
    FUCKUtil::Checkbox(LAB::DIE_AS_GHOST, die_as_ghost, CONF::die_as_ghost, HEL::DIE_AS_GHOST);
    FUCKUtil::Checkbox(LAB::REVIVE_CELL, revive_cell, CONF::revive_cell, HEL::REVIVE_CELL);
}
void IGMenu::DrawSystem()
{
    if (FUCK::Button("Reset Settings"))
    {
        ResetSettings();
    }
    if (FUCKUtil::ButtonHint(DEFINE::LAB::PREPARE_UNINSTALL, DEFINE::HEL::PREPARE_UNINSTALL))
    {
        UninstallPrepare();
    }
}
void IGMenu::LoadSettings()
{
    percentage_penalty      = CONF::percentage_penalty.GetValue();
    percentage_gold_loss    = CONF::percentage_gold_loss.GetValue();
    stress_increase         = CONF::stress_increase.GetValue();
    min_sleep_hours         = CONF::min_sleep_hours.GetValue();
    location_difficulty     = CONF::location_difficulty.GetValue();
    heal_percentage_enemies = CONF::heal_percentage_enemies.GetValue();
    show_notification       = CONF::show_notification.GetValue();
    allow_ghost_form        = CONF::allow_ghost_form.GetValue();
    die_as_ghost            = CONF::die_as_ghost.GetValue();
    revive_cell             = CONF::revive_cell.GetValue();
    chance_of_tp_stone      = CONF::chance_of_tp_stone.GetValue();
    bleedout_time           = CONF::bleedout_time.GetValue();
}
void IGMenu::ResetSettings()
{
    percentage_penalty      = CONF::LOAD::DEF_PERC_PEN;
    percentage_gold_loss    = CONF::LOAD::DEF_PERCENT_GOLD;
    stress_increase         = CONF::LOAD::DEF_STRESS_INCREASE;
    min_sleep_hours         = CONF::LOAD::DEF_MIN_HOURS_SLEEP;
    location_difficulty     = CONF::LOAD::DEF_LOCATION_DIFF;
    heal_percentage_enemies = CONF::LOAD::DEF_HEAL_PERCENTAGE_ENEMY;
    show_notification       = CONF::LOAD::DEF_SHOW_NOTIF;
    allow_ghost_form        = CONF::LOAD::DEF_ALLOW_GHOST;
    die_as_ghost            = CONF::LOAD::DEF_DIE_WHEN_GHOST;
    revive_cell             = CONF::LOAD::DEF_REVIVE_CELL;
    chance_of_tp_stone      = 100.f;
    bleedout_time           = CONF::LOAD::DEF_BLEEDOUT_TIME;

    CONF::percentage_penalty.SetValue(percentage_penalty);
    CONF::percentage_gold_loss.SetValue(percentage_gold_loss);
    CONF::stress_increase.SetValue(stress_increase);
    CONF::min_sleep_hours.SetValue(min_sleep_hours);
    CONF::location_difficulty.SetValue(location_difficulty);
    CONF::heal_percentage_enemies.SetValue(heal_percentage_enemies);
    CONF::show_notification.SetValue(show_notification);
    CONF::allow_ghost_form.SetValue(allow_ghost_form);
    CONF::die_as_ghost.SetValue(die_as_ghost);
    CONF::revive_cell.SetValue(revive_cell);
    CONF::chance_of_tp_stone.SetValue(chance_of_tp_stone);
    CONF::bleedout_time.SetValue(bleedout_time);

    FORM::AdjustChanceGlobal();
    FORM::AdjustPercGlobal();

    CONF::Update(true);
}
void IGMenu::SafeRemoveSpell(RE::SpellItem* a_spell)
{
    auto pl = RE::PlayerCharacter::GetSingleton();
    if (pl && a_spell)
    {
        if (pl->HasSpell(a_spell))
        {
            pl->RemoveSpell(a_spell);
        }
    }
}
void IGMenu::UninstallPrepare()
{
    SafeRemoveSpell(FORM::g_extraSpellOnDeath);
    SafeRemoveSpell(FORM::g_HealthSpell);
    SafeRemoveSpell(FORM::g_MagickaSpell);
    SafeRemoveSpell(FORM::g_StaminaSpell);
}

inline IGMenu g_somTool;
inline NotifOverlay g_notifOverlay;
void RegisterIGMenu()
{
    if (FUCK::Connect("styyx-shades", 3))
    {
        FUCK::RegisterTool(&g_somTool);
        FUCK::RegisterWindow(&g_notifOverlay);
        g_notifOverlay.OnInit();
    }
}

} // namespace MENU

struct DeathHandler
{
    static void HandleDeath(RE::Actor* a_actor);
    static void ManageGoldLoss(RE::Actor* a_actor);
    static void HealAllEnemies(RE::Actor* a_diedActor);
    static void ManageEnemyHeal(RE::Actor* a_target);
    static void StaggerSurroundingEnemies(RE::Actor* a_target);
    static void ReviveCell(RE::Actor* a_caller, RE::TESObjectCELL* a_cell);
};
void DeathHandler::HandleDeath(RE::Actor* a_actor)
{
    ManageGoldLoss(a_actor);
    HealAllEnemies(a_actor);
    if (a_actor->IsPlayerRef())
    {
        auto cell = a_actor->GetParentCell();
        if (cell && cell->IsInteriorCell())
        {
            ReviveCell(a_actor, cell);
        }
    }
}
void DeathHandler::ManageGoldLoss(RE::Actor* a_actor)
{
    if (!a_actor)
    {
        return;
    }

    if (!a_actor->IsPlayerRef())
    {
        return;
    }

    auto pl          = RE::PlayerCharacter::GetSingleton();
    auto total_gold  = pl->GetItemCount(FORM::g_goldItem);
    auto remove_modi = CONF::percentage_gold_loss.GetValue() / 100.f;

    auto remove_amount =
        std::clamp<int32_t>(static_cast<int32_t>(total_gold * remove_modi), GLOBALS::MIN_GOLD_REMOVED, total_gold);

    if (remove_modi > 0.0f)
    {
        // Removing more than the player has does not cause issues, it only ever goes to 0 and not below
        pl->RemoveItem(FORM::g_goldItem, remove_amount, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    }

    if (CONF::show_notification.GetValue())
    {
        MENU::g_goldMessage = std::format("{} ({}) removed", FORM::g_goldItem->GetName(), remove_amount);
        RE::SendHUDMessage::ShowInventoryChangeMessage(FORM::g_goldItem, remove_amount, false, true);
    }
}
void DeathHandler::HealAllEnemies(RE::Actor* a_diedActor)
{

    if (!a_diedActor)
    {
        return;
    }

    if (!a_diedActor->IsPlayerRef())
    {
        return;
    }

    if (CONF::heal_percentage_enemies.GetValue() <= 0)
    {
        return;
    }

    ManageEnemyHeal(a_diedActor);
}
void DeathHandler::ManageEnemyHeal(RE::Actor* a_target)
{

    auto amount_healed  = CONF::heal_percentage_enemies.GetValue();
    const float modi    = static_cast<float>(amount_healed) / 100.f;
    auto actors_to_heal = ActorUtil::GetNearbyActors(a_target, 1024, true);

    for (auto act : actors_to_heal)
    {
        if (!act || act->IsDead() || !act->Is3DLoaded() || act == a_target)
        {
            continue;
        }
        logs::debug("currently healed actor is: {}", act->GetName());
        auto max = act->GetMaxHealth();
        act->RestoreActorValue(RE::ActorValue::kHealth, max * modi);
    }
}
// used for immortal. Immortal = enemy is 10 levels or more below target and an animal
void DeathHandler::StaggerSurroundingEnemies(RE::Actor* a_target)
{
    std::vector<RE::Actor*> enem{};
    enem = ActorUtil::GetNearbyActors(a_target, 1024, false);
    for (auto e : enem)
    {
        if (e)
        {
            e->TryStagger(1.0, a_target);
        }
    }
}
void DeathHandler::ReviveCell(RE::Actor* a_caller, RE::TESObjectCELL* a_cell)
{

    if (!a_cell)
    {
        return;
    }
    auto actors = a_cell->GetAllActorsInCell();
    for (RE::Actor* actor : actors)
    {
        if (!actor)
        {
            continue;
        }

        if (actor == a_caller)
        {
            continue;
        }

        if (actor->StartsDead())
        {
            continue;
        }
        if (actor->HasKeywordString("NotResurrect") || actor->GetActorBase()->HasKeywordString("NotResurrect"))
        {
            continue;
        }
        if (actor->GetActorBase()->IsSummonable())
        {
            continue;
        }
        bool is_boss = false;
        auto loc     = a_cell->GetLocation();
        if (loc && !loc->promotedRefs.empty())
        {
            for (auto& ref : loc->promotedRefs)
            {
                if (ref.get().get() && ref.get().get() == actor)
                {
                    is_boss = true;
                    break;
                }
            }
        }
        if (is_boss)
        {
            continue;
        }
        actor->Resurrect(true, true);
    }
}

struct StressHandler
{
    static bool CanApplyStress(bool a_forIncrease = true);
    static void IncreaseStress(float a_amount);
    static void DecreaseStress(float a_amount);

    static void HandleHeal();
    static void HandleDeath(bool a_follower);
};
bool StressHandler::CanApplyStress(bool a_forIncrease)
{
    // stress disabled is the bool that gets set to false if Stress and Fear fails to load (by not being used for
    // example)
    if (FORM::STRESS::g_stressDisabled)
    {
        return false;
    }

    if (!FORM::STRESS::stress_enabled_glob || !FORM::STRESS::stress_total_glob)
    {
        return false;
    }

    if (FORM::STRESS::stress_enabled_glob->value < 1.0)
    {
        return false;
    }
    if (a_forIncrease)
    {
        if (FORM::STRESS::stress_total_glob->value >= GLOBALS::MAX_STRESS)
        {
            return false;
        }
    }

    return true;
}
void StressHandler::IncreaseStress(float a_amount)
{
    if (!CanApplyStress())
    {
        return;
    }
    FORM::STRESS::stress_total_glob->value =
        std::clamp(FORM::STRESS::stress_total_glob->value + a_amount, GLOBALS::MIN_STRESS, GLOBALS::MAX_STRESS);

    // maybe make this its own helper function cause it has exactly nothing to do with stress. i hope the 8s thread
    // doesn't come to bite me later :)
    if (CONF::show_notification.GetValue())
    {
        MENU::g_notifOverlay.SetOpen(true);
        std::jthread(
            [=]
            {
                std::this_thread::sleep_for(8s);
                MENU::g_notifOverlay.SetOpen(false);
            })
            .detach();
    }
}
void StressHandler::DecreaseStress(float a_amount)
{
    if (!CanApplyStress(false))
    {
        return;
    }
    FORM::STRESS::stress_total_glob->value =
        std::clamp(FORM::STRESS::stress_total_glob->value - a_amount, GLOBALS::MIN_STRESS, GLOBALS::MAX_STRESS);
}
void StressHandler::HandleHeal()
{
    DecreaseStress(CONF::stress_increase.GetValue());
}
void StressHandler::HandleDeath(bool a_follower)
{
    auto modi = a_follower ? 0.5f : 1.0f;
    IncreaseStress(CONF::stress_increase.GetValue() * modi);
}
struct Penalties
{
    void CastHealthPenalty(RE::Actor* a_target);
    void CastStaminaPenalty(RE::Actor* a_target);
    void CastMagickaPenalty(RE::Actor* a_target);
    void CastAllPenalties(RE::Actor* a_actor);
    static void OnDeath(RE::Actor* a_actor);
    static void OnCure(RE::Actor* a_actor);
    void CastExtraSpell(RE::Actor* a_actor);
};

void CastPenalty(RE::Actor* a_target, RE::SpellItem* a_spell)
{
    if (!a_target)
    {
        return;
    }
    if (!a_spell)
    {
        return;
    }
    if (a_target->HasSpell(a_spell))
    {
        return;
    }
    a_target->ApplySpellToSelf(a_spell);
}

void Penalties::CastHealthPenalty(RE::Actor* a_target)
{
    CastPenalty(a_target, FORM::g_HealthSpell);
}
void Penalties::CastStaminaPenalty(RE::Actor* a_target)
{
    CastPenalty(a_target, FORM::g_StaminaSpell);
}
void Penalties::CastMagickaPenalty(RE::Actor* a_target)
{
    CastPenalty(a_target, FORM::g_MagickaSpell);
}

void Penalties::CastAllPenalties(RE::Actor* a_actor)
{
    if (!a_actor || !FORM::g_HealthSpell || !FORM::g_MagickaSpell || !FORM::g_StaminaSpell ||
        !FORM::g_extraSpellOnDeath)
    {
        logs::error("actor or spells invalid");
        return;
    }

    CastHealthPenalty(a_actor);
    CastStaminaPenalty(a_actor);
    CastMagickaPenalty(a_actor);
    CastExtraSpell(a_actor);
}
void Penalties::OnDeath(RE::Actor* a_actor)
{
    if (!a_actor)
    {
        return;
    }

    auto pen = Penalties{};
    pen.CastAllPenalties(a_actor);
    auto proc = a_actor->currentProcess;
    if (proc)
    {
        proc->essentialDownTimer = CONF::bleedout_time.GetValue();
    }
    DeathHandler::HandleDeath(a_actor);
}
void Penalties::OnCure(RE::Actor* a_actor)
{
    if (!a_actor || !FORM::g_HealthSpell || !FORM::g_MagickaSpell || !FORM::g_StaminaSpell ||
        !FORM::g_extraSpellOnDeath)
    {
        return;
    }
    a_actor->RemoveSpell(FORM::g_HealthSpell);
    a_actor->RemoveSpell(FORM::g_StaminaSpell);
    a_actor->RemoveSpell(FORM::g_MagickaSpell);
    a_actor->RemoveSpell(FORM::g_extraSpellOnDeath);
}

// not really a penalty, but i didn't want to rename the helper
void Penalties::CastExtraSpell(RE::Actor* a_actor)
{
    if (CONF::allow_ghost_form.GetValue())
    {
        CastPenalty(a_actor, FORM::g_extraSpellOnDeath);
    }
}

struct GetBaseAV
{
    static float Call(RE::ActorValueOwner* a_avOwner, RE::ActorValue a_av);
    static inline REL::Relocation<decltype(Call)> func;
};
float GetBaseAV::Call(RE::ActorValueOwner* a_avOwner, RE::ActorValue a_av)
{
    auto ac = skyrim_cast<RE::Character*>(a_avOwner);
    if (!FORM::g_HealthSpell || !FORM::g_StaminaSpell || !FORM::g_MagickaSpell)
    {
        return func(a_avOwner, a_av);
    }

    auto conf            = std::clamp<uint32_t>(CONF::percentage_penalty.GetValue(), 0, 99);
    float reduction_modi = 1.0f - (static_cast<float>(conf) / 100.f);

    if (ac)
    {
        switch (a_av)
        {
            case RE::ActorValue::kHealth:
                if (ac->HasSpell(FORM::g_HealthSpell))
                {
                    return func(a_avOwner, a_av) * reduction_modi;
                }
                break;
            case RE::ActorValue::kMagicka:
                if (ac->HasSpell(FORM::g_MagickaSpell))
                {
                    return func(a_avOwner, a_av) * reduction_modi;
                }
                break;
            case RE::ActorValue::kStamina:
                if (ac->HasSpell(FORM::g_StaminaSpell))
                {
                    return func(a_avOwner, a_av) * reduction_modi;
                }
                break;
            default:
                break;
        }
    }


    return func(a_avOwner, a_av);
}

namespace SLEEP
{

using RES = RE::BSEventNotifyControl;

inline float sleep_hours{0.0};
inline bool is_sleeping{false};

struct SleepStart : REX::Singleton<SleepStart>, RE::BSTEventSink<RE::TESSleepStartEvent>
{
    void ProcessStart();
    RES ProcessEvent(const RE::TESSleepStartEvent* a_event, RE::BSTEventSource<RE::TESSleepStartEvent>*) override;
};

void SleepStart::ProcessStart()
{
    sleep_hours = RE::Calendar::GetSingleton()->GetHoursPassed();
    is_sleeping = true;
}
RES SleepStart::ProcessEvent(const RE::TESSleepStartEvent* a_event, RE::BSTEventSource<RE::TESSleepStartEvent>*)
{
    if (!a_event)
    {
        return RES::kContinue;
    }
    ProcessStart();
    return RES::kContinue;
}

struct Util
{
    static bool IsSafeToCure(RE::TESObjectCELL* a_cell);
};

bool Util::IsSafeToCure(RE::TESObjectCELL* a_cell)
{
    if (!a_cell)
    {
        return true;
    }
    const auto loc = a_cell->GetLocation();
    if (!loc)
    {
        return true;
    }

    // 0 = anywhere, 1 = non-dangerous, 2 = inns, playerhomes
    uint32_t diff = CONF::location_difficulty.GetValue();

    switch (diff)
    {
        case 2:
            return a_cell->IsPlayerHome() || loc->HasKeywordByEditorID("LocTypeInn");
        case 1:
            return !CellUtil::IsDungeon(a_cell) && a_cell->IsInteriorCell();
        case 0:
            return true;
        default:
            return true;
    }
}

struct SleepStop : REX::Singleton<SleepStop>, RE::BSTEventSink<RE::TESSleepStopEvent>
{
    void ProcessStop();


    RES ProcessEvent(const RE::TESSleepStopEvent* a_event, RE::BSTEventSource<RE::TESSleepStopEvent>*) override;
};
void SleepStop::ProcessStop()
{
    sleep_hours = RE::Calendar::GetSingleton()->GetHoursPassed() - sleep_hours;
    if (sleep_hours >= CONF::min_sleep_hours.GetValue() - 0.2)
    {
        RE::PlayerCharacter* pl = RE::PlayerCharacter::GetSingleton();
        const auto cell         = pl->GetParentCell();
        if (Util::IsSafeToCure(cell))
        {
            Penalties::OnCure(pl);
        }
    }
}
RES SleepStop::ProcessEvent(const RE::TESSleepStopEvent* a_event, RE::BSTEventSource<RE::TESSleepStopEvent>*)
{
    if (!a_event)
    {
        return RES::kContinue;
    }
    ProcessStop();
    return RES::kContinue;
}

void InstallSleepEvents()
{

    if (auto holder = RE::ScriptEventSourceHolder::GetSingleton(); holder)
    {
        holder->AddEventSink(SleepStart::GetSingleton());
        holder->AddEventSink(SleepStop::GetSingleton());
        logs::info("Installed sleep event sinks");
    }
}

} // namespace SLEEP

namespace EFFECT
{

using RES = RE::BSEventNotifyControl;

struct EffectApply : REX::Singleton<EffectApply>, RE::BSTEventSink<RE::TESMagicEffectApplyEvent>
{
    RES ProcessEvent(const RE::TESMagicEffectApplyEvent* a_event,
                     RE::BSTEventSource<RE::TESMagicEffectApplyEvent>*) override;
};
RES EffectApply::ProcessEvent(const RE::TESMagicEffectApplyEvent* a_event,
                              RE::BSTEventSource<RE::TESMagicEffectApplyEvent>*)
{
    // this gets spammed for every spell and every effect on every spell.
    // i hope my early returns make it easier on the game
    if (!a_event)
    {
        return RES::kContinue;
    }
    auto effect = RE::TESForm::LookupByID<RE::EffectSetting>(a_event->magicEffect);
    if (!effect)
    {
        return RES::kContinue;
    }
    if (!effect->HasKeyword(FORM::g_cureKeyword))
    {
        return RES::kContinue;
    }
    auto targ = a_event->target.get();
    if (!targ)
    {
        return RES::kContinue;
    }
    auto actor = targ->As<RE::Actor>();
    if (!actor)
    {
        return RES::kContinue;
    }
    Penalties::OnCure(actor);
    return RES::kContinue;
}

void InstallEvent()
{
    if (const auto holder = RE::ScriptEventSourceHolder::GetSingleton(); holder)
    {
        holder->AddEventSink(EffectApply::GetSingleton());
        logs::info("Added EffectApply event sink");
    }
}

} // namespace EFFECT

struct PlayerPotion
{
    static void Call(RE::PlayerCharacter* a_this, RE::AlchemyItem* a_alch, RE::ExtraDataList* a_extra);
    static inline REL::Relocation<decltype(Call)> func;
};
void PlayerPotion::Call(RE::PlayerCharacter* a_this, RE::AlchemyItem* a_alch, RE::ExtraDataList* a_extra)
{

    if (a_alch->HasKeyword(FORM::g_cureKeyword))
    {
        Penalties::OnCure(a_this);
    }
    func(a_this, a_alch, a_extra);
}

// here's where the alt death actually works
// anything else is basically the effects that work on death prevention
struct Phoenix : public DDS::DeathRegisterBase
{
    DDS::MortalState GetDeathState(RE::Actor* a_target, RE::Actor* a_attacker, bool a_instant) override
    {
        if (a_target && a_target->HasSpell(FORM::g_extraSpellOnDeath) && CONF::die_as_ghost.GetValue())
        {
            return DDS::MortalState::Death;
        }

        if (a_target && a_target->IsAnimal())
        {
            return DDS::MortalState::Death;
        }

        if (a_attacker && a_attacker->IsAnimal() && a_target && a_target->GetLevel() > a_attacker->GetLevel() + 10)
        {
            return DDS::MortalState::Immortal;
        }

        if (a_target && !a_target->IsPlayerRef())
        {
            // NPCs need the token in their inventory in order to get revived
            auto count = a_target->GetItemCount(FORM::g_reviveToken);
            if (count >= 1)
            {
                return DDS::MortalState::Downed;
            }
            return DDS::MortalState::Death;
        }
        return DDS::MortalState::Downed;
    }

    void OnDefyDeath(DDS::DeathDefianceData& data) override
    {
        if (data.target())
        {
            switch (data.mortalState())
            {
                case DDS::MortalState::Downed:
                {
                    Penalties::OnDeath(data.target());
                    DeathHandler::StaggerSurroundingEnemies(data.target());
                    if (data.target()->IsPlayerRef())
                    {
                        StressHandler::HandleDeath(false);
                        return;
                    }
                    if (data.target()->IsPlayerTeammate())
                    {
                        StressHandler::HandleDeath(true);
                    }
                    data.target()->RemoveItem(FORM::g_reviveToken, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr,
                                              nullptr);
                }
                break;

                case DDS::MortalState::Immortal:
                    DeathHandler::StaggerSurroundingEnemies(data.target());
                    break;
                default:
                    break;
            }
        }
    }

    RE::BSString GetEventName(DDS::DeathDefianceData& data) { return data.eventName(); }

    static void RegisterDDS()
    {
        auto dds_intfc = DeathDefianceSystemAPI::RequestInterface();
        if (!dds_intfc)
        {
            SKSE::stl::report_and_fail("Can not find Death Defiance System's dll, please make sure you have it "
                                       "installed for your game version!");
        }
        Phoenix* func = new Phoenix{};
        dds_intfc->Register(func, 10);
    }
};
} // namespace SOM


void InstallHooks()
{
    HookUtils::WriteVFunc<RE::PlayerCharacter, 5, 0x3, SOM::GetBaseAV>();
    HookUtils::WriteVFunc<RE::Character, 5, 0x3, SOM::GetBaseAV>();
    HookUtils::WriteCall5<SOM::PlayerPotion>(HOOK::g_IDPlayerPotion, HOOK::g_OffsetPlayerPotion);
}

void SetGlobalPerc()
{
    SOM::FORM::g_PenaltyPercent->value = SOM::CONF::percentage_penalty.GetValue();
}

void OnNewGame()
{
    SetGlobalPerc();
    SOM::FORM::AdjustChanceGlobal();
    SOM::FORM::AdjustPercGlobal();
}

void OnGameLoaded()
{
    SetGlobalPerc();
    SOM::FORM::AdjustChanceGlobal();
    SOM::FORM::AdjustPercGlobal();
}

void List(SKSE::MessagingInterface::Message* a_msg)
{

    switch (a_msg->type)
    {
        case SKSE::MessagingInterface::kPostLoad:
            SOM::Phoenix::RegisterDDS();
            break;
        case SKSE::MessagingInterface::kDataLoaded:
            SOM::FORM::LoadForms();
            SOM::SLEEP::InstallSleepEvents();
            SOM::EFFECT::InstallEvent();
            SOM::MENU::RegisterIGMenu();
            break;
        case SKSE::MessagingInterface::kNewGame:
            OnNewGame();
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
            OnGameLoaded();
            break;
        default:
            break;
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    Init(skse);
    SKSE::AllocTrampoline(14 * 1);
    SOM::CONF::Update();
    SKSE::GetMessagingInterface()->RegisterListener(List);
    InstallHooks();
    return true;
}