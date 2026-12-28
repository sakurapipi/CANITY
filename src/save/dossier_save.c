#include "dossier_save.h"
#include "dossier_wire.h"
#include "save_format.h"
#include <stdlib.h>
#include <string.h>

/* Validate borrowed bytes before exposing them to restore. Like the other
   carried chunks, the directory retains ownership through subsequent writes. */
const unsigned char *SaveDossierFind(const SaveCarryDirectory *dir) {
    for(int i=0;i<dir->count;i++) {
        const SaveCarryChunk *c=&dir->chunks[i];
        if(c->id==SC_DOSSIER_256 && c->schema==1 && DossierWireValid(c->data,c->size))
            return c->data;
    }
    return NULL;
}
int SaveDossierCapture(SaveCarryDirectory *dir,int captureRun,int keepPendingRun) {
    unsigned char data[DOSSIER_WIRE_BYTES];
    int index=-1, legacy=0;
    for(int i=0;i<dir->count;i++) {
        if(dir->chunks[i].id==SC_DOSSIER_256)index=i;
        if(dir->chunks[i].id==SC_LEGACY29)legacy=1;
    }
    if(index>=0 && dir->chunks[index].schema!=1)return 0;
    Sys256DossierExport(data,!keepPendingRun && captureRun);
    if(keepPendingRun && index>=0) {
        const unsigned char *old=SaveDossierFind(dir);
        if(old)memcpy(data+DOSSIER_PROFILE_WORDS*4,old+DOSSIER_PROFILE_WORDS*4,
                      DOSSIER_WIRE_BYTES-DOSSIER_PROFILE_WORDS*4);
    }
    /* A legacy profile without real evidence does not need a new chunk. */
    int needed=0;
    for(int i=0;i<DOSSIER_PROFILE_WORDS*4;i++) needed|=data[i]!=0;
    if(!needed && index<0)return 1;
    if(index<0 && dir->count+!legacy>=SAVE_MAX_CHUNKS)return 0;
    unsigned char *copy=malloc(sizeof data);
    if(!copy)return 0;
    memcpy(copy,data,sizeof data);
    if(index<0)index=dir->count++;
    else free(dir->chunks[index].data);
    dir->chunks[index]=(SaveCarryChunk){SC_DOSSIER_256,1,sizeof data,copy};
    return 1;
}
