#pragma once

#include "shl/memzone.h"
#include "shl/list.h"
#include "shl/set.h"
#include "shl/map.h"

#include "war_common.h"
#include "war.h"
#include "war_animations.h"
#include "war_audio.h"
#include "war_font.h"
#include "war_state_machine.h"
#include "war_units.h"
#include "war_resources.h"
#ifdef WAR_FRANK
#include "war_order_adapter_frank.h"
#endif

#define isEntityOfType(entity, entityType) ((entity)->type == (entityType))

struct _WarRoadPiece
{
    WarRoadPieceType type;
    s32 tilex, tiley;
    u8 player;
};

struct _WarWallPiece
{
    WarWallPieceType type;
    s32 hp;
    s32 maxhp;
    s32 tilex, tiley;
    u8 player;
#ifdef WAR_FRANK
    bool frankLaid;   // in the terrain words (port/war_move_frank.inc)
#endif
};

struct _WarRuinPiece
{
    WarRuinPieceType type;
    s32 tilex, tiley;
};

struct _WarTree
{
    WarTreeTileType type;
    s32 tilex, tiley;
    s32 amount;
};

#define WarRoadPieceEmpty (WarRoadPiece){0}
#define WarWallPieceEmpty (WarWallPiece){0}
#define WarRuinPieceEmpty (WarRuinPiece){0}
#define WarTreeEmpty (WarTree){0}

#define createRoadPiece(x, y, player) ((WarRoadPiece){0, (x), (y), (u8)(player)})
#define createWallPiece(x, y, player) ((WarWallPiece){0, 0, 0, (x), (y), (u8)(player)})
#define createRuinPiece(x, y) ((WarRuinPiece){0, (x), (y)})
#define createTree(x, y, amount) ((WarTree){0, (x), (y), (amount)})

shlDeclareList(WarRoadPieceList, WarRoadPiece)
shlDeclareList(WarWallPieceList, WarWallPiece)
shlDeclareList(WarRuinPieceList, WarRuinPiece)
shlDeclareList(WarTreeList, WarTree)
shlDeclareList(WarEntityIdList, WarEntityId)
shlDeclareSet(WarEntityIdSet, WarEntityId)
shlDeclareList(WarEntityList, WarEntity*)
shlDeclareMap(WarEntityMap, WarEntityType, WarEntityList*)
shlDeclareMap(WarUnitMap, WarUnitType, WarEntityList*)
shlDeclareMap(WarEntityIdMap, WarEntityId, WarEntity*)

bool we_equalsRoadPiece(const WarRoadPiece r1, const WarRoadPiece r2);
bool we_equalsWallPiece(const WarWallPiece w1, const WarWallPiece w2);
bool we_equalsRuinPiece(const WarRuinPiece r1, const WarRuinPiece r2);
bool we_equalsTree(const WarTree t1, const WarTree t2);
bool we_equalsEntity(const WarEntity* e1, const WarEntity* e2);
bool we_equalsEntityType(const WarEntityType t1, const WarEntityType t2);
bool we_equalsEntityId(const WarEntityId id1, const WarEntityId id2);

u32 we_hashEntityType(const WarEntityType type);
u32 we_hashEntityId(const WarEntityId id);

struct _WarTransformComponent
{
    vec2 position;
    vec2 rotation;
    vec2 scale;
};

#define WAR_TRANSFORM_COMPONENT_INIT_CONST(...) { \
    .position = {0},                               \
    .rotation = {0},                               \
    .scale    = {1, 1},                            \
    __VA_ARGS__                                    \
}
#define WAR_TRANSFORM_COMPONENT_INIT(...) ((WarTransformComponent)WAR_TRANSFORM_COMPONENT_INIT_CONST(__VA_ARGS__))

struct _WarSpriteComponent
{
    s32 resourceIndex;
    s32 frameIndex;
    WarSprite sprite;
};

#define WAR_SPRITE_COMPONENT_INIT_CONST(...) { \
    .resourceIndex = 0,                         \
    .frameIndex    = 0,                         \
    .sprite        = {0},                       \
    __VA_ARGS__                                 \
}
#define WAR_SPRITE_COMPONENT_INIT(...) ((WarSpriteComponent)WAR_SPRITE_COMPONENT_INIT_CONST(__VA_ARGS__))

struct _WarUnitComponent
{
    WarUnitType type;
    WarDirection direction;

    // position in tiles
    s32 tilex, tiley;
    // size in tiles
    s32 sizex, sizey;

    // index of the player this unit belongs to
    u8 player;

    // the units that can carry resources are
    // peasants, peons, goldmines and trees
    WarResourceKind resourceKind;
    s32 amount;

    // indicate if the unit is building something
    bool building;
    f32 buildPercent;

