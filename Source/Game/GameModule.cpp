#include "Engine/Console/Console.h"
#include "Core/Debug/Log.h"

// Gameplay layer anchor TU. Systems land here per the sprint plan:
//  - [D10] Player/: controller + camera + interaction        (docs/06 D10)
//  - [D14] AI/: states + perception + factions               (docs/06 D14-D16)
//  - [D15] Combat/: weapons, damage types, hitscan, melee    (docs/06 D15)
//  - [D17] Items/: inventory, equip slots, containers        (docs/06 D17)
//  - [D18] Quests/ + Dialogue/ runtime                       (docs/06 D18)
//  - [D19] Economy/: vendor + pricing                        (docs/06 D19)
//  - [D17+] Screens/: HUD, menus, inventory/barter/journal   (docs/06 D17-D19)

CONVAR_INT(g_cvGodMode, "tgm_state", 0, kConFlagCheat, "God mode state (toggled by tgm)");

CONCOMMAND(Cmd_ToggleGodMode, "tgm", "Toggle god mode")
{
    ConVar* pVar = Console::FindVar("tgm_state");
    pVar->SetFromString(pVar->GetInt() ? "0" : "1");
    LOG_INFO(Game, "god mode %s", pVar->GetInt() ? "ON" : "OFF");
}
