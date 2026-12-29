/* Import only on an explicit decision, before LoadSettings. Never select a
 * live slot in order to inspect an old file. Preserve its exact envelope. */
static int recoveryTargetEmpty(int slot) {
    static const char *const suffix[] = {"", ".bak", ".tmp", ".delete-journal", ".cloud-block"};
    if (SaveBackendCloudBlocked(slot)) return 0;
    for (int i=0; i<SAVE_CAND_COUNT; ++i) {
        char base[MAX_PATH], file[MAX_PATH+32];
        SavePathForSlot(i, slot, base, sizeof base);
        if (!base[0] || strlen(base)>=sizeof base-1) return 0;
        for (unsigned j=0; j<sizeof suffix/sizeof suffix[0]; ++j) {
            snprintf(file,sizeof file,"%s%s",base,suffix[j]);
            if (PlatPathExists(file)!=0) return 0;
        }
    }
    return 1;
}

static int recoverySummary(const unsigned char *data, int size, LegacyLaunchSlot *slot) {
    if (!SaveValidateBytes(data,(size_t)size)) return 0;
    const void *body=data;
    int bytes=size;
    unsigned magic;
    memcpy(&magic,data,sizeof magic);
    if (magic==SAVE_ENVELOPE_MAGIC &&
        !SaveContainerFind(data+sizeof(SaveEnvelope),size-(int)sizeof(SaveEnvelope),
                           SC_LEGACY29,&body,&bytes)) return 0;
    SaveBlob info={0};
    if (bytes<(int)offsetof(SaveBlob,cont) ||
        bytes>(int)sizeof info) return 0;
    memcpy(&info,body,(size_t)bytes);
    if ((unsigned)info.hasRun>1 ||
        (info.hasRun && info.level<1)) return 0;
    slot->version=info.version;
    slot->level=info.hasRun ? info.level : info.bestLevel;
    slot->hasRun=info.hasRun;
    slot->gold=info.hasRun?info.carryGold:0;
    slot->bank=info.bankGoldSave;
    return 1;
}

static int recoveryInstall(const LegacyLaunchSlot *slot, const unsigned char *data, int length) {
    char base[MAX_PATH];
    SavePathForSlot(0,slot->to,base,sizeof base);
    if (!recoveryTargetEmpty(slot->to) ||
        SaveBackendKeepSnapshot(base,"legacy-253",data,(size_t)length,NULL,0)) return 0;
    /* Unlike normal saves, commit must never replace a competing save. */
    return recoveryTargetEmpty(slot->to) && !PlatPublishNewFile(base,data,length);
}

int SaveBackendRecover253(int manual, LegacyLaunchOffer offer) {
    const char *local=getenv("LOCALAPPDATA"), *dest=getenv("CANITY_DATA_DIR");
    const char *automatic=getenv("CANITY_DATA_DIR_AUTO");
    if (!offer || !local || !*local || !dest || !*dest || !automatic ||
        strcmp(automatic,"1") || SaveUsesPreviewProfile() ||
        strlen(local)>MAX_PATH-64 || strlen(dest)>MAX_PATH-64) return LEGACY_IMPORT_NONE;
    int result=LEGACY_IMPORT_NONE, imported=0;
    for (int i=0;i<SAVE_SLOTS;++i) {
        char path[MAX_PATH], marker[MAX_PATH];
        LegacyLaunchSlot slot={.from=i,.to=-1};
        snprintf(path,sizeof path,"%s\\CANITY-2.53-Local\\canity%d.sav",local,i);
        if (PlatPathExists(path)==0) {
            strcat(path,".bak");
            if (PlatPathExists(path)==0) continue;
            slot.backup=1;
        }
        slot.stamp=PlatFileTime(path);
        int n=PlatFileSize(path);
        if (n<8 || n>(int)SAVE_MAX_FILE_BYTES) {result=LEGACY_IMPORT_UNREADABLE;continue;}
        unsigned char *data=malloc((size_t)n+1);
        if (!data) return LEGACY_IMPORT_FAILED;
        if (SaveBackendRead(path,data,(size_t)n+1)!=n || !recoverySummary(data,n,&slot)) {
            free(data);result=LEGACY_IMPORT_UNREADABLE;continue;
        }
        snprintf(marker,sizeof marker,"%s\\legacy253-%d-%08x-%d.seen",dest,i,SaveFnv1a(data,n),n);
        if (PlatPathExists(marker)!=0) {
            char state=0;
            if (!manual || (SaveBackendRead(marker,&state,1)==1 && state=='1')) {
                free(data);result=LEGACY_IMPORT_SKIPPED;continue;
            }
        }
        for (int j=0;j<SAVE_SLOTS;++j) {
            int candidate=(i+j)%SAVE_SLOTS;
            if (recoveryTargetEmpty(candidate)) {slot.to=candidate;break;}
        }
        if (slot.to<0) {
            /* A full profile still deserves an explanation once. A separate
             * receipt leaves the offer available when a slot becomes free. */
            char notice[MAX_PATH+8];
            snprintf(notice,sizeof notice,"%s.full",marker);
            free(data);
            if (!manual && PlatPathExists(notice)!=0) return imported?LEGACY_IMPORT_SAVED:LEGACY_IMPORT_SKIPPED;
            if (!manual) PlatWriteFileExclusive(notice,"1",1);
            return imported?LEGACY_IMPORT_SAVED:LEGACY_IMPORT_FULL;
        }
        int choice=offer(&slot);
        if (choice>0 && !recoveryInstall(&slot,data,n)) {
            free(data);return LEGACY_IMPORT_FAILED;
        }
        free(data);
        if (choice<0) return imported?LEGACY_IMPORT_SAVED:LEGACY_IMPORT_SKIPPED;
        if (!choice && manual) continue;
        if (choice>0) SaveBackendWrite(marker,"1",1);
        else PlatWriteFileExclusive(marker,"0",1);
        if (choice>0) {imported=1;continue;}
        result=LEGACY_IMPORT_SKIPPED;
    }
    return imported?LEGACY_IMPORT_SAVED:result;
}