    // hit points, magic and armor
    s32 maxhp;
    s32 hp;
    s32 maxMana;
    s32 mana;
    s32 armor;
    s32 range;
    s32 minDamage;
    s32 rndDamage;
    s32 decay;
    bool invisible;
    bool invulnerable;
    bool hasBeenSeen;

    // index of the array of speeds of the unit
    s32 speed;

    // the current action index and per-unit mutable action states
    WarUnitActionType actionType;
    WarUnitAction actions[WAR_ACTION_TYPE_COUNT];

    // time remainder (in seconds) until mana is affected
    f32 manaTime;
    // time remainder (in seconds) until the unit invisiblity ceases
    f32 invisibilityTime;
    // time remainder (in seconds) until the unit invulnerability ceases
    f32 invulnerabilityTime;

    // game-time of last attack sound played
    f64 lastAttackSoundGameTime;

#ifdef WAR_FRANK
    // frank: the original's walking (port/war_move_frank.inc)
    u8 wmvPath[20];       // the route: directions, 0xFE after its end
    u8 wmvPathIndex;      // its next step (20: none)
    u8 wmvBlocks;         // hold-ups in this order
    u8 wmvDir;            // the step's direction
    bool wmvStepping;     // between tiles
    bool wmvGiveUp;       // the 15th hold-up: stop at the checkpoint
    s16 wmvTileX, wmvTileY;   // the tile it stands on (walks onto)
    u8 frankDelay;        // the original's start delay, 0-7 ticks (0x2E7E4)
    u16 frankOriginalSlot; // stable kernel record + 1; not a dense component index
    u16 frankCorpseSlot; // visual corpse's retained record + 1
    bool frankIdleOn;
    u32 frankScriptTick;  // guards against executing two scripts in one game tick
    s16 frankWorkX, frankWorkY;   // where its work is (the original's +0x3E: the mine's goal tile)
    bool frankReturning;          // the original's +0x49 bit 8: it goes back there
    WarEntityId frankWorkSource;  // the mine or forest there (+0x42)
    bool frankWorkGold;
    bool frankAtkOn;      // its attack script runs (port/war_fight_frank.inc)
    bool frankAtkCheck;    // frank: its attack script reached its checkpoint this tick (the look round)
    bool frankScriptChanged; // an order selected a new script during this unit's turn (0x2ECFC)
    bool frankOrderQueued;   // a pending command awaits the current script's checkpoint
#endif
};

#define WAR_UNIT_COMPONENT_INIT_CONST(...) {                  \
    .type                = 0,                              \
    .direction           = 0,                              \
    .tilex               = 0,                              \
    .tiley               = 0,                              \
    .sizex               = 1,                              \
    .sizey               = 1,                              \
    .player              = 0,                              \
    .resourceKind        = WAR_RESOURCE_NONE,              \
    .amount              = 0,                              \
    .building            = false,                          \
    .buildPercent        = 0,                              \
    .maxhp               = 0,                              \
    .hp                  = 0,                              \
    .maxMana             = 0,                              \
    .mana                = 0,                              \
    .armor               = 0,                              \
    .range               = 0,                              \
    .minDamage           = 0,                              \
    .rndDamage           = 0,                              \
    .decay               = 0,                              \
    .invisible           = false,                          \
    .invulnerable        = false,                          \
    .hasBeenSeen         = false,                          \
    .speed               = 0,                              \
    .actionType          = WAR_ACTION_TYPE_IDLE,           \
    .manaTime            = 0,                              \
    .invisibilityTime    = 0,                              \
    .invulnerabilityTime = 0,                              \
    __VA_ARGS__                                            \
}
#define WAR_UNIT_COMPONENT_INIT(...) ((WarUnitComponent)WAR_UNIT_COMPONENT_INIT_CONST(__VA_ARGS__))

struct _WarAnimationsComponent
{
    WarSpriteAnimationList animations;
};

struct _WarRoadComponent
{
    WarRoadPieceList pieces;
};

struct _WarWallComponent
{
    WarWallPieceList pieces;
};

struct _WarRuinComponent
{
    WarRuinPieceList pieces;
};

struct _WarForestComponent
{
    WarTreeList trees;
};

struct _WarStateMachineComponent
{
    // The state stack (bottom-to-top). stack[depth-1] is the active state.
    WarStateRef stack[WAR_STATE_STACK_DEPTH];
    u8          depth;

    // Deferred transition request (processed in batch at end of frame)
    WarTransitionRequest pending;
    u64 nextTransitionSequence;
};

