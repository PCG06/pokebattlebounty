#ifndef GUARD_QUESTS_H
#define GUARD_QUESTS_H

#include "constants/quests.h"

struct SubQuest
{
    const u8 id;
    const u8 *name;
    const u8 *desc;
    const u8 *map;
    const u16 sprite;
    const u8 spritetype;
    const u8 *type;
};

struct MainQuest
{
    const u8 *name;
    const u8 *desc;
    const u8 *donedesc;
    const u8 *map;
    const u16 sprite;
    const u8 spritetype;
    const struct SubQuest *subquests;
    const u8 numSubquests;
};

extern const struct MainQuest gMainQuests[];
extern const struct SubQuest gSubQuests1[];
extern const struct SubQuest gSubQuests2[];

// functions
void QuestMenu_Init(u32 a0, MainCallback callback);
void Task_QuestMenu_OpenFromStartMenu(u8);
u8 *QuestMenu_CopyQuestName(u8 *dst, u32 questId);
u8 *QuestMenu_CopySubquestName(u8 *dst, u32 parentId, u32 childId);
void QuestMenu_ResetMenuSaveData(void);

void SetQuestUnlocked(u32 questId);
void SetQuestActiveState(u32 questId);
void SetQuestInactiveState(u32 questId);
void SetQuestRewardState(u32 questId);
void SetQuestCompletedState(u32 questId);
void SetQuestFavoriteState(u32 questId);
void SetSubquestCompletedState(u32 parentId, u32 childId);
void SetSubquestInactiveState(u32 parentId, u32 childId);

bool32 IsQuestUnlocked(u32 questId);
bool32 IsQuestActiveState(u32 questId);
bool32 IsQuestInactiveState(u32 questId);
bool32 IsQuestRewardState(u32 questId);
bool32 IsQuestCompletedState(u32 questId);
bool32 IsQuestFavoriteState(u32 questId);
bool32 IsSubquestCompletedState(u32 parentId, u32 childId);
bool32 AreAllSubquestsComplete(u32 questId);

void RemoveQuestActiveState(u32 questId);
void RemoveQuestRewardState(u32 questId);
void RemoveQuestFavoriteState(u32 questId);

u32 GetSubquestCountFromQuest(u32 questId);
u32 CountCompletedSubquests(u32 questId);

void Debug_SetAllQuestsUnlocked(void);
void Debug_SetAllQuestsActiveState(void);
void Debug_SetAllQuestsRewardState(void);
void Debug_SetAllQuestsCompletedState(void);

// quest icons
u32 GetQuestIconForObjectEvent(struct ObjectEvent *);
void HandleQuestIconForSingleObjectEvent(struct ObjectEvent*);
void RefreshQuestIcons(void);

#endif // GUARD_QUESTS_H
