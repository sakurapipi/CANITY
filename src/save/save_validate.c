#include "field_p4.h"
#include "event_wire.h"
#include "dossier_wire.h"
#include "evolution_save.h"
/* Pure validation shared by local loading and cloud admission. */
#include "common.h"
#include "save.h"
#include "save_format.h"
#include "environment_p1_wire.h"
#include "airlock_p6.h"
#include "station_combat_p6.h"
#include "airlock_effects_p6.h"
#include "visual_p6_wire.h"
#include "combat_p6_wire.h"
#include "achievement_p6_wire.h"

static size_t MinimumBlobBytes(int version) {
    if (version <= 31) {
        size_t width = version == 31 ? 36u : 24u;
        size_t container = version <= 28 ? 32u : 40u;
        return offsetof(SaveBlob, cont) + 8u * container + 2u * width * width * sizeof(int);
    }
    switch (version) {
    case 32: return offsetof(SaveBlob, flares);
    case 33: return offsetof(SaveBlob, echoBolts);
    case 34: return offsetof(SaveBlob, rngVersion);
    case 35: return offsetof(SaveBlob, difficultyPlus1);
    case 36: return offsetof(SaveBlob, archetypeRanks);
    case 37: return offsetof(SaveBlob, bestiaryExtraKnowledge);
    case 38: return offsetof(SaveBlob, metaExpansionRanks);
    case 39: return offsetof(SaveBlob, commonSkillRanks);
    case 40: return offsetof(SaveBlob, trainingGraduated);
    case 41: return offsetof(SaveBlob, serviceUsesV42);
    case 42: return offsetof(SaveBlob, decorV43);
    case 43: return offsetof(SaveBlob, collectorRunV44);
    case 44: return offsetof(SaveBlob, moneyBagPositionsV45);
    case 45: return offsetof(SaveBlob, pitchLook); /* Original v45 lacked this optional setting. */
    case 46: return offsetof(SaveBlob,migratedFromV47);
    case 47: return offsetof(SaveBlob,v48);
    case 48: return offsetof(SaveBlob,v49);
    case 50: return sizeof(SaveBlob);
    case 49: return offsetof(SaveBlob,serviceFlags257); /* RC1 did not store service receipts. */
    default: return SIZE_MAX;
    }
}

static int BlobStatus(const void* bytes, size_t length) {
    unsigned magic; int version;
    if (!bytes || length < 8) return 0;
    memcpy(&magic, bytes, 4); memcpy(&version, (const char*)bytes + 4, 4);
    if (magic != SAVE_MAGIC || version < 25) return 0;
    if (version > SAVE_VERSION) return SAVE_ERR_FUTURE_BLOB;
    return length >= MinimumBlobBytes(version) && length <= sizeof(SaveBlob);
}

int SaveChunkSchemaSupported(unsigned short id, unsigned short schema) {
    switch (id) {
    case SC_STATION_FOLLOWERS: return schema==1 || schema==2;
    case SC_P6_INPUT: case SC_P6_STATION: case SC_P6_COMBAT: case SC_P6_VISUAL: case SC_P6_ACHIEVEMENT:
    case SC_P6_FLIGHTS: case SC_P6_STATION_EFFECTS:
    case SC_SETTINGS: case SC_LOBBY: case SC_RUN: case SC_WORLD: case SC_LEGACY29:
    case SC_EVOLUTION_V1: case SC_TACTICAL_ITEMS_V1: case SC_DAILY_CLEAR:
    case SC_PROTOCOL_CHECKPOINT: case SC_INVENTORY_ORDER: case SC_EVENT_V1: case SC_FLOOR_RULES:
    case SC_FIELD_P4: case SC_ENVIRONMENT_P1: case SC_RUN_PROGRESS: case SC_BOUNTY_RECOVERY: case SC_ENVIRONMENT_256: case SC_DOSSIER_256:
        return schema == 1;
    default: return 1; /* Unknown IDs remain opaque and byte-preserved. */
    }
}