#define WAR_STATE_MACHINE_COMPONENT_INIT_CONST(...) { \
    .stack        = {0},                              \
    .depth        = 0,                                \
    .pending      = {                                      \
        .stateRef = WAR_STATE_REF_INVALID,                 \
        .cancellationTargetRef = WAR_STATE_REF_INVALID     \
    },                                                     \
    .nextTransitionSequence = 0,                      \
    __VA_ARGS__                                       \
}
#define WAR_STATE_MACHINE_COMPONENT_INIT(...) ((WarStateMachineComponent)WAR_STATE_MACHINE_COMPONENT_INIT_CONST(__VA_ARGS__))

struct _WarUIComponent
{
    String name;
};

struct _WarTextComponent
{
    String text;
    s32 fontIndex;
    f32 fontSize;
    f32 lineHeight;
    WarColor fontColor;
    WarColor highlightColor;
    s32 highlightIndex;
    s32 highlightCount;
    vec2 boundings;
    WarTextAlignment horizontalAlign;
    WarTextAlignment verticalAlign;
    WarTextAlignment lineAlign;
    WarTextWrapping wrapping;
    WarTextTrimming trimming;
    bool multiline;
};

#define WAR_TEXT_COMPONENT_INIT_CONST(...) { \
    .fontIndex       = 0,                                 \
    .fontSize        = 10,                                \
    .lineHeight      = 0,                                 \
    .fontColor       = FONT_NORMAL_COLOR_INIT,            \
    .highlightColor  = FONT_HIGHLIGHT_COLOR_INIT,         \
    .highlightIndex  = NO_HIGHLIGHT,                      \
    .highlightCount  = 0,                                 \
    .boundings       = {0},                               \
    .horizontalAlign = WAR_TEXT_ALIGN_LEFT,               \
    .verticalAlign   = WAR_TEXT_ALIGN_TOP,                \
    .lineAlign       = WAR_TEXT_ALIGN_LEFT,               \
    .wrapping        = WAR_TEXT_WRAP_NONE,                \
    .trimming        = WAR_TEXT_TRIM_NONE,                \
    .multiline       = false,                             \
    __VA_ARGS__                                           \
}
#define WAR_TEXT_COMPONENT_INIT(...) ((WarTextComponent)WAR_TEXT_COMPONENT_INIT_CONST(__VA_ARGS__))

struct _WarRectComponent
{
    vec2 size;
    WarColor color;
};

#define WAR_RECT_COMPONENT_INIT_CONST(...) { \
    .size  = {0},                             \
    .color = {0},                             \
    __VA_ARGS__                               \
}
#define WAR_RECT_COMPONENT_INIT(...) ((WarRectComponent)WAR_RECT_COMPONENT_INIT_CONST(__VA_ARGS__))

struct _WarButtonComponent
{
    bool interactive;
    bool hot;
    bool active;
    WarKeys hotKey;
    s32 highlightIndex;
    s32 highlightCount;
    String tooltip;
    s32 gold;
    s32 wood;
    WarSprite normalSprite;
    WarSprite pressedSprite;
    WarClickHandler clickHandler;
};

#define WAR_BUTTON_COMPONENT_INIT_CONST(...) { \
    .interactive    = true,                    \
    .hot            = false,                   \
    .active         = false,                   \
    .hotKey         = WAR_KEY_NONE,            \
    .highlightIndex = NO_HIGHLIGHT,            \
    .highlightCount = 0,                       \
    .tooltip        = {0},                     \
    .gold           = 0,                       \
    .wood           = 0,                       \
    .normalSprite   = {0},                     \
    .pressedSprite  = {0},                     \
    .clickHandler   = NULL,                    \
    __VA_ARGS__                                \
}
#define WAR_BUTTON_COMPONENT_INIT(...) ((WarButtonComponent)WAR_BUTTON_COMPONENT_INIT_CONST(__VA_ARGS__))

struct _WarCursorComponent
{
    WarCursorType type;
    vec2 hot;
};

#define WAR_CURSOR_COMPONENT_INIT_CONST(...) { \
    .type = WAR_CURSOR_ARROW,                   \
    .hot  = {0},                                \
    __VA_ARGS__                                 \
}
#define WAR_CURSOR_COMPONENT_INIT(...) ((WarCursorComponent)WAR_CURSOR_COMPONENT_INIT_CONST(__VA_ARGS__))

struct _WarProjectileComponent
{
    WarProjectileType type;
    WarEntityId sourceEntityId;
    WarEntityId targetEntityId;
    vec2 origin;
    vec2 target;
    s32 speed;
};

#define WAR_PROJECTILE_COMPONENT_INIT_CONST(...) { \
    .type           = 0,                            \
    .sourceEntityId = 0,                            \
    .targetEntityId = 0,                            \
    .origin         = {0},                          \
    .target         = {0},                          \
    .speed          = 0,                            \
    __VA_ARGS__                                     \
}
#define WAR_PROJECTILE_COMPONENT_INIT(...) ((WarProjectileComponent)WAR_PROJECTILE_COMPONENT_INIT_CONST(__VA_ARGS__))

