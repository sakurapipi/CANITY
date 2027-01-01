#ifndef CANITY_COOP_SESSION_H
#define CANITY_COOP_SESSION_H

#include "coop/coop_types.h"

/* Global authoritative coop world container (inactive in single-player). */
CoopWorldState *CoopWorld(void);
int CoopIsActive(void);

/* Session & lobby management (section 02 & 09.2). */
void SnapshotSingleGlobals(void);
int CoopObjectivesReady(void);
void CoopSessionReset(void);
int  CoopSessionCreate(CoopMode mode, CoopTier tier, int maxPlayers, unsigned int seed);
int  CoopSessionJoinSeat(int preferredSlot, const char *name, int role, int principalIndex);
int  CoopSessionLeaveSeat(int pid);

/* Rule change invalidates all ready flags and bumps configVersion.
 * Role/principal change invalidates only that player's ready flag. */
int  CoopSessionSetPublicRules(int actorPid, CoopMode mode, CoopTier tier, int maxPlayers);
int  CoopSessionSetPlayerConfig(int pid, int role, int principalIndex);
int  CoopSessionSetReady(int pid, int ready, unsigned int expectedConfigVersion);
int  CoopSessionAllReady(void);

/* Player context isolation bridge (maps CoopPlayerState[pid] <-> legacy globals).
 * Allows gradual migration of existing 190 C99 modules without cross-player pollution. */
void CoopBindPlayerContext(int pid);
void CoopCommitPlayerContext(int pid);
void CoopSyncLocalViewToEngine(void);

/* Pure input frame helpers (keyboard/mouse never touch gameplay rules directly). */
enum { CK_RESCUE,CK_DRAG,CK_AGREE,CK_RECALL,CK_SEAL,CK_VOICE,CK_MUTE,CK_NEXT,CK_LEAVE,CK_TOTAL };
int CoopKey(int action);
int CoopRebind(int action,int key);
const char *CoopKeyLabel(int action);
float CoopLeaveProgress(void);
void CoopInputRecordLook(float yaw,float pitch);
void CoopInputConsumeLook(CoopInputFrame *frame);
void CoopInputClear(CoopInputFrame *frame);
void CoopInputSampleDesktop(CoopInputFrame *out, unsigned int seq, float dt);

/* Idempotent transaction ledger & shared loot distribution (section 08). */
int  CoopTxExists(int floor, CoopTxKind kind, int objectId, int subSlot, int beneficiaryPid);
int  CoopTxCommit(int floor, CoopTxKind kind, int objectId, int subSlot,
                  unsigned int opSeq, int beneficiaryPid, int amount);
void CoopEconomyAddSharedGold(int rawGold);
int  CoopEconomyGrantFloorClear(int floor, int baseFloorGold, unsigned int opSeq);
int  CoopCrateTryClaim(int pid, int crateIdx, int *outHasPhysicalLoot);
void CoopCrateTickClaims(float dt);

#endif /* CANITY_COOP_SESSION_H */
