/* Portraits are baked from the same geometry as the live monster. */
#include "common.h"
#include "evolution_art.h"
#include "config_256.h"
#include "sprites.h"
#include "threat_tier.h"
#include "render.h"
#include "ui.h"
#include "present_api.h"
#include "lang.h"
void DrawEvolutionPortrait(int bestiary, int variant, int tier, RECT box, int identified) {
    if (winW <= 0 || winH <= 0 || box.right <= box.left || box.bottom <= box.top)
        return;
    /* Discovery is a hard gate: never load an entry-specific silhouette. */
    if (!identified) {
        FrameRectWin(box.left,box.top,box.right,box.bottom,0x52666A,.60f,1);
        UiFitSettingLine(box,"?",0x8DA6BD,0);
        return;
    }
    int id = SpritesEvolutionPortrait(bestiary, variant, tier);
    Sprite *model = SpriteGet(id);
    if (!model || model->bx1 < model->bx0 || model->by1 < model->by0)
        return;
    BlendRectWin(box.left, box.top, box.right, box.bottom, 0x0C151D, 1);
    unsigned color = ThreatTierColor(tier);
    int left = box.left * renderW / winW, top = box.top * renderH / winH;
    int width = (box.right - box.left) * renderW / winW,
        height = (box.bottom - box.top) * renderH / winH;
    int sw = model->bx1 - model->bx0 + 1, sh = model->by1 - model->by0 + 1;
    if (width < 2 || height < 2)
        return;
    float scale = fminf(width * .87f / sw, height * .90f / sh);
    int x = left + (width - (int)(sw * scale)) / 2 - (int)(model->bx0 * scale);
    int y = top + (height - (int)(sh * scale)) / 2 - (int)(model->by0 * scale);
    for (int row = 0; row < 5; row++) {
        int yy = box.top + (box.bottom - box.top) * (row + 1) / 6;
        BlendRectWin(box.left, yy, box.right, yy + 1, 0x58707D, .13f);
    }
    DrawSprite(id, x, y, (int)(model->w * scale), (int)(model->h * scale), 1, 1, 0, 0);
    BlendRectWin(box.left, box.bottom - 2, box.right, box.bottom, color, 1);
}
const char *EvolutionGuideText(int id, int tier) {
    static const char *en256[7][4] = {
        {"Blind; follows sound, never sight. 2nd hunter starts F2+; 3rd starts F4 (F3 high-risk).",
         "Tracker: remembers last 2 distinct sounds for 8s; pauses 1.5s then 40% chance to check the old spot.",
         "Hunter: repeated same-spot decoys decay (100/75/45/35% over 15s); extrapolates running footsteps up to 2 cells.",
         "Apex Predator: within 10 cells, 1.5s shriek rallies at most 1 idle peer to the heard origin for 8s (35s cd; dampener blocks)."},
        {"Light-chaser (F3+ at 0 gold, F2+ with gold; 60/70% base, cap 95%). Cut light or use cover.",
         "Chaser: keeps 1.8s afterimage & searches 2.5s; strongly prefers thrown glow sticks (120% range / 1.5x pull).",
         "Light Eater: 2s beam within 4 cells -> 1s tell -> dims flashlight -35% for 2.5s (18s cd; no extra battery drain; cut light/prism cancels).",
         "Eclipse: within 5 cells, 2s warning -> local ambient blackout 6s (35s cd); flashlight & glow sticks still work; swallowing a glow stick halts it 3s."},
        {"Web-spinner; zero damage. 0.8s windup, timed web control, wrench disperses 30s.",
         "Weaver: lays up to 2 ground webs (20s, 12s cd; -35% speed 2.5s); never seals exit, breaker or sole corridor.",
         "Hanging Hunter: ceiling anchor triggers within 2 cells -> 1.2s shadow warning -> 1.1-cell drop (25s cd); dodge leaves 1.8s opening.",
         "Brood Mother: 1 nest (3.5-cell radius, max 4 webs, 35s, 45s cd); stepping or stone vibration draws it to the source."},
        {"Three thefts per run: 15/20/25% (cap 2000 gold). Intercept with wrench to recover remaining loot.",
         "Thief: holding the flashlight center on it while advancing for 1.2s drives it off without spending items.",
         "Hoarder: flees 12s leaving metallic trails, then hides loot in 2s at 6-12 cells; claim the stash for 80% of remaining gold (no double payout).",
         "Avatar of Greed: drops at most 1 fake coin glint per encounter; cannot be picked up, scored or settled."},
        {"0-100 alert model: first hide +0, hiding >20s +1/s, repeat same hide within 15s +15, idle >20s +0.6/s; crate -10, fuse -20, escape -15.",
         "Searcher: inspects up to 2 old hide spots per appearance; 35s cooldown.",
         "Breaker: 3s breach telegraph, breaks at most 1 non-final cover for 60s auto-recovery (free, never stacks repair fee); 45s cd.",
         "Purger: sweeps up to 3 sectors (25s cap) per appearance; 60s cooldown."},
        {"Spawns on power with metal-drag cue; movement reveals you; max 2 exit blockades per floor.",
         "Patroller: patrols within 6 cells of exit and holds 4s movement memory; standing still and cover still work.",
         "Blocker: 12s blockade (25s cd, max 2/floor) always opens a real 3s pass-through window in the middle.",
         "Inquisitor: 1.5s head-raise -> 2.5s scan (punishes movement only; turning/lights allowed; walls/smoke/jammer counter; blocks forced-move conflicts) -> 3s recovery (25s cd)."},
        {"Reveals at 65% search (22 sanity bite; 35x tier on catch; chase 8s). Wrench reveals safely; cannot be killed.",
         "Breather: faint breath behind your back; twitches visibly when hit directly by the flashlight.",
         "Imitator: mimics faint metallic chest chimes while preserving breathing and crooked-latch tells; chases 9s.",
         "Mimic Hunter: unseen >=5s and >=5 cells away, lawfully walks 4-8 cells (>=3s, max 1/floor, never teleports); max 1 lunge per chase (1.0s tell)."}};
    static const char *zh256[7][4] = {
        {"全盲，只听声音；第2只从F2起，第3只普通F4/高危F3起，两只间隔>=18秒。",
         "追踪者：记住最近2个不同声源8秒；搜空停1.5秒后40%概率复查旧点。",
         "猎手：15秒内2格同点诱饵权重递减(100/75/45/35%)；连续脚步至多向前外推2格。",
         "巅峰掠食者：10格内1.5秒前摇呼唤至多1只闲置同伴协作8秒（冷却35秒，吸声区可阻断新呼叫）。"},
        {"追光而来（零金F3+、携金F2+，基础60/70%封顶95%）；关灯与墙体遮挡有效。",
         "追光体：残光记忆1.8秒、搜索2.5秒；对人工投掷荧光棒有120%距离与1.5倍偏好。",
         "食光者：4格照射2秒后1秒预警，手电亮度降35%持续2.5秒（18秒冷却，不额外扣电，关灯/棱镜取消）。",
         "日蚀者：5格内2秒预警，局部环境暗化6秒（35秒冷却）；手电与荧光棒仍可用，吞荧光棒原地停3秒。"},
        {"零伤害控制怪；0.8秒前摇吐丝，扳手击退可驱散30秒。",
         "织巢蛛：最多铺2处地丝（20秒，冷却12秒，减速35%持续2.5秒），绝不封死出口、电闸或单通道。",
         "悬猎蛛：天花板锚点2格触发，1.2秒落点预警覆盖1.1格（冷却25秒），躲开后落地暴露1.8秒。",
         "巢母：单巢半径3.5格至多4网持续35秒（重建冷却45秒）；踩网或投石震动会引其前往震源。"},
        {"每局盗窃15%/20%/25%（单次封顶2000金）；扳手拦截追回剩余全部赃款。",
         "窃贼：手电中心正视逼近1.2秒即可无消耗驱赶。",
         "藏财者：逃跑12秒并留金属痕迹，6-12格处藏匿2秒成藏点；交互藏点挖回剩余80%，绝不重复结算。",
         "贪欲化身：单次遭遇最多留1处假金币光斑；不可拾取、不可计分或结算。"},
        {"0-100警戒模型：首进+0、藏身>20秒后+1/秒、15秒内反复进同柜+15、停滞>20秒+0.6/秒；搜箱-10、保险丝-20、脱险-15。",
         "搜索者：每次出场检查至多2个旧痕藏点，退场冷却35秒。",
         "破坏者：3秒破门前摇，每次至多破坏1处非最后藏点，暂坏60秒免费自愈（与付费维修互斥）；冷却45秒。",
         "肃清者：单次出场至多肃清3片区域（25秒上限），退场冷却60秒。"},
        {"通电伴金属拖地声出场，移动才暴露；每层至多封锁出口2次。",
         "巡逻者：在出口6格内巡逻并保留4秒移动记忆；静止与遮挡依旧有效。",
         "封锁者：单次封锁12秒（冷却25秒，每层限2次），中段必含3秒真实可通过窗口。",
         "审判者：1.5秒抬头预警后扫描2.5秒（仅惩位移，允许转头关灯，墙/烟/脉冲弹反制，期间禁冲突位移），恢复3秒（冷却25秒）。"},
        {"翻找达65%现形（惊吓22理智，抓中35×伤害档，追击8秒）；扳手可无伤逼现，不可击杀。",
         "呼吸者：玩家背对时发出轻喘；手电正照会有可见细微抽动。",
         "模仿者：发出假金属细响，但保留呼吸与歪锁扣破绽；追击时长升至9秒。",
         "拟态猎手：离视野>=5秒且距玩家>=5格时，每层至多1次真实移动4-8格（>=3秒，绝不瞬移）；单次追击突进限1次（1.0秒前摇）。"}};
    if (CanityRules256Active()) {
        if (id < 0 || id >= 7) return "";
        if (tier < 0 || tier > 3) tier = 0;
        return Tr(en256[id][tier], zh256[id][tier]);
    }
    static const char *en[7][4] = {
        {"Blind; follows sound, never sight.",
         "Base + one delayed 0.9s recheck of the old sound point.",
         "Recheck + hearing up to 5% farther, within the original cap.",
         "Recheck + bounded hearing; after 1.2s shares one approximate sound point with one peer. "
         "Never shares live player position."},
        {"Tracks light; turn it off or use cover.",
         "Remembers the last visible light point for 0.9s; does not track your new route.",
         "Afterimage + at most 5% more flashlight range; absolute cap 20 cells. Thrown lights "
         "unchanged.",
         "After 1.8s continuous light: 0.60s warning, direction-locked 1.8-cell dash, 0.8s "
         "recovery / 14s cooldown. Cut light to cancel windup."},
        {"0.8s windup; timed web control; wrench disperses it for 30s. No damage.",
         "A missed shot leaves a 2s ground trace: -10% movement, no hard control.",
         "Ground trace; normal shot cooldown 7.5s. Web escape rules unchanged.",
         "At most every third attack: 1s warning. A miss leaves connected webs for 2.5s "
         "(-15% movement); a direct hit applies normal web control."},
        {"Three thefts per run: 20/30/40%; recover actual loot with a wrench.",
         "Once per theft: 0.18s bag feint, then an alternate legal escape branch.",
         "Feint + escape speed 2.34 instead of 2.30; theft rate and hit requirements unchanged.",
         "After its feint, drops broken fake coin glints for 2.5s. They cannot be picked up, "
         "scored or sold."},
        {"Checks an old hide only after losing direct sight; the original cupboard grab remains "
         "separate.",
         "Checks up to two old hide points / appearance, 1.2s each; memory lasts 12s.",
         "Old-hide check lasts 1.5s; normal movement, 180s trigger and 35s cooldown unchanged.",
         "Once per appearance: walks away 2-3 cells, pauses 0.6s, then rechecks the remembered "
         "hide. No teleport or new grab damage."},
        {"Powered patrol; movement reveals you; at most two exit blockades.",
         "At a patrol turn: a 0.9s lantern sweep / 20s cooldown. Standing still and cover still "
         "work.",
         "Sweep + blockade 2s longer, hard cap 24s. No extra blockade or chase speed.",
         "Once per blockade: 1.2s lantern warning, narrow scan removes 10 stamina only while "
         "moving. Stop, take cover or jam the windup."},
        {"Search to 60% provokes a bite. Wrench reveals safely; escape its chase. Cannot be "
         "killed.",
         "Nearby disguised chest makes one faint coin rattle; never becomes harmless by "
         "observation.",
         "Rattle + angry chase timeout 8.4s. Distance, hiding and stun escape remain effective.",
         "Once per angry chase: 0.95s tongue warning, fixed direction / 8 stamina, then 0.5s "
         "recovery. No sanity or inventory penalty from the tongue."}};
    static const char *zh[7][4] = {
        {"全盲，只调查声音；不会靠视觉定位。",
         "基础行为＋原声源到达后，额外延迟复查一次，持续0.9秒。",
         "保留复查；有效听觉最多增加5%，仍受原传播上限约束。",
         "保留复查与限幅听觉；延迟1.2秒向一个同伴分享一个模糊声源点，不共享玩家实时位置。"},
        {"追随光源，关灯与遮挡仍有效。", "保留最后可见光点0.9秒，不读取关灯后的新位置。",
         "残光记忆＋主手电感光距离最多增加5%，绝对上限20格，投掷荧光棒不变。",
         "持续照射1.8秒后，前摇0.60秒，锁方向冲1.8格，后摇0.8秒，冷却14秒；前摇时关灯可取消。"},
        {"前摇0.8秒，定时蛛网控制；扳手驱散30秒，不造成伤害。",
         "落空留下2秒丝痕，移速降低10%，不触发强制束缚。",
         "保留丝痕；吐丝冷却由8秒降至7.5秒，挣脱规则不变。",
         "每三次攻击至多一次双锚：前摇1秒，边缘锚点持续2.5秒，减速15%；不堵路、不追加硬控。"},
        {"每局至多盗窃三次，比例20%、30%、40%；扳手可追回真实赃款。",
         "每次盗窃一次假动作，停顿0.18秒后走另一条合法逃跑分支。",
         "保留假动作，逃速2.30变为2.34；偷钱比例与扳手命中要求不变。",
         "假动作后留下一次破损假币光斑，2.5秒消失；不能拾取、计分或结算。"},
        {"只有失去直接视线才检查旧藏点，与原有拉柜攻击分开。",
         "每次出场至多回查两个旧藏点，每次1.2秒，痕迹记忆12秒。",
         "回查停留1.5秒；移速、180秒触发和35秒退场冷却不再加码。",
         "同次出场至多佯退一次：走出2至3格，停0.6秒再回查旧柜；不瞬移，不增加拉柜伤害。"},
        {"通电后巡逻，移动才暴露；每局至多堵门两次。",
         "折返点提灯慢扫0.9秒，冷却20秒；站定或遮挡仍有效。",
         "保留扫视；堵门加2秒，最高24秒；不增加堵门次数与追击速度。",
         "每次堵门一次巡检脉冲，前摇1.2秒，只对移动目标窄扇区扣10体力；站定、绕墙或脉冲弹可反制。"},
        {"搜到60%会咬，扳手可免初始咬伤逼现形；不可击杀，可甩掉追击。",
         "伪装箱近距发出一次假财细响；观察不会自动使其无害。",
         "保留假财声，怒化追击8.4秒；拉开距离、藏身和硬直脱离仍有效。",
         "一次怒化至多一次舌鞭：前摇0.95秒，锁定方向扣8体力，后摇0."
         "5秒；不扣理智，不触发丢弃背包。"}};
    if (id < 0 || id >= 7)
        return "";
    if (tier < 0 || tier > 3)
        tier = 0;
    return Tr(en[id][tier], zh[id][tier]);
}