struct _WarPoisonCloudComponent
{
    vec2 tile;
    f32 time; // time in seconds left of the spell
    f32 damageTime; // time in seconds left to inflict damage
    String animName;
};

#define WAR_POISON_CLOUD_COMPONENT_INIT_CONST(...) { \
    .tile       = {0},                               \
    .time       = 0,                                 \
    .damageTime = 0,                                 \
    .animName   = {0},                               \
    __VA_ARGS__                                      \
}
#define WAR_POISON_CLOUD_COMPONENT_INIT(...) ((WarPoisonCloudComponent)WAR_POISON_CLOUD_COMPONENT_INIT_CONST(__VA_ARGS__))

struct _WarSightComponent
{
    vec2 position;
    f32 time; // time in seconds left of the spell
};

#define WAR_SIGHT_COMPONENT_INIT_CONST(...) { \
    .position = {0},                           \
    .time     = 0,                             \
    __VA_ARGS__                                \
}
#define WAR_SIGHT_COMPONENT_INIT(...) ((WarSightComponent)WAR_SIGHT_COMPONENT_INIT_CONST(__VA_ARGS__))

struct _WarEntity
{
    WarEntityId id;
    u16 type;                             // WarEntityType cast to u16
    u16 components[MAX_COMPONENTS_COUNT]; // INVALID_COMP_INDEX = absent
};
static_assert(sizeof(WarEntity) == 64, "WarEntity must be 64 bytes");

#define DEFINE_COMPONENT_STORAGE(name, type) typedef struct \
{ \
    bool enabled[MAX_ENTITIES_COUNT]; \
    type dense[MAX_ENTITIES_COUNT]; \
    WarEntityId owners[MAX_ENTITIES_COUNT]; \
    s32 count; \
} name

DEFINE_COMPONENT_STORAGE(WarTransformStorage, WarTransformComponent);
DEFINE_COMPONENT_STORAGE(WarSpriteStorage, WarSpriteComponent);
DEFINE_COMPONENT_STORAGE(WarUnitStorage, WarUnitComponent);
DEFINE_COMPONENT_STORAGE(WarAnimationsStorage, WarAnimationsComponent);
DEFINE_COMPONENT_STORAGE(WarRoadStorage, WarRoadComponent);
DEFINE_COMPONENT_STORAGE(WarWallStorage, WarWallComponent);
DEFINE_COMPONENT_STORAGE(WarRuinStorage, WarRuinComponent);
DEFINE_COMPONENT_STORAGE(WarForestStorage, WarForestComponent);
DEFINE_COMPONENT_STORAGE(WarStateMachineStorage, WarStateMachineComponent);
DEFINE_COMPONENT_STORAGE(WarUIStorage, WarUIComponent);
DEFINE_COMPONENT_STORAGE(WarTextStorage, WarTextComponent);
DEFINE_COMPONENT_STORAGE(WarRectStorage, WarRectComponent);
DEFINE_COMPONENT_STORAGE(WarButtonStorage, WarButtonComponent);
DEFINE_COMPONENT_STORAGE(WarAudioStorage, WarAudioComponent);
DEFINE_COMPONENT_STORAGE(WarCursorStorage, WarCursorComponent);
DEFINE_COMPONENT_STORAGE(WarProjectileStorage, WarProjectileComponent);
DEFINE_COMPONENT_STORAGE(WarPoisonCloudStorage, WarPoisonCloudComponent);
DEFINE_COMPONENT_STORAGE(WarSightStorage, WarSightComponent);

// Per-type dense state arrays (Option A restructure). One homogeneous array
// per WarStateType; references between states use WarStateRef (type, idx).
#ifdef WAR_FRANK
#define MAX_STATES_PER_TYPE 256 // frank: one state of a type per unit at most, in practice
#else
#define MAX_STATES_PER_TYPE 512
#endif

