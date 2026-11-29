#include "global.h"
#include "bg.h"
#include "decompress.h"
#include "event_object_movement.h"
#include "gpu_regs.h"
#include "item_icon.h"
#include "list_menu.h"
#include "main.h"
#include "malloc.h"
#include "menu.h"
#include "menu_helpers.h"
#include "overworld.h"
#include "palette.h"
#include "pokemon_icon.h"
#include "quests.h"
#include "region_map.h"
#include "scanline_effect.h"
#include "sound.h"
#include "string_util.h"
#include "task.h"
#include "trainer_see.h"
#include "constants/items.h"
#include "constants/quests.h"
#include "constants/songs.h"
#include "constants/trainer_types.h"
#include "constants/rgb.h"
#include "data/quests.h"

#define tPageItems      data[4]
#define tItemPcParam    data[6]

struct QuestMenuResources
{
    MainCallback savedCallback;
    u8 moveModeOrigPos;
    u8 spriteIconSlot;
    u8 maxShowed;
    u8 nItems;
    u8 filterMode;
    u8 parentId; // for subquests
    u8 scrollIndicatorArrowPairId;
    bool8 restoreCursor;
    s16 data[3];
    u16 oldPaletteTag;
};

struct QuestMenuStaticResources
{
    MainCallback savedCallback;
    u8 initialized;
    u16 scroll;
    u16 row;
    u16 storedScrollOffset;
    u16 storedRowPosition;
};

// RAM
EWRAM_DATA static struct QuestMenuResources *sStateDataPtr = NULL;
EWRAM_DATA static u8 *sBg1TilemapBuffer = NULL;
EWRAM_DATA static struct ListMenuItem *sListMenuItems = NULL;
EWRAM_DATA static struct QuestMenuStaticResources sListMenuState = {0};
EWRAM_DATA static u8 sItemMenuIconSpriteIds[12] = {0};        // from pokefirered src/item_menu_icons.c
EWRAM_DATA static void *sQuestNamePointer = NULL;
EWRAM_DATA static u8 **sQuestNameArray = NULL;

// This File's Functions
static void MainCB(void);
static void VBlankCB(void);
static void RunSetup(void);

static bool32 SetupGraphics(void);
static bool32 LoadGraphics(void);
static void QuestMenu_InitWindows(void);
static bool32 InitBackgrounds(void);
static void InitItems(void);
static bool32 AllocateResourcesForListMenu(void);
static void AllocateMemoryForArray(void);
static void PlaceTopMenuScrollIndicatorArrows(void);
static void SetInitializedFlag(u32 a0);

static u32 GetCursorPosition(void);
static void SetCursorPosition(void);
static void SetScrollPosition(void);
static bool32 IfScrollIsOutOfBounds(void);
static bool32 IfRowIsOutOfBounds(void);
static void SaveScrollAndRow(s16 *data);

static void ClearModeOnStartup(void);
static u32 ManageMode(u32 action);
static u32 ToggleAlphaMode(u32 mode);
static u32 ToggleSubquestMode(u32 mode);
static u32 IncrementMode(u32 mode);
static bool32 IsSubquestMode(void);
static bool32 IsNotFilteredMode(void);
static bool32 IsAlphaMode(void);

static void BuildMenuTemplate(void);
static u32 GetModeAndGenerateList(void);
static u32 CountNumberListRows(void);
static u8 *DefineQuestOrder(void);
static u32 GenerateSubquestList(void);
static u32 GenerateList(bool32 isFiltered);
static void AssignCancelNameAndId(u32 numRow);

static u32 QuestMenu_GetSetSubquestState(u32 parentId, u32 childId, u32 caseId);
static u32 QuestMenu_GetSetQuestState(u32 questId, u32 caseId);

static u32 CountUnlockedQuests(void);
static u32 CountInactiveQuests(void);
static u32 CountActiveQuests(void);
static u32 CountRewardQuests(void);
static u32 CountCompletedQuests(void);
static u32 CountFavoriteQuests(void);

static void PopulateEmptyRow(u32 countQuest);
static void PrependQuestNumber(u32 countQuest);
static void SetFavoriteQuest(u32 countQuest);
static void PopulateQuestName(u32 countQuest);
static void PopulateSubquestName(u32 parentId, u32 childId);
static void PopulateListRowNameAndId(u32 row, u32 questId);
static bool32 DoesQuestHaveChildrenAndNotInactive(u32 questId);
static void AddSubQuestButton(u32 questId);
static void QuestMenu_AddTextPrinterParameterized(u8 windowId, u8 fontId, const u8 *str, u8 x, u8 y, u8 letterSpacing, u8 lineSpacing, u8 speed,  u8 colorIdx);
static void MoveCursorFunc(s32 questId, bool8 onInit, struct ListMenu *list);
static void PlayCursorSound(bool32 firstRun);
static void PrintDetailsForCancel(void);
static void GenerateAndPrintQuestDetails(u32 questId);
static void GenerateQuestLocation(u32 questId);
static void PrintQuestLocation(u32 questId);
static void GenerateQuestFlavorText(u32 questId);
static void UpdateQuestFlavorText(u32 questId);
static void PrintQuestFlavorText(u32 questId);

static void DetermineSpriteType(u32 questId);
static void QuestMenu_CreateSprite(u32 questId, u32 idx, u32 spriteType);
static void ResetSpriteState(void);
static void QuestMenu_DestroySprite(u32 idx);

static void GenerateStateAndPrint(u8 windowId, u32 questId, u8 y);
static u32 GenerateSubquestState(u32 questId);
static u32 GenerateQuestState(u32 questId);
static void PrintQuestState(u32 windowId, u32 y, u32 colorIndex);

static void GenerateAndPrintHeader(void);
static void GenerateDenominatorNumQuests(void);
static void GenerateNumeratorNumQuests(void);
static void GenerateMenuContext(void);
static void PrintNumQuests(void);
static void PrintMenuContext(void);
static void PrintTypeFilterButton(void);

static void Task_Main(u8 taskId);
static void ManageFavorites(u32 index);
static void Task_QuestMenuCleanUp(u8 taskId);
static void RestoreSavedScrollAndRow(s16 *data);
static void ResetCursorToTop(s16 *data);
static void QuestMenu_RemoveScrollIndicatorArrowPair(void);
static void EnterSubquestModeAndCleanUp(u8 taskId, s16 *data, u32 questId);
static void ChangeModeAndCleanUp(u8 taskId);
static void ToggleAlphaModeAndCleanUp(u8 taskId);
static void ToggleFavoriteAndCleanUp(u8 taskId, u32 questId);
static bool32 CheckSelectedIsCancel(u32 questId);
static void ReturnFromSubquestAndCleanUp(u8 taskId);

static void SetGpuRegBaseForFade(void);
static void InitFadeVariables(u8 taskId, u32 blendWeight, u32 frameDelay, u32 frameTimerBase, u32 delta);
static void PrepareFadeOut(u8 taskId);
static bool32 HandleFadeOut(u8 taskId);
static void PrepareFadeIn(u8 taskId);
static bool32 HandleFadeIn(u8 taskId);
static void Task_FadeOut(u8 taskId);
static void Task_FadeIn(u8 taskId);

static void Task_QuestMenuWaitFadeAndBail(u8 taskId);
static void FadeAndBail(void);
static void FreeResources(void);
static void TurnOffQuestMenu(u8 taskId);
static void Task_QuestMenuTurnOff1(u8 taskId);
static void Task_QuestMenuTurnOff2(u8 taskId);

// Tiles, palettes and tilemaps for the Quest Menu
static const u32 sQuestMenuTiles[] = INCGFX_U32("graphics/quest_menu/tiles.png", ".4bpp.smol");
static const u16 sQuestMenuBgPals[] = INCGFX_U16("graphics/quest_menu/palette.pal", ".gbapal");
static const u32 sQuestMenuTilemap[] = INCGFX_U32("graphics/quest_menu/menu.bin", ".smolTM");

