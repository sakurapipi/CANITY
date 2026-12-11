#ifndef CANITY_SAVE_STATUS_H
#define CANITY_SAVE_STATUS_H

/* Shared save errors and limits. No dependency on runtime state or SaveBlob. */
#define SAVE_ERR_CAPACITY   (-1)   /* 容量不足（含块数超限） */
#define SAVE_ERR_DUP_CHUNK  (-2)   /* 块表出现重复 ID → 拒绝改写 */
#define SAVE_ERR_PAYLOAD    (-3)   /* 信封/块表/校验和损坏 */
#define SAVE_ERR_CLOUD_CONFLICT (-4) /* Both snapshots preserved; user choice required. */
#define SAVE_ERR_CLOUD_SYNC (-5)     /* Cloud transport/validation failure. */
#define SAVE_ERR_CLOUD_BACKUP (-6)   /* Local snapshot could not be preserved. */
#define SAVE_ERR_SLOT_CHOICE (-52)
#define SAVE_ERR_CANDIDATE (-13) /* Candidate state unsupported or import unsafe; never overwrite. */
#define SAVE_ERR_FUTURE_BLOB (-12) /* SaveBlob requires a newer game. */
#define SAVE_ERR_SCHEMA     (-9)   /* An extension needs a newer version. */
#define SAVE_ERR_RETIRED_STORY (-11) /* Legacy playthrough is awaiting a safe migration. */
#define SAVE_ERR_EVENT      (-10)  /* An event extension payload is invalid. */
#define SAVE_ERR_DELETE_CONFLICT (-8) /* Existing target differs from journal; keep both. */
#define SAVE_ERR_DELETE_TXN (-7) /* Incomplete/corrupt delete journal; original snapshots retained. */
#define SAVE_MAX_FILE_BYTES (16u * 1024u * 1024u)
#define SAVE_MAX_CHUNKS 64

#endif