struct _WarStateStorage
{
    // --- Dense arrays per type ---
    WarStateIdle      idle[MAX_STATES_PER_TYPE];
    WarStateMove      move[MAX_STATES_PER_TYPE];
    WarStatePatrol    patrol[MAX_STATES_PER_TYPE];
    WarStateFollow    follow[MAX_STATES_PER_TYPE];
    WarStateAttack    attack[MAX_STATES_PER_TYPE];
    WarStateGold      gold[MAX_STATES_PER_TYPE];
    WarStateMining    mining[MAX_STATES_PER_TYPE];
    WarStateWood      wood[MAX_STATES_PER_TYPE];
    WarStateChopping  chopping[MAX_STATES_PER_TYPE];
    WarStateDeliver   deliver[MAX_STATES_PER_TYPE];
    WarStateDeath     death[MAX_STATES_PER_TYPE];
    WarStateCollapse  collapse[MAX_STATES_PER_TYPE];
    WarStateTrain     train[MAX_STATES_PER_TYPE];
    WarStateUpgrade   upgrade[MAX_STATES_PER_TYPE];
    WarStateBuild     build[MAX_STATES_PER_TYPE];
    WarStateRepair    repair[MAX_STATES_PER_TYPE];
    WarStateRepairing repairing[MAX_STATES_PER_TYPE];
    WarStateCast      cast[MAX_STATES_PER_TYPE];
    WarStateWait      wait[MAX_STATES_PER_TYPE];

    // --- Per-type generations, occupancy, and free-lists (LIFO) ---
    u32  generations[WAR_STATE_COUNT][MAX_STATES_PER_TYPE];
    bool occupied[WAR_STATE_COUNT][MAX_STATES_PER_TYPE];
    s32  freeLists[WAR_STATE_COUNT][MAX_STATES_PER_TYPE];
    s32  freeCounts[WAR_STATE_COUNT];
    s32  activeCounts[WAR_STATE_COUNT];
};

#ifdef WAR_FRANK
// frank: a scene's or a map's entity manager (1.2 MB, nearly all of the
// scene or map) is one block, taken when it is entered and given back when
// it is left. A switch creates the next scene or map while the current one
// lives, so with the manager inside them two coexisted, and by the second
// or third switch the heap had no 1.2 MB hole left: the allocation failed
// and its caller cleared the NULL result (a bus fault past the boot ROM).
WarEntityManager* we_takeEntityManager(WarContext* context);
void we_giveBackEntityManager(WarEntityManager* manager);
#define WE_MANAGER(owner) ((owner)->entityManager)
#else
#define WE_MANAGER(owner) (&(owner)->entityManager)
#endif

struct _WarEntityManager
{
    // --- Entity pool (flat array, slot 0 reserved/empty) ---
    WarEntity entities[MAX_ENTITIES_COUNT];
    s32 entityCount;
    s32 nextEntityId; // monotonic; replaces staticEntityId
#ifdef WAR_FRANK
    u32 used[MAX_ENTITIES_COUNT / 32];   // frank: a bit for each slot with an id (we_nextUsed)
#endif

    // --- Secondary indices (kept for O(1) typed queries) ---
    WarEntityMap   entitiesByType; // WarEntityType  -> WarEntityList*
    WarUnitMap     unitsByType;    // WarUnitType    -> WarEntityList*
    WarEntityIdMap entitiesById;   // WarEntityId    -> WarEntity*
#ifdef WAR_FRANK
    WarOriginalUnit originalUnits[WOR_UNIT_COUNT];
    WarOriginalVision originalVision;
    WarEntity* originalEntities[WOR_UNIT_COUNT];
#ifndef FRANK_BOARD
    u32 originalScriptTicks[WOR_ORDER_COUNT];
#endif
    // frank: id -> slot in `entities`, exact (the map above loses keys when
    // others are removed); 0: no such entity, 0xFFFF: two live entities
    // share the id (after the u16 wraps), scan
    u16* slotById;
#endif
    WarEntityList  uiEntities;     // subset of entities with COMP_UI present

    // --- Per-component dense storage ---
    WarTransformStorage    transforms;
    WarSpriteStorage       sprites;
    WarUnitStorage         units;
    WarAnimationsStorage   animations;
    WarRoadStorage         roads;
    WarWallStorage         walls;
    WarRuinStorage         ruins;
    WarForestStorage       forests;
    WarStateMachineStorage stateMachines;
    WarStateStorage        stateStorage;
    WarUIStorage           uis;
    WarTextStorage         texts;
    WarRectStorage         rects;
    WarButtonStorage       buttons;
    WarAudioStorage        audios;
    WarCursorStorage       cursors;
    WarProjectileStorage   projectiles;
    WarPoisonCloudStorage  poisonClouds;
    WarSightStorage        sights;
};

#ifdef WAR_FRANK
// frank: the first slot from i on that has an entity, MAX_ENTITIES_COUNT when
// none has: the loops over the pool read a bit, not each empty slot
static inline s32 we_nextUsed(const WarEntityManager* manager, s32 i)
{
    while (i < MAX_ENTITIES_COUNT)
    {
        const u32 bits = manager->used[i >> 5] >> (i & 31);
        if (bits) return i + __builtin_ctz(bits);
        i = (i | 31) + 1;
    }
    return MAX_ENTITIES_COUNT;
}
#endif

