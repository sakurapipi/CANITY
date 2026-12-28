#ifndef CANITY_DOSSIER_WIRE_H
#define CANITY_DOSSIER_WIRE_H
/* Optional profile/floor sidecar. All fields use unsigned LE32; zero is
   unknown, never an inferred old-format encounter. Kept outside SaveBlob. */
#define DOSSIER_TYPES 7
#define DOSSIER_ACTOR_BITS 0x7ffu
#define DOSSIER_PROFILE_WORDS (DOSSIER_TYPES*4)
#define DOSSIER_WIRE_WORDS (DOSSIER_PROFILE_WORDS+7)
#define DOSSIER_WIRE_BYTES (DOSSIER_WIRE_WORDS*4)
static inline unsigned DossierWireRead(const unsigned char *p) {
    return (unsigned)p[0] | ((unsigned)p[1]<<8) | ((unsigned)p[2]<<16) | ((unsigned)p[3]<<24);
}
static inline void DossierWireWrite(unsigned char *p,unsigned v) {
    p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);
}
static inline int DossierWireValid(const void *raw,unsigned len) {
    if (!raw || len!=DOSSIER_WIRE_BYTES) return 0;
    const unsigned char *p=raw;
    for (unsigned i=0;i<DOSSIER_TYPES;i++,p+=16)
        if ((DossierWireRead(p)&~15u) || DossierWireRead(p+4)>0x7fffffffu ||
            DossierWireRead(p+8)>0x7fffffffu || (DossierWireRead(p+12)&~0x3fffffffu)) return 0;
    unsigned floor=DossierWireRead(p+8), active=DossierWireRead(p+12);
    unsigned engaged=DossierWireRead(p+16), caught=DossierWireRead(p+20), countered=DossierWireRead(p+24);
    if ((active&~DOSSIER_ACTOR_BITS) || (engaged&~active) || (caught&~active) || (countered&~active) ||
        floor>0x7fffffffu || (!floor && (active || DossierWireRead(p) || DossierWireRead(p+4)))) return 0;
    return 1;
}
void Sys256DossierExport(unsigned char out[DOSSIER_WIRE_BYTES],int captureRun);
void Sys256DossierImportProfile(const unsigned char *bytes);
void Sys256DossierImportLive(const unsigned char *bytes);
#endif