// Strings used for the Quest Menu
static const u8 sText_Empty[] = _("");
static const u8 sText_AllHeader[] = _("All Missions");
static const u8 sText_InactiveHeader[] = _("Inactive Missions");
static const u8 sText_ActiveHeader[] = _("Active Missions");
static const u8 sText_RewardHeader[] = _("Reward Available");
static const u8 sText_CompletedHeader[] = _("Completed Missions");
static const u8 sText_QuestNumberDisplay[] = _("{STR_VAR_1}/{STR_VAR_2}");
static const u8 sText_Unk[] = _("??????");
static const u8 sText_Active[] = _("Active");
static const u8 sText_Reward[] = _("Reward");
static const u8 sText_Complete[] = _("Done");
static const u8 sText_ShowLocation[] =  _("Location: {STR_VAR_2}");
static const u8 sText_StartForMore[] =  _("Start for more details.");
static const u8 sText_ReturnRecieveReward[] = _("Return to {STR_VAR_2}\nto recieve your reward!");
static const u8 sText_SubQuestButton[] = _(" {A_BUTTON}");
static const u8 sText_Type[] = _("{R_BUTTON} Type");
static const u8 sText_Read[] = _("Read");
static const u8 sText_Back[] = _("Back");
static const u8 sText_DotSpace[] = _(". ");
static const u8 sText_Close[] = _("Close");
static const u8 sText_ColorGreen[] = _("{COLOR}{GREEN}");
static const u8 sText_AZ[] = _(" A-Z");

// BG layer defintions
static const struct BgTemplate sQuestMenuBgTemplates[2] =
{
    {
        // All text and content is loaded to this window
        .bg = 0,
        .charBaseIndex = 0,
        .mapBaseIndex = 31,
        .priority = 1
    },
    {
        // Backgrounds and UI elements are loaded to this window
        .bg = 1,
        .charBaseIndex = 3,
        .mapBaseIndex = 30,
        .priority = 2
    }
};

// Window definitions
static const struct WindowTemplate sQuestMenuHeaderWindowTemplates[] =
{
    {
        // 0: Content window
        .bg = 0,
        .tilemapLeft = 0,
        .tilemapTop = 2,
        .width = 30,
        .height = 8,
        .paletteNum = 15,
        .baseBlock = 1
    },
    {
        // 1: Footer window
        .bg = 0,
        .tilemapLeft = 0,
        .tilemapTop = 12,
        .width = 30,
        .height = 12,
        .paletteNum = 15,
        .baseBlock = 361
    },
    {
        // 2: Header window
        .bg = 0,
        .tilemapLeft = 0,
        .tilemapTop = 0,
        .width = 30,
        .height = 2,
        .paletteNum = 15,
        .baseBlock = 721
    },
    DUMMY_WIN_TEMPLATE
};

// Font color combinations for printed text
static const u8 sQuestMenuWindowFontColors[][4] =
{
    {
        // Header of Quest Menu
        TEXT_COLOR_TRANSPARENT,
        TEXT_COLOR_DARK_GRAY,
        TEXT_COLOR_TRANSPARENT
    },
    {
        // Reward state progress indicator
        TEXT_COLOR_TRANSPARENT,
        TEXT_COLOR_RED,
        TEXT_COLOR_TRANSPARENT
    },
    {
        // Done state progress indicator
        TEXT_COLOR_TRANSPARENT,
        TEXT_COLOR_GREEN,
        TEXT_COLOR_TRANSPARENT
    },
    {
        // Active state progress indicator
        TEXT_COLOR_TRANSPARENT,
        TEXT_COLOR_BLUE,
        TEXT_COLOR_TRANSPARENT
    },
    {
        // Footer flavor text
        TEXT_COLOR_TRANSPARENT,
        TEXT_COLOR_WHITE,
        TEXT_COLOR_TRANSPARENT
    },
};

// Functions begin here

// ported from firered by ghoulslash
void QuestMenu_Init(u32 a0, MainCallback callback)
{
    if (a0 >= 2)
    {
        SetMainCallback2(callback);
        return;
    }

    if ((sStateDataPtr = Alloc(sizeof(struct QuestMenuResources))) == NULL)
    {
        SetMainCallback2(callback);
        return;
    }

    if (a0 != 1)
    {
        sListMenuState.savedCallback = callback;
        sListMenuState.scroll = sListMenuState.row = 0;
    }

    sStateDataPtr->moveModeOrigPos = 0xFF;
    sStateDataPtr->spriteIconSlot = 0;
    sStateDataPtr->scrollIndicatorArrowPairId = 0xFF;
    sStateDataPtr->savedCallback = 0;

    for (u32 i = 0; i < 3; i++)
    {
        sStateDataPtr->data[i] = 0;
    }

    SetMainCallback2(RunSetup);
}

static void MainCB(void)
{
    RunTasks();
    AnimateSprites();
    BuildOamBuffer();
    DoScheduledBgTilemapCopiesToVram();
    UpdatePaletteFade();
}

static void VBlankCB(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

static void RunSetup(void)
{
    while (TRUE)
    {
        if (SetupGraphics() == TRUE)
        {
            break;
        }
    }
}

static bool32 SetupGraphics(void)
{
    u8 taskId;
    switch (gMain.state)
    {
    case 0:
        SetVBlankHBlankCallbacksToNull();
        ClearScheduledBgCopiesToVram();
        gMain.state++;
        break;
    case 1:
        ScanlineEffect_Stop();
        gMain.state++;
        break;
    case 2:
        FreeAllSpritePalettes();
        gMain.state++;
        break;
    case 3:
        ResetPaletteFade();
        gMain.state++;
        break;
    case 4:
        ResetSpriteData();
        gMain.state++;
        break;
    case 5:
        ResetSpriteState();
        gMain.state++;
        break;
    case 6:
        ResetTasks();
        gMain.state++;
        break;
    case 7:
        if (InitBackgrounds())
        {
            sStateDataPtr->data[0] = 0;
            gMain.state++;
        }
        else
        {
            FadeAndBail();
            return TRUE;
        }
        break;
    case 8:
        if (LoadGraphics() == TRUE)
        {
            gMain.state++;
        }
        break;
    case 9:
        QuestMenu_InitWindows();
        gMain.state++;
        break;
    case 10:
        ClearModeOnStartup();
        InitItems();
        SetCursorPosition();
        SetScrollPosition();
        gMain.state++;
        break;
    case 11:
        if (AllocateResourcesForListMenu())
        {
            gMain.state++;
        }
        else
        {
            FadeAndBail();
            return TRUE;
        }
        break;
    case 12:
        AllocateMemoryForArray();
        BuildMenuTemplate();
        gMain.state++;
        break;
    case 13:
        GenerateAndPrintHeader();
        gMain.state++;
        break;
    case 14:
        gMain.state++;
        break;
    case 15:
        taskId = CreateTask(Task_Main, 0);
        gTasks[taskId].data[0] = ListMenuInit(&gMultiuseListMenuTemplate, sListMenuState.scroll, sListMenuState.row);
        gMain.state++;
        break;
    case 16:
        PlaceTopMenuScrollIndicatorArrows();
        gMain.state++;
        break;
    case 17:
        gMain.state++;
        break;
    case 18:
        if (sListMenuState.initialized == 1)
        {
            BlendPalettes(0xFFFFFFFF, 16, RGB_BLACK);
        }
        gMain.state++;
        break;
    case 19:
        if (sListMenuState.initialized == 1)
        {
            BeginNormalPaletteFade(0xFFFFFFFF, 0, 16, 0, RGB_BLACK);
        }
        else
        {
            BeginNormalPaletteFade(0xFFFFFFFF, 0, 16, 0, RGB_BLACK);
            SetInitializedFlag(1);
        }
        gMain.state++;
        break;
    default:
        SetVBlankCallback(VBlankCB);
        SetMainCallback2(MainCB);
        return TRUE;
    }
    return FALSE;
}

static bool32 LoadGraphics(void)
{
    switch (sStateDataPtr->data[0])
    {
    case 0:
        ResetTempTileDataBuffers();
        DecompressAndCopyTileDataToVram(1, sQuestMenuTiles, 0, 0, 0);
        sStateDataPtr->data[0]++;
        break;
    case 1:
        if (FreeTempTileDataBuffersIfPossible() != TRUE)
        {
            DecompressDataWithHeaderWram(sQuestMenuTilemap, sBg1TilemapBuffer);
            sStateDataPtr->data[0]++;
        }
        break;
    case 2:
        LoadPalette(sQuestMenuBgPals, 0x00, 0x60);
        sStateDataPtr->data[0]++;
        break;
    case 3:
        sStateDataPtr->data[0]++;
        break;
    default:
        sStateDataPtr->data[0] = 0;
        return TRUE;
    }
    return FALSE;
}

static void QuestMenu_InitWindows(void)
{
    InitWindows(sQuestMenuHeaderWindowTemplates);
    DeactivateAllTextPrinters();

    for (u32 i = 0; i < 3; i++)
    {
        FillWindowPixelBuffer(i, 0x00);
        PutWindowTilemap(i);
    }

    ScheduleBgCopyTilemapToVram(0);
}

static bool32 InitBackgrounds(void)
{
    ResetAllBgsCoordinatesAndBgCntRegs();
    sBg1TilemapBuffer = Alloc(0x800);
    if (sBg1TilemapBuffer == NULL)
    {
        return FALSE;
    }

    memset(sBg1TilemapBuffer, 0, 0x800);
    ResetBgsAndClearDma3BusyFlags(0);
    InitBgsFromTemplates(0, sQuestMenuBgTemplates, NELEMS(sQuestMenuBgTemplates));
    SetBgTilemapBuffer(1, sBg1TilemapBuffer);
    ScheduleBgCopyTilemapToVram(1);
    SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON);
    SetGpuReg(REG_OFFSET_BLDCNT, 0);
    ShowBg(0);
    ShowBg(1);
    return TRUE;
}