bool we_isComponentEnabled(WarContext* context, WarEntity* entity, WarComponentType componentType);
void we_setComponentEnabled(WarContext* context, WarEntity* entity, WarComponentType componentType, bool enabled);
void we_enableComponent(WarContext* context, WarEntity* entity, WarComponentType componentType);
void we_disableComponent(WarContext* context, WarEntity* entity, WarComponentType componentType);

WarTransformComponent*    we_getTransformComponent(WarContext* context, const WarEntity* entity);
WarSpriteComponent*       we_getSpriteComponent(WarContext* context, const WarEntity* entity);
WarUnitComponent*         we_getUnitComponent(WarContext* context, const WarEntity* entity);
WarAnimationsComponent*   we_getAnimationsComponent(WarContext* context, const WarEntity* entity);
WarRoadComponent*         we_getRoadComponent(WarContext* context, const WarEntity* entity);
WarWallComponent*         we_getWallComponent(WarContext* context, const WarEntity* entity);
WarRuinComponent*         we_getRuinComponent(WarContext* context, const WarEntity* entity);
WarForestComponent*       we_getForestComponent(WarContext* context, const WarEntity* entity);
WarStateMachineComponent* we_getStateMachineComponent(WarContext* context, const WarEntity* entity);
WarUIComponent*           we_getUIComponent(WarContext* context, const WarEntity* entity);
WarTextComponent*         we_getTextComponent(WarContext* context, const WarEntity* entity);
WarRectComponent*         we_getRectComponent(WarContext* context, const WarEntity* entity);
WarButtonComponent*       we_getButtonComponent(WarContext* context, const WarEntity* entity);
WarAudioComponent*        we_getAudioComponent(WarContext* context, const WarEntity* entity);
WarCursorComponent*       we_getCursorComponent(WarContext* context, const WarEntity* entity);
WarProjectileComponent*   we_getProjectileComponent(WarContext* context, const WarEntity* entity);
WarPoisonCloudComponent*  we_getPoisonCloudComponent(WarContext* context, const WarEntity* entity);
WarSightComponent*        we_getSightComponent(WarContext* context, const WarEntity* entity);

WarTransformComponent*    we_addTransformComponent(WarContext* context, WarEntity* entity, WarTransformComponent params);
WarSpriteComponent*       we_addSpriteComponent(WarContext* context, WarEntity* entity, WarSpriteComponent params);
WarSpriteComponent*       we_addSpriteComponentFromResource(WarContext* context, WarEntity* entity, WarSpriteResourceRef spriteResourceRef);
WarUnitComponent*         we_addUnitComponent(WarContext* context, WarEntity* entity, WarUnitComponent params);
WarRoadComponent*         we_addRoadComponent(WarContext* context, WarEntity* entity, WarRoadPieceList pieces);
WarWallComponent*         we_addWallComponent(WarContext* context, WarEntity* entity, WarWallPieceList pieces);
WarRuinComponent*         we_addRuinComponent(WarContext* context, WarEntity* entity, WarRuinPieceList pieces);
WarForestComponent*       we_addForestComponent(WarContext* context, WarEntity* entity, WarTreeList trees);
WarStateMachineComponent* we_addStateMachineComponent(WarContext* context, WarEntity* entity);
WarAnimationsComponent*   we_addAnimationsComponent(WarContext* context, WarEntity* entity);
WarUIComponent*           we_addUIComponent(WarContext* context, WarEntity* entity, String name);
WarTextComponent*         we_addTextComponent(WarContext* context, WarEntity* entity, WarTextComponent params);
WarRectComponent*         we_addRectComponent(WarContext* context, WarEntity* entity, WarRectComponent params);
WarButtonComponent*       we_addButtonComponent(WarContext* context, WarEntity* entity, WarButtonComponent params);
WarButtonComponent*       we_addButtonComponentFromResource(WarContext* context, WarEntity* entity, WarSpriteResourceRef normalRef, WarSpriteResourceRef pressedRef);
WarAudioComponent*        we_addAudioComponent(WarContext* context, WarEntity* entity, WarAudioComponent params);
WarCursorComponent*       we_addCursorComponent(WarContext* context, WarEntity* entity, WarCursorComponent params);
WarProjectileComponent*   we_addProjectileComponent(WarContext* context, WarEntity* entity, WarProjectileComponent params);
WarPoisonCloudComponent*  we_addPoisonCloudComponent(WarContext* context, WarEntity* entity, WarPoisonCloudComponent params);
WarSightComponent*        we_addSightComponent(WarContext* context, WarEntity* entity, WarSightComponent params);

