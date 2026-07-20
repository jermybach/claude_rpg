#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"
#include "Core/Containers/TArray.h"
#include "Engine/Data/FormID.h"

// Quest engine (docs/03 §8): data-driven stages/objectives, event-driven
// advancement (no polling). Quest world effects go to quests_world.json,
// per-quest progress to quests_player.json (docs/03 §7.3).
//
// TODO ROADMAP (Quests):
//  - [D18] QuestRecord parse; EventBus (EventKill/EventItemAcquired/EventTalkedTo/
//          EventEnterTrigger); objective subscription; stage advance + onEnter
//          actions (give item/set global/move actor); XP grant; journal UI feed
//  - [D18] setstage/getstage console commands
//  - [D22] author QstWaterChip + QstClearNest per docs/07 §D
//  - [ ]   condition system shared with dialogue (stageAtLeast/repAtLeast/hasItem)

enum class EObjectiveType : u8 { Kill, Collect, TalkTo, GoTo };

struct QuestObjective {
    EObjectiveType eType = EObjectiveType::Kill;
    FormID idTarget;             // base record (kill/collect) or actor/trigger ref
    u32    cRequired = 1;
    u32    cCurrent = 0;         // per-player state (quests_player.json)
    String strText;              // journal line
};

struct QuestStage {
    u32 nStage = 0;              // 10, 20, 30... Bethesda-style gaps for insertions
    TArray<QuestObjective> objectives;
    // TODO(D18): onEnter actions, completion conditions
};

struct QuestState {
    FormID idQuest;
    u32    nCurrentStage = 0;
    bool   bCompleted = false;
};