int SaveValidateStatus(const void* bytes, size_t length) {
    if (!bytes || length < 8 || length > SAVE_MAX_FILE_BYTES) return 0;
    unsigned magic; memcpy(&magic, bytes, 4);
    if (magic == SAVE_MAGIC) {
        int status=BlobStatus(bytes,length);
        if(status==1 && length==sizeof(SaveBlob)){
            SaveBlob b;memcpy(&b,bytes,sizeof b);
            if(P6StationRequired(&b))return SAVE_ERR_CANDIDATE;
        }
        return status;
    }
    if (magic != SAVE_ENVELOPE_MAGIC || length <= sizeof(SaveEnvelope)) return 0;
    SaveEnvelope envelope; memcpy(&envelope, bytes, sizeof(envelope));
    const unsigned char* payload = (const unsigned char*)bytes + sizeof(envelope);
    int payloadBytes = (int)(length - sizeof(envelope));
    if (!SaveEnvelopeValid(&envelope, payload, payloadBytes)) return 0;
    int count = SaveContainerCount(payload, payloadBytes);
    if (count < 1 || count > SAVE_MAX_CHUNKS) return 0;
    unsigned short ids[SAVE_MAX_CHUNKS];
    size_t used = SAVE_PAYLOAD_HEAD_SIZE + (size_t)count * sizeof(SaveChunkDesc);
    int legacy = 0, eventFloor=0, activeFloor=0, p1Seen=0, run=0, slots=0, hides=0, envHeader=0, rows=0;
    EnvWorldObject items[ENV_WORLD_OBJ_MAX];const unsigned char *mapBytes=NULL;
    const void *legacyBody=NULL;size_t legacySize=0;
    AirStationWireP6 air6;int air6seen=0;VisualP6Wire visual6;int visual6seen=0;
    AirP6FlightWire flight6;int flight6seen=0;
    AirP6EffectWire effect6;int effect6seen=0;
    CombatP6Wire combat6;int combat6seen=0;AchievementP6Wire achieve6;int achieve6seen=0;
    P1FloorKey savedKey={0}, expectedKey={0}, baseKey={0};
    for (int i = 0; i < count; i++) {
        SaveChunkDesc desc; const void* body = NULL;
        if (!SaveContainerAt(payload, payloadBytes, i, &desc, &body)) return 0;
        for (int j = 0; j < i; j++) if (ids[j] == desc.id) return SAVE_ERR_DUP_CHUNK;
        ids[i] = desc.id;
        if (!SaveChunkSchemaSupported(desc.id, desc.schema)) return SAVE_ERR_SCHEMA;
        if (!EvolutionChunkValid(desc.id,desc.schema,body,(int)desc.size)) return 0;
        if(desc.id==SC_P6_STATION){
            if(desc.size!=sizeof air6)return SAVE_ERR_CANDIDATE;
            memcpy(&air6,body,sizeof air6);if(!AirP6Validate(&air6))return SAVE_ERR_CANDIDATE;air6seen=1;
        }
        if(desc.id==SC_P6_FLIGHTS){
            if(desc.size!=sizeof flight6)return SAVE_ERR_CANDIDATE;
            memcpy(&flight6,body,sizeof flight6);if(!AirP6FlightValidate(&flight6))return SAVE_ERR_CANDIDATE;flight6seen=1;
        }
        if(desc.id==SC_P6_STATION_EFFECTS){
            if(desc.size!=sizeof effect6)return SAVE_ERR_CANDIDATE;
            memcpy(&effect6,body,sizeof effect6);if(!AirP6EffectValidate(&effect6))return SAVE_ERR_CANDIDATE;effect6seen=1;
        }
        if(desc.id==SC_P6_COMBAT){
            if(desc.size!=sizeof combat6)return SAVE_ERR_CANDIDATE;
            memcpy(&combat6,body,sizeof combat6);if(!CombatP6Validate(&combat6))return SAVE_ERR_CANDIDATE;combat6seen=1;
        }
        if(desc.id==SC_P6_ACHIEVEMENT){
            if(desc.size!=sizeof achieve6)return SAVE_ERR_CANDIDATE;
            memcpy(&achieve6,body,sizeof achieve6);if(!AchievementP6Validate(&achieve6))return SAVE_ERR_CANDIDATE;achieve6seen=1;
        }
        if(desc.id==SC_P6_VISUAL){
            if(desc.size!=sizeof visual6)return SAVE_ERR_CANDIDATE;
            memcpy(&visual6,body,sizeof visual6);if(!VisualP6Validate(&visual6))return SAVE_ERR_CANDIDATE;visual6seen=1;
        }
        if(desc.id==SC_P6_INPUT && desc.size!=(unsigned)(ACT_COUNT-ACT_BACKPACK))return SAVE_ERR_CANDIDATE;
        if(desc.id==SC_FIELD_P4 && desc.size!=FIELD_P4_BYTES)return 0;
        if(desc.id==SC_ENVIRONMENT_P1){
            if(!P1Decode(body,desc.size,&savedKey,items,&rows))return SAVE_ERR_CANDIDATE;
            p1Seen=1;
        }
        if(desc.id==SC_ENVIRONMENT_256 && desc.size>=16){
            unsigned head[4];memcpy(head,body,sizeof head);
            baseKey=(P1FloorKey){head[2],head[3],head[1],head[0],0};envHeader=1;
        }
        if(desc.id==SC_EVENT_V1) {
            eventFloor=EventWireFloor(body,(int)desc.size);
            if(!eventFloor)return SAVE_ERR_EVENT;
        }
        if(desc.id==SC_INVENTORY_ORDER && desc.size!=ITEM_SLOT_COUNT)return 0;
        if (desc.id == SC_PROTOCOL_CHECKPOINT) {
            int status = BlobStatus(body, desc.size);
            if (status != 1) return status;
        }
        if (desc.id == SC_DAILY_CLEAR && desc.schema == 1 && desc.size != 4) return 0;
        if (desc.id == SC_FLOOR_RULES && desc.schema == 1) {
            if (desc.size != SAVE_FLOOR_RULES_BYTES || *(const unsigned char*)body > EVENT_COUNT)
                return SAVE_ERR_EVENT;
            float budget;
            memcpy(&budget, (const unsigned char*)body + 1, sizeof budget);
            if (!isfinite(budget) || budget < 0 || budget > FLARE_HEAL_FLOOR_BUDGET)
                return SAVE_ERR_EVENT;
        }
        if (desc.id==SC_DOSSIER_256 && !DossierWireValid(body,desc.size)) return 0;
        if (desc.id==SC_STATION_FOLLOWERS && desc.size!=(desc.schema==1?AIR_WIRE_V1_BYTES:sizeof(AirFollowWire)))return 0;
        if (desc.id==SC_BOUNTY_RECOVERY && desc.size!=SAVE_BOUNTY_RECOVERY_BYTES) return 0;
        used += desc.size;
        if (desc.id == SC_LEGACY29) {
            int status = BlobStatus(body, desc.size);
            if (status != 1) return status;
            if(desc.size>=offsetof(SaveBlob,v48) && desc.size<=sizeof(SaveBlob)) {
                SaveBlob blob={0};
                memcpy(&blob,body,desc.size);
                run=blob.hasRun && !blob.protocolRunSave.story;
                slots=blob.nContainers;hides=blob.hideSpotSaveCount;
                mapBytes=(const unsigned char *)body+offsetof(SaveBlob,worldMap);
                expectedKey=(P1FloorKey){blob.v48.runUidLo,blob.v48.runUidHi,(unsigned)blob.roomSeed,
                                         (unsigned)blob.level,(unsigned)blob.v48.mapGenVersion};
                if(blob.hasRun && !blob.protocolRunSave.story && !blob.dailyMode && !blob.campaignMode)
                    activeFloor=blob.level;
            }
            legacyBody=body;legacySize=desc.size;legacy++;
        }
    }
    int hasP6Extension=air6seen||visual6seen||combat6seen||achieve6seen||flight6seen||effect6seen;
    if(hasP6Extension && (!legacyBody || legacySize!=sizeof(SaveBlob)))return SAVE_ERR_CANDIDATE;
    if(legacyBody && legacySize==sizeof(SaveBlob)){
        SaveBlob validated6;memcpy(&validated6,legacyBody,sizeof validated6);
        if(P6StationRequired(&validated6)&&!air6seen)return SAVE_ERR_CANDIDATE;
        if(hasP6Extension && (!validated6.hasRun || validated6.protocolRunSave.story))return SAVE_ERR_CANDIDATE;
        if(air6seen && !AirP6CompatibleSave(&air6,&validated6))return SAVE_ERR_CANDIDATE;
        if(flight6seen && (!air6seen || !P6StationLocalCompatible(&air6,&validated6,flight6.floor,(uint32_t)flight6.roomSeed,flight6.region)))return SAVE_ERR_CANDIDATE;
        if(effect6seen && (!air6seen || !P6StationLocalCompatible(&air6,&validated6,effect6.floor,effect6.seed,effect6.region) ||
                           (effect6.role.role&&effect6.role.role!=(uint32_t)validated6.protocolRunSave.role)))return SAVE_ERR_CANDIDATE;
        if(combat6seen && (combat6.floor!=validated6.level || combat6.seed!=(uint32_t)validated6.roomSeed))return SAVE_ERR_CANDIDATE;
        if(achieve6seen && achieve6.witnessArmed && (achieve6.witnessFloor!=validated6.level || achieve6.witnessSeed!=validated6.roomSeed))return SAVE_ERR_CANDIDATE;
        if(visual6seen && (visual6.level!=validated6.level || visual6.seed!=validated6.roomSeed))return SAVE_ERR_CANDIDATE;
    }
    baseKey.gen=savedKey.gen;
    if(p1Seen && (!envHeader || !run || slots<0 || slots>MAX_CONTAINERS || !mapBytes ||
                 !P1KeyEqual(expectedKey,savedKey) || !P1KeyEqual(baseKey,savedKey)))return SAVE_ERR_CANDIDATE;
    if(p1Seen){
        /* The chunk may itself be unaligned, so never cast the mapped bytes. */
        int map[MAP_HEIGHT][MAP_WIDTH];memcpy(map,mapBytes,sizeof map);
        if(!P1WorldValid(items,rows,(const int (*)[MAP_WIDTH])map,slots,hides))return SAVE_ERR_CANDIDATE;
    }
    if(eventFloor && activeFloor && eventFloor!=activeFloor)return SAVE_ERR_EVENT;
    return legacy == 1 && used == (size_t)payloadBytes;
}

int SaveStatusProtected(int status) {
    return status == SAVE_ERR_DUP_CHUNK || status == SAVE_ERR_CANDIDATE || status == SAVE_ERR_SCHEMA || status == SAVE_ERR_EVENT || status == SAVE_ERR_FUTURE_BLOB;
}

int SaveValidateBytes(const void *bytes,size_t length) { return SaveValidateStatus(bytes,length)==1; }
