#include "network/peer_bridge.h"
/* CANITY 2.6.0 Connection (C2 LAN)
 * Isolated LAN coop profile (1,500G initial bank) and host checkpoint storage.
 * Strictly separated from single-player save, bank, permanent skills, and training. */

#include "network/net_lan.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#define CANITY_WINDOWS_HEADERS_ONLY
#include "common.h"
#undef CANITY_WINDOWS_HEADERS_ONLY

#define COOP_LAN_PROFILE_MAGIC    0x434C5032u /* "CLP2" */
#define COOP_LAN_CHECKPOINT_MAGIC 0x434C4332u /* "CLC2" */
#define COOP_LAN_SAVE_VER         1u

static void BuildLanSavePath(const char *leaf, char *out, size_t cap) {
    const char *dir = getenv("CANITY_DATA_DIR");
    if (dir && dir[0]) {
        snprintf(out, cap, "%s\\%s", dir, leaf);
    } else {
        snprintf(out, cap, "%s", leaf);
    }
}

static void InitDefaultProfile(CoopLanProfile *p) {
    memset(p, 0, sizeof(*p));
    p->magic = COOP_LAN_PROFILE_MAGIC;
    p->version = COOP_LAN_SAVE_VER;
    p->bankGold = COOP_START_BANK_GOLD; /* 1,500G isolated fresh LAN fund */
    p->preferredRole = 0;
    p->preferredPrincipal = 0;
    p->endlessWarned = 0;
    const char *user = getenv("USERNAME");
    if (user && user[0]) {
        snprintf(p->playerName, sizeof(p->playerName), "%.20s", user);
    } else {
        snprintf(p->playerName, sizeof(p->playerName), "AGENT");
    }
}

void CoopLanSaveLoadProfile(CoopLanProfile *out) {
    if (!out) return;
    InitDefaultProfile(out);
    char path[512];
    BuildLanSavePath((FriendMode()?"coop_friends_profile.dat":"coop_lan_profile.dat"), path, sizeof(path));
    FILE *f = fopen(path, "rb");
    if (!f) return;
    CoopLanProfile tmp;
    size_t n = fread(&tmp, 1, sizeof(tmp), f);
    fclose(f);
    if (n != sizeof(tmp) || tmp.magic != COOP_LAN_PROFILE_MAGIC || tmp.version != COOP_LAN_SAVE_VER) {
        return;
    }
    if (tmp.bankGold < 0) tmp.bankGold = 0;
    if (tmp.preferredRole < 0 || tmp.preferredRole > 3) tmp.preferredRole = 0;
    if (tmp.preferredPrincipal < 0 || tmp.preferredPrincipal > 5) tmp.preferredPrincipal = 0;
    tmp.playerName[NET_NAME_MAX - 1] = '\0';
    tmp.resume.hostAddr[31] = '\0';
    tmp.resume.roomName[NET_NAME_MAX - 1] = '\0';
    if (!tmp.playerName[0]) snprintf(tmp.playerName, sizeof(tmp.playerName), "AGENT");
    *out = tmp;
}

int CoopLanSaveWriteProfile(const CoopLanProfile *p) {
    if (!p) return 0;
    char path[512], tmpPath[532];
    BuildLanSavePath((FriendMode()?"coop_friends_profile.dat":"coop_lan_profile.dat"), path, sizeof(path));
    snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", path);
    FILE *f = fopen(tmpPath, "wb");
    if (!f) return 0;
    CoopLanProfile copy = *p;
    copy.magic = COOP_LAN_PROFILE_MAGIC;
    copy.version = COOP_LAN_SAVE_VER;
    size_t n = fwrite(&copy, 1, sizeof(copy), f);
    int closeError=fclose(f);
    if (closeError || n != sizeof(copy)) {
        remove(tmpPath);
        return 0;
    }
    if(MoveFileExA(tmpPath,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return 1;
    remove(tmpPath);return 0;
}

void CoopLanSaveClearResume(CoopLanProfile *p) {
    if (!p) return;
    memset(&p->resume, 0, sizeof(p->resume));
    CoopLanSaveWriteProfile(p);
}

void CoopLanSaveLoadCheckpoint(CoopLanCheckpoint *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    char path[512];
    BuildLanSavePath((FriendMode()?"coop_friends_checkpoint.dat":"coop_lan_checkpoint.dat"), path, sizeof(path));
    FILE *f = fopen(path, "rb");
    if (!f) return;
    CoopLanCheckpoint tmp;
    size_t n = fread(&tmp, 1, sizeof(tmp), f);
    fclose(f);
    if (n != sizeof(tmp) || tmp.magic != COOP_LAN_CHECKPOINT_MAGIC || tmp.version != COOP_LAN_SAVE_VER) {
        return;
    }
    tmp.roomName[NET_NAME_MAX - 1] = '\0';
    *out = tmp;
}

int CoopLanSaveWriteCheckpoint(const CoopLanCheckpoint *cp) {
    if (!cp) return 0;
    char path[512], tmpPath[532];
    BuildLanSavePath((FriendMode()?"coop_friends_checkpoint.dat":"coop_lan_checkpoint.dat"), path, sizeof(path));
    snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", path);
    FILE *f = fopen(tmpPath, "wb");
    if (!f) return 0;
    CoopLanCheckpoint copy = *cp;
    copy.magic = COOP_LAN_CHECKPOINT_MAGIC;
    copy.version = COOP_LAN_SAVE_VER;
    size_t n = fwrite(&copy, 1, sizeof(copy), f);
    int closed=fclose(f);
    if (closed || n != sizeof(copy)) {
        remove(tmpPath);
        return 0;
    }
    if(MoveFileExA(tmpPath,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return 1;
    remove(tmpPath);return 0;
}

void CoopLanSaveClearCheckpoint(void) {
    char path[512];
    BuildLanSavePath((FriendMode()?"coop_friends_checkpoint.dat":"coop_lan_checkpoint.dat"), path, sizeof(path));
    remove(path);
}
