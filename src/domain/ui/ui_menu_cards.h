#ifndef CANITY_UI_MENU_CARDS_H
#define CANITY_UI_MENU_CARDS_H
#include "common.h"
#include "ui.h"
#include "system_256.h"
/* Read-only menu visuals. The caller owns all menu and event state. */
unsigned UiMenuTone(unsigned a,unsigned b,int strength);
void UiDrawFacilityCard(RECT card,SysMenuAmbientBeat beat,float strength);
void UiDrawCampaignCard(RECT card);
void UiDrawStoryCard(RECT card,MainMenuAction action);
void DrawSafehousePage(void);
#endif
