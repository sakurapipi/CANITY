#ifndef CANITY_UI_FRAME_STATS_H
#define CANITY_UI_FRAME_STATS_H
void UiDrawFrameStats(void);
#ifndef CANITY_WEB
typedef struct { const char *text; unsigned color; } UiWallDiagnostic;
/* Distinguishes a committed GPU result from a GPU dispatch or a CPU replay. */
UiWallDiagnostic UiWallPreviewStatus(int wallRoute,int disposition);
#endif

#endif