static void InitItems(void)
{
    sStateDataPtr->nItems = (CountNumberListRows()) - 1;

    sStateDataPtr->maxShowed = sStateDataPtr->nItems + 1 <= 4
                             ? sStateDataPtr->nItems + 1
                             : 4;
}

#define try_alloc(ptr__, size) ({ \
        void ** ptr = (void **)&(ptr__);    \
        *ptr = Alloc(size);                 \
        if (*ptr == NULL)                   \
        {                                   \
            FreeResources();                \
            FadeAndBail();                  \
            return FALSE;                   \
        }                                   \
    })

static bool32 AllocateResourcesForListMenu(void)
{
    try_alloc(sListMenuItems, sizeof(struct ListMenuItem) * CountNumberListRows() + 1);
    return TRUE;
}

void AllocateMemoryForArray(void)
{
    u32 allocateRows = QUEST_ARRAY_COUNT + 1;
    sQuestNameArray = Alloc(sizeof(void *) * allocateRows);

    for (u32 i = 0; i < allocateRows; i++)
    {
        sQuestNameArray[i] = Alloc(sizeof(u8) * 32);
    }
}

static void PlaceTopMenuScrollIndicatorArrows(void)
{
    u32 listSize = CountNumberListRows();

    if (listSize < sStateDataPtr->maxShowed)
    {
        listSize = sStateDataPtr->maxShowed;
    }

    sStateDataPtr->scrollIndicatorArrowPairId = AddScrollIndicatorArrowPairParameterized(2, 94, 8, 90, (listSize - sStateDataPtr->maxShowed), 110, 110, &sListMenuState.scroll);
}

static void SetInitializedFlag(u32 a0)
{
    sListMenuState.initialized = a0;
}

static u32 GetCursorPosition(void)
{
    return sListMenuState.scroll + sListMenuState.row;
}

static void SetCursorPosition(void)
{
    if (IfScrollIsOutOfBounds())
    {
        sListMenuState.scroll = (sStateDataPtr->nItems + 1) - sStateDataPtr->maxShowed;
    }

    if (IfRowIsOutOfBounds())
    {
        if (sStateDataPtr->nItems + 1 < 2)
        {
            sListMenuState.row = 0;
        }
        else
        {
            sListMenuState.row = sStateDataPtr->nItems;
        }
    }
}


static void SetScrollPosition(void)
{
    if (sListMenuState.row > 3)
    {
        for (u32 i = 0; i <= sListMenuState.row - 3; i++)
        {
            if (sListMenuState.scroll + sStateDataPtr->maxShowed == sStateDataPtr->nItems + 1)
                break;

            sListMenuState.row--;
            sListMenuState.scroll++;
        }
    }
}