void we_removeTransformComponent(WarContext* context, WarEntity* entity);
void we_removeSpriteComponent(WarContext* context, WarEntity* entity);
void we_removeUnitComponent(WarContext* context, WarEntity* entity);
void we_removeRoadComponent(WarContext* context, WarEntity* entity);
void we_removeWallComponent(WarContext* context, WarEntity* entity);
void we_removeRuinComponent(WarContext* context, WarEntity* entity);
void we_removeForestComponent(WarContext* context, WarEntity* entity);
void we_removeStateMachineComponent(WarContext* context, WarEntity* entity);
void we_removeAnimationsComponent(WarContext* context, WarEntity* entity);
void we_removeUIComponent(WarContext* context, WarEntity* entity);
void we_removeTextComponent(WarContext* context, WarEntity* entity);
void we_removeRectComponent(WarContext* context, WarEntity* entity);
void we_removeButtonComponent(WarContext* context, WarEntity* entity);
void we_removeAudioComponent(WarContext* context, WarEntity* entity);
void we_removeCursorComponent(WarContext* context, WarEntity* entity);
void we_removeProjectileComponent(WarContext* context, WarEntity* entity);
void we_removePoisonCloudComponent(WarContext* context, WarEntity* entity);
void we_removeSightComponent(WarContext* context, WarEntity* entity);

// Roads
WarEntity* we_createRoad(WarContext* context);
void we_addRoadPiece(WarContext* context, WarEntity* entity, s32 x, s32 y, s32 player);
void we_addRoadPiecesFromConstruct(WarContext* context, WarEntity* entity, WarLevelConstruct *construct);
bool we_hasRoadPieceAtPosition(WarContext* context, WarEntity* entity, s32 x, s32 y);
WarRoadPiece* we_getRoadPieceAtPosition(WarContext* context, WarEntity* entity, s32 x, s32 y);
void we_removeRoadPiece(WarContext* context, WarEntity* entity, WarRoadPiece* piece);
void we_determineRoadTypes(WarContext* context, WarEntity* entity);

// Walls
WarEntity* we_createWall(WarContext* context);
WarWallPiece* we_addWallPiece(WarContext* context, WarEntity* entity, s32 x, s32 y, s32 player);
void we_addWallPiecesFromConstruct(WarContext* context, WarEntity* entity, WarLevelConstruct *construct);
bool we_hasWallPieceAtPosition(WarContext* context, WarEntity* entity, s32 x, s32 y);
WarWallPiece* we_getWallPieceAtPosition(WarContext* context, WarEntity* entity, s32 x, s32 y);
void we_removeWallPiece(WarContext* context, WarEntity* entity, WarWallPiece* piece);
void we_determineWallTypes(WarContext* context, WarEntity* entity);
void we_takeWallDamage(WarContext* context, WarEntity* entity, WarWallPiece* piece, s32 minDamage, s32 rndDamage);

// Ruins
WarEntity* we_createRuins(WarContext* context);
void we_addRuinsPieces(WarContext* context, WarEntity* entity, s32 x, s32 y, s32 dim);
bool we_hasRuinPieceAtPosition(WarContext* context, WarEntity* ruins, s32 x, s32 y);
WarRuinPiece* we_getRuinPieceAtPosition(WarContext* context, WarEntity* ruins, s32 x, s32 y);
void we_removeRuinPiece(WarContext* context, WarEntity* entity, WarRuinPiece* piece);
void we_determineRuinTypes(WarContext* context, WarEntity* entity);

// Trees
bool we_hasTreeAtPosition(WarContext* context, WarEntity* forest, s32 x, s32 y);
WarTree* we_getTreeAtTile(WarContext* context, WarEntity* forest, s32 x, s32 y);
#ifdef WAR_FRANK
WarEntity* we_getForestAtTile(WarContext* context, s32 x, s32 y);
#endif
void we_determineTreeTiles(WarContext* context, WarEntity* forest);
void we_determineAllTreeTiles(WarContext* context);
WarTree* we_findAccesibleTree(WarContext* context, WarEntity* forest, vec2 tile);
void we_plantTree(WarContext* context, WarEntity* forest, s32 x, s32 y);
bool we_validTree(WarContext* context, WarEntity* forest, WarTree* tree);
s32 we_chopTree(WarContext* context, WarEntity* forest, WarTree* tree, s32 amount);

// Entities
WarEntity* we_createEntity(WarContext* context, WarEntityType type, bool addToMap);

typedef struct {
    WarUnitType type;
    s32 x;
    s32 y;
    u8 player;
    WarResourceKind resourceKind;
    u32 amount;
    bool addToMap;
    bool isGoingToTrain;
    bool isGoingToBuild;
} CreateUnitArgs;

