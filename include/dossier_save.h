#ifndef CANITY_DOSSIER_SAVE_H
#define CANITY_DOSSIER_SAVE_H
#include "save_carry.h"

/* Dossier persistence owns just this optional sidecar in a caller-owned
   carried directory. The save orchestrator decides whether a live run may
   be captured or an already saved episode must be preserved. */
const unsigned char *SaveDossierFind(const SaveCarryDirectory *dir);
int SaveDossierCapture(SaveCarryDirectory *dir,int captureRun,int keepPendingRun);
#endif