static bool32 IfScrollIsOutOfBounds(void)
{
    if (sListMenuState.scroll != 0
     && sListMenuState.scroll + sStateDataPtr->maxShowed > sStateDataPtr->nItems + 1)
    {
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

static bool32 IfRowIsOutOfBounds(void)
{
    if (sListMenuState.scroll + sListMenuState.row >= sStateDataPtr->nItems + 1)
    {
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

static void SaveScrollAndRow(s16 *data)
{
    ListMenuGetScrollAndRow(data[0], &sListMenuState.storedScrollOffset, &sListMenuState.storedRowPosition);
}

void ClearModeOnStartup(void)
{
    sStateDataPtr->filterMode = 0;
}

static u32 ManageMode(u32 action)
{
    u32 mode = sStateDataPtr->filterMode;

    switch (action)
    {
    case SUB:
        mode = ToggleSubquestMode(mode);
        break;

    case ALPHA:
        mode = ToggleAlphaMode(mode);
        sStateDataPtr->restoreCursor = FALSE;
        break;

    case INCREMENT:
    default:
        mode = IncrementMode(mode);
        sStateDataPtr->restoreCursor = FALSE;
        break;
    }
    return mode;
}

static u32 ToggleSubquestMode(u32 mode)
{
    if (IsSubquestMode())
    {
        mode -= SORT_SUBQUEST;
        sStateDataPtr->restoreCursor = TRUE;
    }
    else
    {
        mode += SORT_SUBQUEST;
        sStateDataPtr->restoreCursor = FALSE;
    }

    return mode;
}

static u32 ToggleAlphaMode(u32 mode)
{
    if (IsAlphaMode())
    {
        mode -= SORT_DEFAULT_AZ;
    }
    else
    {
        mode += SORT_DEFAULT_AZ;
    }

    return mode;
}

static u32 IncrementMode(u32 mode)
{
    if (mode % 10 == SORT_DONE)
    {
        mode -= SORT_DONE;
    }
    else
    {
        mode++;
    }

    return mode;
}

static bool32 IsSubquestMode(void)
{
    if (sStateDataPtr->filterMode > SORT_DONE_AZ)
    {
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

static bool32 IsNotFilteredMode(void)
{
    u32 mode = sStateDataPtr->filterMode % 10;

    if (mode == FLAG_GET_UNLOCKED)
    {
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

static bool32 IsAlphaMode(void)
{
    if (sStateDataPtr->filterMode < SORT_SUBQUEST
     && sStateDataPtr->filterMode > SORT_DONE)
    {
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

static void BuildMenuTemplate(void)
{
    u32 lastRow = GetModeAndGenerateList();

    AssignCancelNameAndId(lastRow);

    gMultiuseListMenuTemplate.totalItems = CountNumberListRows();
    gMultiuseListMenuTemplate.items = sListMenuItems;
    gMultiuseListMenuTemplate.windowId = 0;
    gMultiuseListMenuTemplate.header_X = 0;
    gMultiuseListMenuTemplate.cursor_X = 15;
    gMultiuseListMenuTemplate.item_X = 23;
    gMultiuseListMenuTemplate.lettersSpacing = 1;
    gMultiuseListMenuTemplate.itemVerticalPadding = 2;
    gMultiuseListMenuTemplate.upText_Y = 2;
    gMultiuseListMenuTemplate.maxShowed = sStateDataPtr->maxShowed;
    gMultiuseListMenuTemplate.fontId = 2;
    gMultiuseListMenuTemplate.cursorPal = 2;
    gMultiuseListMenuTemplate.fillValue = 0;
    gMultiuseListMenuTemplate.cursorShadowPal = 0;
    gMultiuseListMenuTemplate.moveCursorFunc = MoveCursorFunc;
    gMultiuseListMenuTemplate.itemPrintFunc = GenerateStateAndPrint;
    gMultiuseListMenuTemplate.scrollMultiple = LIST_MULTIPLE_SCROLL_DPAD;
    gMultiuseListMenuTemplate.cursorKind = 0;
}

static u32 GetModeAndGenerateList(void)
{
    if (IsSubquestMode())
    {
        return GenerateSubquestList();
    }
    else
    {
        return GenerateList(!IsNotFilteredMode());
    }
}

static u32 CountNumberListRows(void)
{
    u32 mode = sStateDataPtr->filterMode % 10;

    if (IsSubquestMode())
    {
        return gMainQuests[sStateDataPtr->parentId].numSubquests + 1;
    }

    switch (mode)
    {
    case SORT_DEFAULT:
        return QUEST_COUNT + 1;
    case SORT_INACTIVE:
        return CountInactiveQuests() + 1;
    case SORT_ACTIVE:
        return CountActiveQuests() + 1;
    case SORT_REWARD:
        return CountRewardQuests() + 1;
    case SORT_DONE:
        return CountCompletedQuests() + 1;
    }

    return 1;
}

static u8 *DefineQuestOrder(void)
{
    static u8 sortedList[QUEST_COUNT];

    for (u32 i = 0; i < QUEST_COUNT; i++)
    {
        sortedList[i] = i;
    }

    if (IsAlphaMode())
    {
        for (u32 i = 0; i < QUEST_COUNT; i++)
        {
            for (u32 j = i + 1; j < QUEST_COUNT; j++)
            {
                if (StringCompare(gMainQuests[sortedList[i]].name, gMainQuests[sortedList[j]].name) > 0)
                {
                    u32 temp = sortedList[i];
                    sortedList[i] = sortedList[j];
                    sortedList[j] = temp;
                }
            }
        }
    }

    return sortedList;
}

static u32 GenerateSubquestList(void)
{
    u32 parentId = sStateDataPtr->parentId;
    u32 lastRow = 0, childId = 0;

    for (u32 numRow = 0; numRow < gMainQuests[parentId].numSubquests; numRow++)
    {
        PrependQuestNumber(childId);
        PopulateSubquestName(parentId, childId);
        PopulateListRowNameAndId(numRow, childId);

        childId++;
        lastRow = numRow + 1;
    }
    return lastRow;
}

static u32 GenerateList(bool32 isFiltered)
{
    u32 mode = sStateDataPtr->filterMode % 10;
    u32 numRow = 0, offset = 0;

    u8 *sortedQuestList = DefineQuestOrder();

    for (u32 i = 0; i < QUEST_COUNT; i++)
    {
        u32 questId = *(sortedQuestList + i);

        if (isFiltered && !QuestMenu_GetSetQuestState(questId, mode))
        {
            continue;
        }

        PopulateEmptyRow(questId);

        u32 newRow;

        if (IsQuestFavoriteState(questId))
        {
            SetFavoriteQuest(questId);
            newRow = numRow;
            numRow++;
        }
        else
        {
            newRow = CountFavoriteQuests() + offset;
            offset++;
        }

        PopulateQuestName(questId);
        PopulateListRowNameAndId(newRow, questId);
    }
    return numRow + offset;
}

static void AssignCancelNameAndId(u32 numRow)
{
    if (IsSubquestMode())
    {
        sListMenuItems[numRow].name = sText_Back;
    }
    else
    {
        sListMenuItems[numRow].name = sText_Close;
    }

    sListMenuItems[numRow].id = LIST_CANCEL;
}

static u32 QuestMenu_GetSetSubquestState(u32 parentId, u32 childId, u32 caseId)
{
    u32 uniqueId = gMainQuests[parentId].subquests[childId].id;
    u32 index = uniqueId / 8; // 8 bits per byte
    u32 bit = uniqueId % 8;
    u32 mask = 1 << bit;

    switch (caseId)
    {
    case FLAG_GET_COMPLETED:
        return gSaveBlock2Ptr->subQuestData[index] & mask;
    case FLAG_SET_COMPLETED:
        gSaveBlock2Ptr->subQuestData[index] |= mask;
        return 1;
    case FLAG_SET_INACTIVE:
        gSaveBlock2Ptr->subQuestData[index] &= ~mask;
        return 1;
    }

    return -1;
}

static u32 QuestMenu_GetSetQuestState(u32 quest, u32 caseId)
{
    u32 index = quest * 5 / 8;
    u32 bit = quest * 5 % 8;
    u32 mask = 0, index2 = 0, bit2 = 0, index3 = 0, bit3 = 0, mask2 = 0, mask3 = 0;

    /*
    * 0 : locked
    * 1 : actived
    * 2 : rewarded
    * 3 : completed
    * 4 : favorited
    */

    switch (caseId)
    {
    case FLAG_GET_UNLOCKED:
    case FLAG_SET_UNLOCKED:
        break;
    case FLAG_GET_INACTIVE:
    case FLAG_SET_INACTIVE:
    case FLAG_GET_ACTIVE:
    case FLAG_SET_ACTIVE:
    case FLAG_REMOVE_ACTIVE:
        bit += 1;
        break;
    case FLAG_GET_REWARD:
    case FLAG_SET_REWARD:
    case FLAG_REMOVE_REWARD:
        bit += 2;
        break;
    case FLAG_GET_COMPLETED:
    case FLAG_SET_COMPLETED:
        bit += 3;
        break;
    case FLAG_GET_FAVORITE:
    case FLAG_SET_FAVORITE:
    case FLAG_REMOVE_FAVORITE:
        bit += 4;
        break;
    }
    if (bit >= 8)
    {
        index += 1;
        bit %= 8;
    }
    mask = 1 << bit;

    switch (caseId)
    {
    case FLAG_GET_UNLOCKED:
        return gSaveBlock2Ptr->mainQuestData[index] & mask;
    case FLAG_SET_UNLOCKED:
        gSaveBlock2Ptr->mainQuestData[index] |= mask;
        return 1;
    case FLAG_GET_INACTIVE:
    case FLAG_SET_INACTIVE:
        bit2 = bit + 1;
        bit3 = bit + 2;
        index2 = index;
        index3 = index;

        if (bit2 >= 8)
        {
            index2 += 1;
            bit2 %= 8;
        }

        if (bit3 >= 8)
        {
            index3 += 1;
            bit3 %= 8;
        }

        mask2 = 1 << bit2;
        mask3 = 1 << bit3;

        if (caseId == FLAG_SET_INACTIVE)
        {
            gSaveBlock2Ptr->mainQuestData[index] &= ~mask;
            gSaveBlock2Ptr->mainQuestData[index2] &= ~mask2;
            gSaveBlock2Ptr->mainQuestData[index3] &= ~mask3;
            return 1;
        }

        return !(gSaveBlock2Ptr->mainQuestData[index] & mask) &&
               !(gSaveBlock2Ptr->mainQuestData[index2] & mask2) &&
               !(gSaveBlock2Ptr->mainQuestData[index3] & mask3);
    case FLAG_GET_ACTIVE:
        return gSaveBlock2Ptr->mainQuestData[index] & mask;
    case FLAG_SET_ACTIVE:
        gSaveBlock2Ptr->mainQuestData[index] |= mask;
        return 1;
    case FLAG_REMOVE_ACTIVE:
        gSaveBlock2Ptr->mainQuestData[index] &= ~mask;
        return 1;
    case FLAG_GET_REWARD:
        return gSaveBlock2Ptr->mainQuestData[index] & mask;
    case FLAG_SET_REWARD:
        gSaveBlock2Ptr->mainQuestData[index] |= mask;
        return 1;
    case FLAG_REMOVE_REWARD:
        gSaveBlock2Ptr->mainQuestData[index] &= ~mask;
        return 1;
    case FLAG_GET_COMPLETED:
        return gSaveBlock2Ptr->mainQuestData[index] & mask;
    case FLAG_SET_COMPLETED:
        gSaveBlock2Ptr->mainQuestData[index] |= mask;
        return 1;
    case FLAG_GET_FAVORITE:
        return gSaveBlock2Ptr->mainQuestData[index] & mask;
    case FLAG_SET_FAVORITE:
        gSaveBlock2Ptr->mainQuestData[index] |= mask;
        return 1;
    case FLAG_REMOVE_FAVORITE:
        gSaveBlock2Ptr->mainQuestData[index] &= ~mask;
        return 1;
    }
    return -1; // failure
}

static u32 CountUnlockedQuests(void)
{
    u32 q = 0;

    for (u32 i = 0; i < QUEST_COUNT; i++)
    {
        if (IsQuestUnlocked(i))
        {
            q++;
        }
    }
    return q;
}

static u32 CountInactiveQuests(void)
{
    u32 q = 0;

    for (u32 i = 0; i < QUEST_COUNT; i++)
    {
        if (IsQuestInactiveState(i))
        {
            q++;
        }
    }
    return q;
}

static u32 CountActiveQuests(void)
{
    u32 q = 0;

    for (u32 i = 0; i < QUEST_COUNT; i++)
    {
        if (IsQuestActiveState(i))
        {
            q++;
        }
    }
    return q;
}

static u32 CountRewardQuests(void)
{
    u32 q = 0;

    for (u32 i = 0; i < QUEST_COUNT; i++)
    {
        if (IsQuestRewardState(i))
        {
            q++;
        }
    }
    return q;
}

static u32 CountCompletedQuests(void)
{
    u32 q = 0;

    if (IsSubquestMode())
    {
        u32 parentId = sStateDataPtr->parentId;
        for (u32 i = 0; i < gMainQuests[parentId].numSubquests; i++)
        {
            if (IsSubquestCompletedState(parentId, i))
            {
                q++;
            }
        }
    }
    else
    {
        for (u32 i = 0; i < QUEST_COUNT; i++)
        {
            if (IsQuestCompletedState(i))
            {
                q++;
            }
        }
    }

    return q;
}

static u32 CountFavoriteQuests(void)
{
    u32 q = 0, x = 0;

    for (u32 i = 0; i < QUEST_COUNT; i++)
    {
        u32 mode = sStateDataPtr->filterMode % 10;

        if (IsQuestFavoriteState(i))
        {
            if (QuestMenu_GetSetQuestState(i, mode))
            {
                x++;
            }
            q++;
        }
    }

    if (IsNotFilteredMode())
    {
        return q;
    }
    else
    {
        return x;
    }

}

static void PopulateEmptyRow(u32 questId)
{
    sQuestNamePointer = StringCopy(sQuestNameArray[questId], sText_Empty);
}

static void PrependQuestNumber(u32 questId)
{
    sQuestNamePointer = ConvertIntToDecimalStringN(sQuestNameArray[questId], questId + 1, STR_CONV_MODE_LEFT_ALIGN, 2);
    sQuestNamePointer = StringAppend(sQuestNamePointer, sText_DotSpace);
}

static void SetFavoriteQuest(u32 questId)
{
    sQuestNamePointer = StringAppend(sQuestNameArray[questId], sText_ColorGreen);
}

static void PopulateQuestName(u32 questId)
{
    if (IsQuestUnlocked(questId))
    {
        sQuestNamePointer = StringAppend(sQuestNameArray[questId], gMainQuests[questId].name);
        AddSubQuestButton(questId);
    }
    else
    {
        StringAppend(sQuestNameArray[questId], sText_Unk);
    }
}

static void PopulateSubquestName(u32 parentId, u32 childId)
{
    if (IsSubquestCompletedState(parentId, childId))
    {
        sQuestNamePointer = StringAppend(sQuestNamePointer, gMainQuests[parentId].subquests[childId].name);
    }
    else
    {
        sQuestNamePointer = StringAppend(sQuestNamePointer, sText_Unk);
    }
}

static void PopulateListRowNameAndId(u32 row, u32 questId)
{
    sListMenuItems[row].name = sQuestNameArray[questId];
    sListMenuItems[row].id = questId;
}

static bool32 DoesQuestHaveChildrenAndNotInactive(u32 questId)
{
    if (gMainQuests[questId].numSubquests != 0
     && IsQuestUnlocked(questId) && !IsQuestInactiveState(questId))
    {
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

static void AddSubQuestButton(u32 questId)
{
    if (DoesQuestHaveChildrenAndNotInactive(questId))
    {
        sQuestNamePointer = StringAppend(sQuestNameArray[questId], sText_SubQuestButton);
    }
}

static void QuestMenu_AddTextPrinterParameterized(u8 windowId, u8 fontId, const u8 *str, u8 x, u8 y, u8 letterSpacing, u8 lineSpacing, u8 speed, u8 colorIdx)
{
    AddTextPrinterParameterized4(windowId, fontId, x, y, letterSpacing, lineSpacing, sQuestMenuWindowFontColors[colorIdx], speed, str);
}

static void MoveCursorFunc(s32 questId, bool8 onInit, struct ListMenu *list)
{
    PlayCursorSound(onInit);

    if (sStateDataPtr->moveModeOrigPos == 0xFF)
    {
        QuestMenu_DestroySprite(sStateDataPtr->spriteIconSlot ^ 1);
        sStateDataPtr->spriteIconSlot ^= 1;

        if (questId == LIST_CANCEL)
        {
            PrintDetailsForCancel();
        }
        else
        {
            GenerateAndPrintQuestDetails(questId);
            DetermineSpriteType(questId);
        }
    }
}

static void PlayCursorSound(bool32 firstRun)
{
    if (!firstRun)
        PlaySE(SE_RG_BAG_CURSOR);
}

static void PrintDetailsForCancel(void)
{
    FillWindowPixelBuffer(1, 0);

    QuestMenu_AddTextPrinterParameterized(1, 2, sText_Empty, 2, 3, 2, 0, 0, 0);
    QuestMenu_AddTextPrinterParameterized(1, 2, sText_Empty, 40, 19, 5, 0, 0, 0);

    QuestMenu_CreateSprite(-1, sStateDataPtr->spriteIconSlot, ITEM);
}

static void GenerateAndPrintQuestDetails(u32 questId)
{
    GenerateQuestLocation(questId);
    PrintQuestLocation(questId);
    GenerateQuestFlavorText(questId);
    PrintQuestFlavorText(questId);
}

static void GenerateQuestLocation(u32 questId)
{
    if (!IsSubquestMode())
    {
        GetMapNameHandleAquaHideout(gStringVar2, gMainQuests[questId].mapSecId);
    }
    else
    {
        GetMapNameHandleAquaHideout(gStringVar2, gMainQuests[sStateDataPtr->parentId].subquests[questId].mapSecId);
    }

    StringExpandPlaceholders(gStringVar4, sText_ShowLocation);
}

static void PrintQuestLocation(u32 questId)
{
    FillWindowPixelBuffer(1, 0);
    QuestMenu_AddTextPrinterParameterized(1, 2, gStringVar4, 2, 3, 2, 0, 0, 4);
}

static void GenerateQuestFlavorText(u32 questId)
{
    if (!IsSubquestMode())
    {
        if (IsQuestInactiveState(questId) == TRUE)
        {
            StringCopy(gStringVar1, sText_StartForMore);
        }
        if (IsQuestActiveState(questId) == TRUE)
        {
            UpdateQuestFlavorText(questId);
        }
        if (IsQuestRewardState(questId) == TRUE)
        {
            StringCopy(gStringVar1, sText_ReturnRecieveReward);
        }
        if (IsQuestCompletedState(questId) == TRUE)
        {
            StringCopy(gStringVar1, gMainQuests[questId].donedesc);
        }
    }
    else
    {
        u32 parentId = sStateDataPtr->parentId;
        if (IsSubquestCompletedState(parentId, questId) == TRUE)
        {
            StringCopy(gStringVar1, gMainQuests[parentId].subquests[questId].desc);
        }
        else
        {
            StringCopy(gStringVar1, sText_Empty);
        }
    }

    StringExpandPlaceholders(gStringVar3, gStringVar1);
}

static void UpdateQuestFlavorText(u32 questId)
{
    StringCopy(gStringVar1, gMainQuests[questId].desc);
}

static void PrintQuestFlavorText(u32 questId)
{
    QuestMenu_AddTextPrinterParameterized(1, 2, gStringVar3, 40, 19, 5, 0, 0, 4);
}

void SetQuestUnlocked(u32 questId)
{
    if (!IsQuestUnlocked(questId))
        QuestMenu_GetSetQuestState(questId, FLAG_SET_UNLOCKED);
}

void SetQuestActiveState(u32 questId)
{
    if (!IsQuestActiveState(questId))
        QuestMenu_GetSetQuestState(questId, FLAG_SET_ACTIVE);
}

void SetQuestInactiveState(u32 questId)
{
    if (!IsQuestInactiveState(questId))
        QuestMenu_GetSetQuestState(questId, FLAG_SET_INACTIVE);
}

void SetQuestRewardState(u32 questId)
{
    if (!IsQuestRewardState(questId))
        QuestMenu_GetSetQuestState(questId, FLAG_SET_REWARD);
}

void SetQuestCompletedState(u32 questId)
{
    if (!IsQuestCompletedState(questId))
        QuestMenu_GetSetQuestState(questId, FLAG_SET_COMPLETED);
}

void SetQuestFavoriteState(u32 questId)
{
    if (!IsQuestFavoriteState(questId))
        QuestMenu_GetSetQuestState(questId, FLAG_SET_FAVORITE);
}

void SetSubquestCompletedState(u32 parentId, u32 childId)
{
    if (!IsSubquestCompletedState(parentId, childId))
        QuestMenu_GetSetSubquestState(parentId, childId, FLAG_SET_COMPLETED);

    if (AreAllSubquestsComplete(parentId))
        SetQuestRewardState(parentId);
}

void SetSubquestInactiveState(u32 parentId, u32 childId)
{
    if (IsSubquestCompletedState(parentId, childId))
        QuestMenu_GetSetSubquestState(parentId, childId, FLAG_SET_INACTIVE);

    if (IsQuestRewardState(parentId))
        RemoveQuestRewardState(parentId);
}

bool32 IsQuestUnlocked(u32 questId)
{
    return (QuestMenu_GetSetQuestState(questId, FLAG_GET_UNLOCKED) > 0);
}

bool32 IsQuestActiveState(u32 questId)
{
    return (QuestMenu_GetSetQuestState(questId, FLAG_GET_ACTIVE) > 0);
}

bool32 IsQuestInactiveState(u32 questId)
{
    return (QuestMenu_GetSetQuestState(questId, FLAG_GET_INACTIVE) > 0);
}

bool32 IsQuestRewardState(u32 questId)
{
    return (QuestMenu_GetSetQuestState(questId, FLAG_GET_REWARD) > 0);
}

bool32 IsQuestCompletedState(u32 questId)
{
    return (QuestMenu_GetSetQuestState(questId, FLAG_GET_COMPLETED) > 0);
}

bool32 IsQuestFavoriteState(u32 questId)
{
    return (QuestMenu_GetSetQuestState(questId, FLAG_GET_FAVORITE) > 0);
}

bool32 IsSubquestCompletedState(u32 parentId, u32 childId)
{
    return (QuestMenu_GetSetSubquestState(parentId, childId, FLAG_GET_COMPLETED) > 0);
}

void RemoveQuestActiveState(u32 questId)
{
    if (IsQuestActiveState(questId))
        QuestMenu_GetSetQuestState(questId, FLAG_REMOVE_ACTIVE);
}

void RemoveQuestRewardState(u32 questId)
{
    if (IsQuestRewardState(questId))
        QuestMenu_GetSetQuestState(questId, FLAG_REMOVE_REWARD);
}

void RemoveQuestFavoriteState(u32 questId)
{
    if (IsQuestFavoriteState(questId))
        QuestMenu_GetSetQuestState(questId, FLAG_REMOVE_FAVORITE);
}

u32 CountCompletedSubquests(u32 questId)
{
    u32 n = gMainQuests[questId].numSubquests;

    if (n == 0) // No subquests
        return NO_SUBQUESTS;

    u32 count = 0;

    for (u32 i = 0; i < n; i++)
    {
        if (IsSubquestCompletedState(questId, i))
            count++;
    }

    return count;
}

bool32 AreAllSubquestsComplete(u32 questId)
{
    u32 n = gMainQuests[questId].numSubquests;

    if (n == 0
     && (IsQuestCompletedState(questId) || IsQuestRewardState(questId)))
        return TRUE;

    if (n == CountCompletedSubquests(questId))
        return TRUE;

    return FALSE;
}

static void DetermineSpriteType(u32 questId)
{
    u32 spriteId;
    u32 spriteType;

    if (!IsSubquestMode())
    {
        spriteId = gMainQuests[questId].sprite;
        spriteType = gMainQuests[questId].spritetype;

        QuestMenu_CreateSprite(spriteId, sStateDataPtr->spriteIconSlot, spriteType);
    }
    else if (IsSubquestCompletedState(sStateDataPtr->parentId, questId) == TRUE)
    {
        spriteId = gMainQuests[sStateDataPtr->parentId].subquests[questId].sprite;
        spriteType = gMainQuests[sStateDataPtr->parentId].subquests[questId].spritetype;

        QuestMenu_CreateSprite(spriteId, sStateDataPtr->spriteIconSlot, spriteType);
    }
    else
    {
        QuestMenu_CreateSprite(ITEM_NONE, sStateDataPtr->spriteIconSlot, ITEM);
    }
    QuestMenu_DestroySprite(sStateDataPtr->spriteIconSlot ^ 1);
    sStateDataPtr->spriteIconSlot ^= 1;
}

static void QuestMenu_CreateSprite(u32 questId, u32 idx, u32 spriteType)
{
    u8 *ptr = &sItemMenuIconSpriteIds[10];
    u32 spriteId = 0xFF;

    if (ptr[idx] == 0xFF)
    {
        FreeSpriteTilesByTag(102 + idx);
        FreeSpritePaletteByTag(102 + idx);

        switch (spriteType)
        {
        case OBJECT:
            spriteId = CreateObjectGraphicsSprite(questId, SpriteCallbackDummy, 20, 132, 0);
            break;
        case ITEM:
            spriteId = AddItemIconSprite(102 + idx, 102 + idx, questId);
            break;
        case PKMN:
            LoadMonIconPalettes();
            spriteId = CreateMonIcon(questId, SpriteCallbackDummy, 20, 132, 0, 1);
            break;
        default:
            break;
        }

        if (spriteId != SPRITE_NONE)
            gSprites[spriteId].oam.objMode = ST_OAM_OBJ_BLEND;

        if (spriteId != MAX_SPRITES)
        {
            ptr[idx] = spriteId;

            if (spriteType == ITEM)
            {
                gSprites[spriteId].x2 = 24;
                gSprites[spriteId].y2 = 140;
            }
        }
    }
}

static void ResetSpriteState(void)
{
    for (u32 i = 0; i < NELEMS(sItemMenuIconSpriteIds); i++)
    {
        sItemMenuIconSpriteIds[i] = 0xFF;
    }
}

static void QuestMenu_DestroySprite(u32 idx)
{
    u8 *ptr = &sItemMenuIconSpriteIds[10];

    if (ptr[idx] != 0xFF)
    {
        u32 palTag = GetSpritePaletteTagByPaletteNum(gSprites[ptr[idx]].oam.paletteNum);
        DestroySprite(&gSprites[ptr[idx]]);
        ptr[idx] = 0xFF;

        if (sStateDataPtr->oldPaletteTag != palTag)
        {
            if (sStateDataPtr->oldPaletteTag != 0)
            {
                FreeSpriteTilesByTag(sStateDataPtr->oldPaletteTag);
                sStateDataPtr->oldPaletteTag = palTag;
            }
        }
    }
}

static void GenerateStateAndPrint(u8 windowId, u32 questId, u8 y)
{
    u32 colorIndex;

    if (questId != LIST_CANCEL)
    {
        if (IsSubquestMode())
        {
            colorIndex = GenerateSubquestState(questId);
        }
        else
        {
            colorIndex = GenerateQuestState(questId);
        }

        PrintQuestState(windowId, y, colorIndex);
    }
}

static u32 GenerateSubquestState(u32 questId)
{
    u32 parentId = sStateDataPtr->parentId;

    if (IsSubquestCompletedState(parentId, questId))
    {
        StringCopy(gStringVar4, gMainQuests[parentId].subquests[questId].type);
    }
    else
    {
        StringCopy(gStringVar4, sText_Empty);
    }

    return 2;
}

static u32 GenerateQuestState(u32 questId)
{
    if (IsQuestCompletedState(questId))
    {
        StringCopy(gStringVar4, sText_Complete);
        return 2;
    }
    if (IsQuestRewardState(questId))
    {
        StringCopy(gStringVar4, sText_Reward);
        return 1;
    }
    if (IsQuestActiveState(questId))
    {
        StringCopy(gStringVar4, sText_Active);
        return 3;
    }

    StringCopy(gStringVar4, sText_Empty);
    return 0;
}

static void PrintQuestState(u32 windowId, u32 y, u32 colorIndex)
{
    QuestMenu_AddTextPrinterParameterized(windowId, 0, gStringVar4, 200, y, 0, 0, 0xFF, colorIndex);
}

static void GenerateAndPrintHeader(void)
{
    GenerateDenominatorNumQuests();
    GenerateNumeratorNumQuests();
    GenerateMenuContext();

    PrintNumQuests();
    PrintMenuContext();

    if (!IsSubquestMode())
    {
        PrintTypeFilterButton();
    }
}

static void GenerateDenominatorNumQuests(void)
{
    ConvertIntToDecimalStringN(gStringVar2, QUEST_COUNT, STR_CONV_MODE_LEFT_ALIGN, 6);
}

static void GenerateNumeratorNumQuests(void)
{
    u32 mode = sStateDataPtr->filterMode % 10;
    u32 parentId = sStateDataPtr->parentId;

    switch (mode)
    {
    case SORT_DEFAULT:
        ConvertIntToDecimalStringN(gStringVar1, CountUnlockedQuests(), STR_CONV_MODE_LEFT_ALIGN, 6);
        break;
    case SORT_INACTIVE:
        ConvertIntToDecimalStringN(gStringVar1, CountInactiveQuests(), STR_CONV_MODE_LEFT_ALIGN, 6);
        break;
    case SORT_ACTIVE:
        ConvertIntToDecimalStringN(gStringVar1, CountActiveQuests(), STR_CONV_MODE_LEFT_ALIGN, 6);
        break;
    case SORT_REWARD:
        ConvertIntToDecimalStringN(gStringVar1, CountRewardQuests(), STR_CONV_MODE_LEFT_ALIGN, 6);
        break;
    case SORT_DONE:
        ConvertIntToDecimalStringN(gStringVar1, CountCompletedQuests(), STR_CONV_MODE_LEFT_ALIGN, 6);
        break;
    }

    if (IsSubquestMode())
    {
        ConvertIntToDecimalStringN(gStringVar2, gMainQuests[parentId].numSubquests, STR_CONV_MODE_LEFT_ALIGN, 6);
        ConvertIntToDecimalStringN(gStringVar1, CountCompletedQuests(), STR_CONV_MODE_LEFT_ALIGN, 6);
    }
}

static void GenerateMenuContext(void)
{
    u32 mode = sStateDataPtr->filterMode % 10;
    u32 parentId = sStateDataPtr->parentId;

    switch (mode)
    {
    case SORT_DEFAULT:
        sQuestNamePointer = StringCopy(sQuestNameArray[QUEST_ARRAY_COUNT], sText_AllHeader);
        break;
    case SORT_INACTIVE:
        sQuestNamePointer = StringCopy(sQuestNameArray[QUEST_ARRAY_COUNT], sText_InactiveHeader);
        break;
    case SORT_ACTIVE:
        sQuestNamePointer = StringCopy(sQuestNameArray[QUEST_ARRAY_COUNT], sText_ActiveHeader);
        break;
    case SORT_REWARD:
        sQuestNamePointer = StringCopy(sQuestNameArray[QUEST_ARRAY_COUNT], sText_RewardHeader);
        break;
    case SORT_DONE:
        sQuestNamePointer = StringCopy(sQuestNameArray[QUEST_ARRAY_COUNT], sText_CompletedHeader);
        break;
    }

    if (IsAlphaMode())
    {
        sQuestNamePointer = StringAppend(sQuestNameArray[QUEST_ARRAY_COUNT], sText_AZ);
    }
    if (IsSubquestMode())
    {
        sQuestNamePointer = StringCopy(sQuestNameArray[QUEST_ARRAY_COUNT], gMainQuests[parentId].name);

    }
}

static void PrintNumQuests(void)
{
    StringExpandPlaceholders(gStringVar4, sText_QuestNumberDisplay);
    QuestMenu_AddTextPrinterParameterized(2, 0, gStringVar4, 167, 2, 0, 1, 0, 0);
}

static void PrintMenuContext(void)
{
    QuestMenu_AddTextPrinterParameterized(2, 0, sQuestNameArray[QUEST_ARRAY_COUNT], 10, 2, 0, 1, 0, 0);
}

static void PrintTypeFilterButton(void)
{
    QuestMenu_AddTextPrinterParameterized(2, 0, sText_Type, 196, 2, 0, 1, 0, 0);

}

static void Task_Main(u8 taskId)
{
    s16 *data = gTasks[taskId].data;
    s32 input = ListMenu_ProcessInput(data[0]);

    if (!gPaletteFade.active)
    {
        ListMenuGetScrollAndRow(data[0], &sListMenuState.scroll, &sListMenuState.row);

        switch (input)
        {
        case LIST_NOTHING_CHOSEN:
            if (JOY_NEW(R_BUTTON))
            {
                ChangeModeAndCleanUp(taskId);
            }
            if (JOY_NEW(START_BUTTON))
            {
                ToggleAlphaModeAndCleanUp(taskId);
            }
            if (JOY_NEW(SELECT_BUTTON))
            {
                u32 questId = sListMenuItems[GetCursorPosition()].id;
                ToggleFavoriteAndCleanUp(taskId, questId);
            }
            break;

        case LIST_CANCEL:
            if (IsSubquestMode())
            {
                ReturnFromSubquestAndCleanUp(taskId);
            }
            else
            {
                TurnOffQuestMenu(taskId);
            }
            break;

        default:
            if (!IsSubquestMode())
            {
                EnterSubquestModeAndCleanUp(taskId, data, input);
            }
            break;
        }
    }
}

static void ManageFavorites(u32 questId)
{
    if (IsQuestFavoriteState(questId))
    {
        QuestMenu_GetSetQuestState(questId, FLAG_REMOVE_FAVORITE);
    }
    else
    {
        QuestMenu_GetSetQuestState(questId, FLAG_SET_FAVORITE);
    }
}

static void Task_QuestMenuCleanUp(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    QuestMenu_RemoveScrollIndicatorArrowPair();
    DestroyListMenuTask(data[0], &sListMenuState.scroll, &sListMenuState.row);
    ClearStdWindowAndFrameToTransparent(2, FALSE);

    InitItems();
    GenerateAndPrintHeader();
    AllocateResourcesForListMenu();
    BuildMenuTemplate();
    PlaceTopMenuScrollIndicatorArrows();

    if (sStateDataPtr->restoreCursor == TRUE)
    {
        RestoreSavedScrollAndRow(data);
    }
    else
    {
        ResetCursorToTop(data);
    }

}

static void RestoreSavedScrollAndRow(s16 *data)
{
    data[0] = ListMenuInit(&gMultiuseListMenuTemplate, sListMenuState.storedScrollOffset, sListMenuState.storedRowPosition);
}

static void ResetCursorToTop(s16 *data)
{
    sListMenuState.row = 0;
    sListMenuState.scroll = 0;
    data[0] = ListMenuInit(&gMultiuseListMenuTemplate, sListMenuState.scroll, sListMenuState.row);
}

static void QuestMenu_RemoveScrollIndicatorArrowPair(void)
{
    if (sStateDataPtr->scrollIndicatorArrowPairId != 0xFF)
    {
        RemoveScrollIndicatorArrowPair(sStateDataPtr->scrollIndicatorArrowPairId);
        sStateDataPtr->scrollIndicatorArrowPairId = 0xFF;
    }
}

static void EnterSubquestModeAndCleanUp(u8 taskId, s16 *data, u32 questId)
{
    if (DoesQuestHaveChildrenAndNotInactive(questId))
    {
        PrepareFadeOut(taskId);

        PlaySE(SE_SELECT);
        sStateDataPtr->parentId = questId;
        sStateDataPtr->filterMode = ManageMode(SUB);
        SaveScrollAndRow(data);
        gTasks[taskId].func = Task_FadeOut;
    }
}

static void ChangeModeAndCleanUp(u8 taskId)
{
    if (!IsSubquestMode())
    {
        PlaySE(SE_SELECT);
        sStateDataPtr->filterMode = ManageMode(INCREMENT);
        Task_QuestMenuCleanUp(taskId);
    }
}

static void ToggleAlphaModeAndCleanUp(u8 taskId)
{
    if (!IsSubquestMode())
    {
        PlaySE(SE_SELECT);
        sStateDataPtr->filterMode = ManageMode(ALPHA);
        Task_QuestMenuCleanUp(taskId);
    }
}

static void ToggleFavoriteAndCleanUp(u8 taskId, u32 questId)
{
    if (!IsSubquestMode()
     && !CheckSelectedIsCancel(questId))
    {
        PlaySE(SE_SELECT);
        ManageFavorites(questId);
        sStateDataPtr->restoreCursor = FALSE;
        Task_QuestMenuCleanUp(taskId);
    }
}

static bool32 CheckSelectedIsCancel(u32 questId)
{
    if (questId == (0xFF - 1))
    {
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

static void ReturnFromSubquestAndCleanUp(u8 taskId)
{
    PrepareFadeOut(taskId);

    PlaySE(SE_SELECT);
    sStateDataPtr->filterMode = ManageMode(SUB);
    gTasks[taskId].func = Task_FadeOut;
}

static void SetGpuRegBaseForFade(void)
{
    // Sets the GPU registers to prepare for a hardware fade
    SetGpuReg(REG_OFFSET_BLDCNT, (BLDCNT_TGT1_OBJ | BLDCNT_TGT1_BG0 | BLDCNT_TGT2_BG1 | BLDCNT_EFFECT_BLEND)); // Blend Sprites and BG0 into BG1
    SetGpuReg(REG_OFFSET_BLDY, 0);
}

#define MAX_FADE_INTENSITY 16
#define MIN_FADE_INTENSITY 0

static void InitFadeVariables(u8 taskId, u32 blendWeight, u32 frameDelay, u32 frameTimerBase, u32 delta)
{
    gTasks[taskId].data[1] = blendWeight;
    gTasks[taskId].data[2] = frameDelay;
    gTasks[taskId].data[3] = gTasks[taskId].data[frameTimerBase];
    gTasks[taskId].data[4] = delta;
}


static void PrepareFadeOut(u8 taskId)
{
    SetGpuRegBaseForFade();
    SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(MAX_FADE_INTENSITY, 0));
    InitFadeVariables(taskId, MAX_FADE_INTENSITY, 0, 2, 2);
}

static bool32 HandleFadeOut(u8 taskId)
{
    if (gTasks[taskId].data[3]-- != 0)
    {
        return FALSE;
    }

    // Set the timer, decrease the fade weight by the delta, increase the delta by the timer
    gTasks[taskId].data[3] = gTasks[taskId].data[2];
    gTasks[taskId].data[1] -= gTasks[taskId].data[4];
    gTasks[taskId].data[2] += gTasks[taskId].data[3];

    // When blend weight runs out, set final blend and quit
    if (gTasks[taskId].data[1] <= 0)
    {
        SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(0, gTasks[taskId].data[1]));
        return TRUE;
    }

    // Set intermediate blend state
    SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(gTasks[taskId].data[1], MAX_FADE_INTENSITY - gTasks[taskId].data[1]));
    return FALSE;
}

static void PrepareFadeIn(u8 taskId)
{
    SetGpuRegBaseForFade();
    SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(0, MAX_FADE_INTENSITY));
    InitFadeVariables(taskId, MIN_FADE_INTENSITY, 0, 1, 2);
}

static bool32 HandleFadeIn(u8 taskId)
{
    // Set the timer, ncrease the fade weight by the delta,
    gTasks[taskId].data[3] = gTasks[taskId].data[2];
    gTasks[taskId].data[1] += gTasks[taskId].data[4];

    // When blend weight reaches max, set final blend and quit
    if (gTasks[taskId].data[1] >= MAX_FADE_INTENSITY)
    {
        SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(MAX_FADE_INTENSITY, MIN_FADE_INTENSITY));
        return TRUE;
    }

    // Set intermediate blend state
    SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(gTasks[taskId].data[1], MAX_FADE_INTENSITY - gTasks[taskId].data[1]));
    return FALSE;
}

static void Task_FadeOut(u8 taskId)
{
    if (HandleFadeOut(taskId))
    {
        PrepareFadeIn(taskId);
        Task_QuestMenuCleanUp(taskId);
        gTasks[taskId].func = Task_FadeIn;
    }
}

static void Task_FadeIn(u8 taskId)
{
    if (HandleFadeIn(taskId))
    {
        gTasks[taskId].func = Task_Main;
    }
}

static void Task_QuestMenuWaitFadeAndBail(u8 taskId)
{
    if (!gPaletteFade.active)
    {
        SetMainCallback2(sListMenuState.savedCallback);
        FreeResources();
        DestroyTask(taskId);
    }
}

static void FadeAndBail(void)
{
    BeginNormalPaletteFade(0xFFFFFFFF, 0, 0, 16, RGB_BLACK);
    CreateTask(Task_QuestMenuWaitFadeAndBail, 0);
    SetVBlankCallback(VBlankCB);
    SetMainCallback2(MainCB);
}

static void FreeResources(void)
{
    int i;

    TRY_FREE_AND_SET_NULL(sStateDataPtr);
    TRY_FREE_AND_SET_NULL(sBg1TilemapBuffer);
    TRY_FREE_AND_SET_NULL(sListMenuItems);

    for (i = QUEST_ARRAY_COUNT; i > -1; i--)
    {
        TRY_FREE_AND_SET_NULL(sQuestNameArray[i]);
    }

    TRY_FREE_AND_SET_NULL(sQuestNameArray);
    FreeAllWindowBuffers();
}

void TurnOffQuestMenu(u8 taskId)
{
    SetInitializedFlag(0);
    gTasks[taskId].func = Task_QuestMenuTurnOff1;
}

static void Task_QuestMenuTurnOff1(u8 taskId)
{
    BeginNormalPaletteFade(0xFFFFFFFF, 0, 0, 16, RGB_BLACK);
    gTasks[taskId].func = Task_QuestMenuTurnOff2;
}

static void Task_QuestMenuTurnOff2(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (!gPaletteFade.active)
    {
        DestroyListMenuTask(data[0], &sListMenuState.scroll, &sListMenuState.row);
        if (sStateDataPtr->savedCallback != NULL)
        {
            SetMainCallback2(sStateDataPtr->savedCallback);
        }
        else
        {
            SetMainCallback2(sListMenuState.savedCallback);
        }

        QuestMenu_RemoveScrollIndicatorArrowPair();
        FreeResources();
        DestroyTask(taskId);
    }
}

void Task_QuestMenu_OpenFromStartMenu(u8 taskId)
{
    s16 *data = gTasks[taskId].data;
    if (!gPaletteFade.active)
    {
        CleanupOverworldWindowsAndTilemaps();
        QuestMenu_Init(tItemPcParam, CB2_ReturnToFieldWithOpenMenu);
        DestroyTask(taskId);
    }
}

u8 *QuestMenu_CopyQuestName(u8 *dst, u32 questId)
{
    return StringCopy(dst, gMainQuests[questId].name);
}

u8 *QuestMenu_CopySubquestName(u8 *dst, u32 parentId, u32 childId)
{
    return StringCopy(dst, gMainQuests[parentId].subquests[childId].name);
}

void QuestMenu_ResetMenuSaveData(void)
{
    memset(&gSaveBlock2Ptr->mainQuestData, 0, sizeof(gSaveBlock2Ptr->mainQuestData));
    memset(&gSaveBlock2Ptr->subQuestData, 0, sizeof(gSaveBlock2Ptr->subQuestData));
}

void Debug_SetAllQuestsUnlocked(void)
{
    for (u32 i = 0; i < QUEST_COUNT; i++)
        SetQuestUnlocked(i);
}

void Debug_SetAllQuestsActiveState(void)
{
    for (u32 i = 0; i < QUEST_COUNT; i++)
    {
        SetQuestUnlocked(i);
        SetQuestActiveState(i);
    }
}

void Debug_SetAllQuestsInactiveState(void)
{
    for (u32 i = 0; i < QUEST_COUNT; i++)
    {
        SetQuestUnlocked(i);
        SetQuestActiveState(i);
        SetQuestInactiveState(i);
    }
}

void Debug_SetAllQuestsRewardState(void)
{
    for (u32 i = 0; i < QUEST_COUNT; i++)
    {
        for (u32 j = 0; j < gMainQuests[i].numSubquests; j++)
            SetSubquestCompletedState(i, j);

        SetQuestUnlocked(i);
        SetQuestActiveState(i);
        SetQuestRewardState(i);
    }
}

void Debug_SetAllQuestsCompletedState(void)
{
    for (u32 i = 0; i < QUEST_COUNT; i++)
    {
        for (u32 j = 0; j < gMainQuests[i].numSubquests; j++)
            SetSubquestCompletedState(i, j);

        SetQuestUnlocked(i);
        SetQuestActiveState(i);
        SetQuestRewardState(i);
        SetQuestCompletedState(i);
    }
}

u32 GetQuestIconForObjectEvent(struct ObjectEvent *objectEvent)
{
    const struct ObjectEventTemplate *obj = GetObjectEventTemplateByLocalIdAndMap(objectEvent->localId, objectEvent->mapNum, objectEvent->mapGroup);

    if (obj->trainerType != TRAINER_TYPE_QUEST_GIVER)
        return QUEST_NO_ICON;

    u32 questId = obj->questId;

    if (questId >= QUEST_COUNT)
        return QUEST_NO_ICON;

    u32 icon = QUEST_OFFER_ICON;

    if (IsQuestCompletedState(questId))
        icon = QUEST_NO_ICON;
    else if (IsQuestRewardState(questId))
        icon = QUEST_REWARD_ICON;
    else if (IsQuestActiveState(questId))
        icon = QUEST_ACTIVE_ICON;

    return icon;
}

void HandleQuestIconForSingleObjectEvent(struct ObjectEvent *objectEvent)
{
    if (objectEvent->movementType == MOVEMENT_TYPE_PLAYER)
        return;

    u32 icon = GetQuestIconForObjectEvent(objectEvent);
    if (icon != QUEST_NO_ICON)
        SpawnQuestIcon(objectEvent, icon);
}

void RefreshQuestIcons(void)
{
    for (u32 i = 0; i < OBJECT_EVENTS_COUNT; i++)
    {
        if (gObjectEvents[i].active)
            HandleQuestIconForSingleObjectEvent(&gObjectEvents[i]);
    }
}
