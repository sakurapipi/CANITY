#ifndef CANITY_UI_FRAME_STATS_H
#define CANITY_UI_FRAME_STATS_H
void UiDrawFrameStats(void);
#ifndef CANITY_WEB
const char *UiWallPreviewStatus(int wallRoute); /* Last completed wall result. */
#endif

#endif
