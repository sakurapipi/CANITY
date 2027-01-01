#include "progression.h"
#include "skills.h"
#include "save.h"
#include "entity.h"
#include "common.h"
#include "tactical_tools.h"
#include "config_256.h"
#include "tactical_256.h"
#include "player_api.h"
#include "state.h"
#include "world_api.h"
#include "item_effects.h"
#include "monster_rules.h"
#include "threat_tier.h"
#include "spider.h"
#include "mimic.h"
#include "warden.h"
#include "lang.h"
TacticalState tactical = {.quick = {0, 1, 2, 6}};
static const ToolDef definitions[TOOL_COUNT] = {
    {"Dampener", "吸声胶囊",
     "Ground / 10s / radius 3 / footsteps -80%, other new sounds -70%; walls block field.",
     "地面10秒，半径3格，脚步降噪80%、其他新噪音降70%；隔墙无效，旧声源仍保留。", 45, 2},
    {"LIGHT BREAKER", "断光棱镜",
     "Forward mirror shard / hit: blind light beasts 3s / radius 1.5 / 10s resistance.",
     "向前投出镜面冰刺，命中致盲追光怪3秒并取消蓄力；半径1.5格，目标10秒抗性。", 75, 2},
    {"WEB SOLVENT", "解丝溶剂",
     "Clear nearby webs; selected or bound: press throw while webbed (-1.5s, floor 1s).",
     "清除附近蛛网；选中或绑定后，受控时按投掷减时1.5秒，保留1秒底线。", 60, 2},
    {"MAGNETIC TETHER", "磁索钩弹",
     "Direct / stolen loot within 3 / once: split 25% into a real bag.",
     "直用，3格内赃款目标；每次盗窃一次，分离25%为真实钱袋。", 65, 2},
    {"REVEAL DUST", "显形粉尘",
     "One nearby crate / 8s visible dust; does not pacify or reward mimics.",
     "附近一个箱体附尘8秒；不会安全化宝箱怪，也不送奖励。", 45, 3},
    {"TRACE ERASER", "抹迹粉", "Direct / old hide mark within 1.8 / no effect on witnessed hiding.",
     "直用，清除1.8格内旧藏点痕迹；不取消目击或拉柜预警。", 55, 2},
    {"CIRCUIT JAMMER", "断路脉冲弹",
     "Lantern disruption / 1s / cancel windup; never cancel a blockade.",
     "提灯失调1秒，取消脉冲前摇；不结束堵门、不改变供电。", 90, 2}};
static const ToolDef definitions256[TOOL_COUNT] = {
    {"Dampener", "吸声胶囊",
     "Ground / 12s / radius 3 / footsteps -90%, other new sounds -75%; walls block field.",
     "地面12秒，半径3格，脚步降噪90%、其他新声降噪75%；隔墙阻断，压制局部协作呼叫。", 50, 2},
    {"LIGHT BREAKER", "断光棱镜",
     "Forward mirror shard / radius 1.8 / blind 3.5/3.5/3.0/2.5s by tier / 10s resistance.",
     "镜面冰刺，半径1.8格，按档位致盲3.5/3.5/3.0/2.5秒并断食光/日蚀蓄力；10秒抗性。", 75, 2},
    {"WEB SOLVENT", "解丝溶剂",
     "Clear webs in 2.5 cells + 6s web-ban; emergency throw while webbed (-2.0s, floor 0.6s).",
     "清2.5格蛛网并禁结网6秒；受控时按投掷减时2.0秒，保底0.6秒（不延长短余时）。", 55, 2},
    {"MAGNETIC TETHER", "磁索钩弹",
     "Direct / reach 5 / once per theft: split 50% real loot + 1.2s stagger; disrupts fake coins.",
     "直用，5格内每次盗窃一次分离50%真实赃款并踉跄1.2秒；可干扰假金币。", 70, 2},
    {"REVEAL DUST", "显形粉尘",
     "Radius 1.8 visible field for 15s: exposes mimic breathing/trails & webs; no free reward.",
     "半径1.8格可见区域显形15秒：暴露拟态呼吸、迁移痕与蛛丝；不送免费奖励。", 45, 3},
    {"TRACE ERASER", "抹迹粉",
     "Direct / 2.5 cells: erase old hide mark, alert -25 (<100), -60% new traces for 8s.",
     "直用，2.5格清旧藏痕，未满100时清道夫警戒-25，8秒内新痕减60%；不消目击。", 55, 2},
    {"CIRCUIT JAMMER", "断路脉冲弹",
     "Radius 3 / lantern disruption 2.5s / 18s resistance / cancels scan windup; loud burst.",
     "半径3格，提灯干扰2.5秒、18秒抗性，打断守门人扫描前摇；产生爆裂声，不取消堵门。", 100, 2}};