#define CREATE_UNIT_ARGS_INIT_CONST(...) { \
    .type = 0, \
    .x = 0, \
    .y = 0, \
    .player = 0, \
    .resourceKind = WAR_RESOURCE_NONE, \
    .amount = 0, \
    .addToMap = true, \
    .isGoingToTrain = false, \
    .isGoingToBuild = false, \
    __VA_ARGS__ \
}
#define CREATE_UNIT_ARGS_INIT(...) (&(CreateUnitArgs)CREATE_UNIT_ARGS_INIT_CONST(__VA_ARGS__))

WarEntity* we_createUnit(WarContext* context, const CreateUnitArgs* args);
WarEntity* we_createDude(WarContext* context, const CreateUnitArgs* args);
WarEntity* we_createBuilding(WarContext* context, const CreateUnitArgs* args);

// Sets the initial idle state on a freshly created unit.
// Must be called by callers of we_createUnit that do not immediately
// transition to a different state (e.g. death, build).
void we_setInitialIdleState(WarContext* context, WarEntity* entity);

WarEntity* we_findEntity(WarContext* context, WarEntityId id);
WarEntity* we_findClosestUnitOfType(WarContext* context, WarEntity* entity, WarUnitType type);
WarEntity* we_findUIEntity(WarContext* context, StringView name);
WarEntity* we_findEntityUnderCursor(WarContext* context, bool includeTrees, bool includeWalls);
void we_removeEntity(WarContext* context, WarEntity* entity);
void we_removeEntityById(WarContext* context, WarEntityId id);
void we_renderEntity(WarContext* context, WarEntity* entity);
void we_renderEntitiesOfType(WarContext* context, WarEntityType type);
void we_renderUnitSelection(WarContext* context);

#ifdef WAR_FRANK
void we_removeAllEntities(WarContext* context);
#endif
void we_initEntityManager(WarContext* context, WarEntityManager* manager);
WarEntityManager* we_getEntityManager(WarContext* context);
WarEntityList* we_getEntitiesOfType(WarContext* context, WarEntityType type);
WarEntityList* we_getUnitsOfType(WarContext* context, WarUnitType type);
WarEntityList* we_getUIEntities(WarContext* context);

void we_increaseUpgradeLevel(WarContext* context, WarPlayerInfo* player, WarUpgradeType upgrade);
bool we_enoughPlayerResources(WarContext* context, WarPlayerInfo* player, s32 gold, s32 wood);
bool we_decreasePlayerResources(WarContext* context, WarPlayerInfo* player, s32 gold, s32 wood);
void we_increasePlayerResources(WarContext* context, WarPlayerInfo* player, s32 gold, s32 wood);
bool we_increaseUnitHp(WarContext* context, WarEntity* entity, s32 hp);
bool we_decreaseUnitHp(WarContext* context, WarEntity* entity, s32 hp);
bool we_decreaseUnitMana(WarContext* context, WarEntity* entity, s32 mana);
void we_increaseUnitMana(WarContext* context, WarEntity* entity, s32 mana);
bool we_enoughFarmFood(WarContext* context, WarPlayerInfo* player);
bool we_checkFarmFood(WarContext* context, WarPlayerInfo* player);
bool we_checkRectToBuild(WarContext* context, s32 x, s32 y, s32 w, s32 h);
bool we_checkTileToBuild(WarContext* context, WarUnitType buildingToBuild, s32 x, s32 y);
bool we_checkTileToBuildRoadOrWall(WarContext* context, s32 x, s32 y);
void we_getNearUnits(WarContext* context, vec2 tilePosition, s32 distance, WarEntityList* nearUnits);
WarEntity* we_getNearEnemy(WarContext* context, WarEntity* entity);
bool we_isBeingAttackedBy(WarContext* context, WarEntity* entity, WarEntity* other);
bool we_isBeingAttacked(WarContext* context, WarEntity* entity);
WarEntity* we_getAttacker(WarContext* context, WarEntity* entity);
WarEntity* we_getAttackTarget(WarContext* context, WarEntity* entity);
s32 we_getTotalDamage(s32 minDamage, s32 rndDamage, s32 armor);
void we_takeDamage(WarContext* context, WarEntity *entity, s32 minDamage, s32 rndDamage);
void we_rangeAttack(WarContext* context, WarEntity* entity, WarEntity* targetEntity);
void we_rangeWallAttack(WarContext* context, WarEntity* entity, WarEntity* targetEntity, WarWallPiece* piece);
void we_meleeAttack(WarContext* context, WarEntity* entity, WarEntity* targetEntity);
void we_meleeWallAttack(WarContext* context, WarEntity* entity, WarEntity* targetEntity, WarWallPiece* piece);
s32 mine(WarContext* context, WarEntity* goldmine, s32 amount);