const ToolDef *ToolDefinition(int tool) {
    if (tool < 0 || tool >= TOOL_COUNT) return NULL;
    return CanityRules256Active() ? &definitions256[tool] : &definitions[tool];
}
const char *ToolDetail(int tool) {
    const ToolDef *def = ToolDefinition(tool);
    if (!def)
        return "";
    static char lines[TOOL_COUNT][360];
    char *text = lines[tool];
    switch (tool) {
    case TOOL_ACOUSTIC:
        snprintf(
            text, 360,
            CanityRules256Active()
                ? Tr("Radius %.1f / %.0fs / footsteps -90%% / new noise -75%%. Walls block the field.",
                     "半径%.1f格 / 持续%.0f秒 / 脚步降噪90%% / 新噪声降75%%；不穿墙。")
                : Tr("Radius %.1f / %.0fs / footsteps -80%% / new noise -70%%. Walls block the field.",
                     "半径%.1f格 / 持续%.0f秒 / 脚步降噪80%% / 新噪声降70%%；不穿墙。"),
            (double)ProgressionToolValue(PG_DAMP_RADIUS),
            (double)ProgressionToolValue(PG_DAMP_TIME));
        break;
    case TOOL_PRISM:
        snprintf(text, 360,
                 Tr("Forward mirror shard: blind %.1fs; guide investigation %.1fs; resistance 10s.",
                    "镜面冰刺：致盲%.1f秒；命中点诱导%.1f秒；抗性10秒。"),
                 (double)ProgressionToolValue(PG_BLIND_TIME),
                 .6 * SkillClampRank(SK_BREAKER, skillRank[SK_BREAKER]));
        break;
    case TOOL_SOLVENT:
        snprintf(text, 360,
                 Tr("Clear local webs; emergency throw removes %.1fs, keeping the escape floor. %s",
                    "清除附近蛛网；受控时按投掷减时%.1f秒，保留原底线。%s"),
                 (double)ProgressionToolValue(PG_SOLVENT_TIME),
                 SkillOwned(SK_NIGHTWALKER)
                     ? Tr("Inventory access unlocked.", "已解锁袖中使用，无需选中。")
                     : Tr("Select or bind first.", "须先选中或绑定。"));
        break;
    case TOOL_TETHER:
        snprintf(text, 360,
                 CanityRules256Active()
                     ? Tr("Reach %.1f / split 50%% of real stolen loot once per theft + 1.2s stagger.",
                          "射程%.1f格；每次盗窃分离50%%真实赃款并踉跄1.2秒，不凭空造钱。")
                     : Tr("Reach %.1f / split 25%% of real stolen loot once per theft; no new money.",
                          "射程%.1f格；每次盗窃最多分离25%%真实赃款，不凭空造钱。"),
                 (double)ProgressionToolValue(PG_TETHER_RANGE));
        break;
    case TOOL_REVEAL:
        snprintf(text, 360,
                 CanityRules256Active()
                     ? Tr("1.8-cell field / %.0fs: reveals mimic breathing, trails & webs; no free reward.",
                          "1.8格区域显形%.0f秒：暴露拟态、迁移痕与蛛丝；不送额外奖励。")
                     : Tr("One crate: dust remains %.0fs; no pacification or free reward.",
                          "一个箱体附尘%.0f秒；不安全化宝箱怪，不额外产出奖励。"),
                 (double)ProgressionToolValue(PG_DUST_TIME));
        break;
    case TOOL_TRACE:
        snprintf(
            text, 360,
            CanityRules256Active()
                ? Tr("Erase old hide mark within %.1f cells; alert -25 (<100); -60%% new traces 8s.",
                     "清除%.1f格旧藏痕，未满100警戒-25，8秒新痕减60%%；不消目击。")
                : Tr("Erase one old hide trace within %.1f cells; witnessed hiding remains dangerous.",
                     "清除%.1f格内一处旧藏点痕迹；不取消目击或拉柜预警。"),
            (double)ProgressionToolValue(PG_TRACE_RANGE));
        break;
    default:
        snprintf(text, 360,
                 Tr("Lantern disruption %.1fs / resistance %ds / cancels windup, not blockade or power.",
                    "提灯失灵%.1f秒，随后抵抗%d秒；取消前摇，不取消封门，不改变供电。"),
                 (double)ProgressionToolValue(PG_JAM_TIME),
                 CanityRules256Active() ? 18 : JAMMER_RESIST_SECONDS);
        break;
    }
    return text;
}
/* Positions are preferences. Item IDs remain stable in saves, shots and bindings. */
static unsigned char inventoryOrder[ITEM_SLOT_COUNT]={0,1,2,3,4,5,6,7,8,9,10,11,12,13};
int InventoryAt(int position) {
    return (unsigned)position<ITEM_SLOT_COUNT?inventoryOrder[position]:-1;
}
int InventoryPosition(int item) {
    for(int i=0;i<ITEM_SLOT_COUNT;i++) if(inventoryOrder[i]==item) return i;
    return -1;
}
int InventoryReorder(int item,int destination) {
    int from=InventoryPosition(item);
    if(from<0 || (unsigned)destination>=ITEM_SLOT_COUNT || from==destination) return 0;
    if(from<destination)
        memmove(inventoryOrder+from,inventoryOrder+from+1,(size_t)(destination-from));
    else
        memmove(inventoryOrder+destination+1,inventoryOrder+destination,(size_t)(from-destination));
    inventoryOrder[destination]=(unsigned char)item;
    return 1;
}
void InventoryOrderSave(unsigned char *out) { memcpy(out,inventoryOrder,sizeof inventoryOrder); }
void InventoryOrderRestore(const void *bytes,int length) {
    const unsigned char *order=bytes;
    unsigned used=0;
    if(order && length==ITEM_SLOT_COUNT) for(int i=0;i<length;i++) {
        if(order[i]>=ITEM_SLOT_COUNT || (used&(1u<<order[i]))) {used=0;break;}
        used|=1u<<order[i];
    }
    if(used==(1u<<ITEM_SLOT_COUNT)-1) memcpy(inventoryOrder,order,sizeof inventoryOrder);
    else for(int i=0;i<ITEM_SLOT_COUNT;i++) inventoryOrder[i]=(unsigned char)i;
}
int InventoryCycle(int item,int step) {
    int list[ITEM_SLOT_COUNT],count=0,from=-1;
    for(int i=0;i<ITEM_SLOT_COUNT;i++) {
        int id=InventoryAt(i);
        if(InventoryCount(id)<=0)continue;
        if(id==item)from=count;
        list[count++]=id;
    }
    if(!count)return InventoryAt(0);
    if(from<0)return step<0?list[count-1]:list[0];
    return list[(from+count+step%count)%count];
}
static int *InventoryQuantity(int item) {
    static int *const standard[]={&flares,&bottles,&smokeBombs,&gluePots,&echoBolts,&decoys,&phaseBeacons};
    if ((unsigned)item<sizeof standard/sizeof standard[0]) return standard[item];
    if (item>=7 && item<ITEM_SLOT_COUNT) return &tactical.inventory[item-7];
    return NULL;
}
int InventoryCount(int item) {
    const int *count=InventoryQuantity(item);
    return count?*count:0;
}
#include "station7.h"
void InventoryUndoSpend7(int item){
    int *count=InventoryQuantity(item);
    if(count)++*count;
}
int InventoryConsume(int item) {
    int *count=InventoryQuantity(item);
    if (!count || *count<=0) return 0;
    --*count;StationSpent7(item);
    return 1;
}
void InventoryCounts(int *out) {
    for (int i = 0; i < ITEM_SLOT_COUNT; i++)
        out[i] = InventoryCount(i);
}
const char *InventoryName(int item) {
    static const char *en[] = {"Glow Stick", "Stone", "Smoke Bomb", "Glue Pot", "Echo Fork", "Decoy", "Phase Beacon"};
    static const char *zh[] = {"荧光棒", "投石", "烟雾弹", "黏胶罐", "回声叉", "诱饵玩偶", "相位信标"};
    if (item >= 0 && item < 7)
        return Tr(en[item], zh[item]);
    const ToolDef *t = ToolDefinition(item - 7);
    return t ? Tr(t->en, t->zh) : "?";
}
/* For an actual +1 transaction only. Stable per item, including language swaps. */
const char *InventoryGainName(int item){
    static char text[ITEM_SLOT_COUNT][88];
    if(item<0||item>=ITEM_SLOT_COUNT)return "";
    snprintf(text[item],sizeof text[item],"+1 %s",InventoryName(item));
    return text[item];
}
int ToolCapacity(int tool) {
    const ToolDef *t = ToolDefinition(tool);
    return t ? (BottleCap() < t->cap ? BottleCap() : t->cap) : 0;
}
int ToolReceive(int tool) {
    if (tool < 0 || tool >= TOOL_COUNT || tactical.inventory[tool] >= ToolCapacity(tool))
        return 0;
    tactical.inventory[tool]++;
    return 1;
}
int ToolCanOffer(int tool) {
    if (!SaveEvolutionCanPersist())
        return 0;
    switch (tool) {
    case TOOL_ACOUSTIC:
        return monHunters[0].active || monHunters[1].active || monHunters[2].active ||
               MonsterEligible(SPAWN_HUNTER, currentLevel);
    case TOOL_PRISM:
        return lightBeasts[0].active || lightBeasts[1].active ||
               MonsterEligible(SPAWN_LIGHT, currentLevel);
    case TOOL_SOLVENT:
        return SpiderActive() ||
               MonsterEligible(SPAWN_SPIDER, currentLevel);
    case TOOL_TETHER:
        return CollectorActive() ||
               MonsterEligible(SPAWN_COLLECTOR, currentLevel);
    case TOOL_REVEAL:
        for (int i = 0; i < MIM_MAX; i++)
            if (mimics[i].state == MIM_DISGUISED)
                return 1;
        return MonsterEligible(SPAWN_MIMIC, currentLevel);
    case TOOL_TRACE:
        return MonsterTierAtLeast(1) &&
               (ScavengerActive() || MonsterEligible(SPAWN_SCAVENGER, currentLevel));
    case TOOL_JAMMER:
        return WardenActive() ||
               MonsterEligible(SPAWN_WARDEN, currentLevel);
    default:
        return 0;
    }
}
int TacticalQuickKeyConflicts(int key) {
    for (int action=0;action<ACT_COUNT;action++)
        if (key && g_bindings[action]==key) return 1;
    return 0;
}

void TacticalResetRun(void) {
    TacticalResetJammer();
    Tact256ResetRun();
    memset(&tactical, 0, sizeof(tactical));
    tactical.quick[0] = 1; /* 8.5 default quick slots: Sling, Smoke, Decoy, Dampener */
    tactical.quick[1] = 2;
    tactical.quick[2] = 5;
    tactical.quick[3] = 7;
    if (!CanityRules256Active()) {
        tactical.quick[0] = 0;
        tactical.quick[1] = 1;
        tactical.quick[2] = 2;
        tactical.quick[3] = 6;
    }
    static const int defaultKeys[] = {0, 'U', 'O', 0};
    for (int slot = 0; slot < 4; slot++) {
        int key=defaultKeys[slot];
        tactical.key[slot]=TacticalQuickKeyConflicts(key)?0:key;
    }
}
void TacticalResetFloor(void) {
    TacticalResetJammer();
    Tact256ResetFloor();
    memset(tactical.acoustic, 0, sizeof(tactical.acoustic));
    memset(tactical.dust, 0, sizeof(tactical.dust));
    memset(&tactical.solvent, 0, sizeof(tactical.solvent));
    tactical.prismFlicker = 0;
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_tool_catalog(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(tactical);
#undef FIELD
}
#endif
