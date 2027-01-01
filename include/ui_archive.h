#ifndef CANITY_UI_ARCHIVE_H
#define CANITY_UI_ARCHIVE_H
#include "ui.h"
enum {
    ARCHIVE_MONSTERS = 0,
    ARCHIVE_ROOMS = 1,
    ARCHIVE_EVENTS = 2,
    ARCHIVE_TOOLS = 3,
    ARCHIVE_ROLES = 4,
    ARCHIVE_SUPPLIES = 5,
    ARCHIVE_STORY = 6,
    ARCHIVE_ACHIEVEMENTS = 7,
    ARCHIVE_TAB_COUNT = 8
};
int UiArchiveTab(void);
void UiArchiveOpen(void);
void UiArchiveOrigin(MainMenuAction action);
MainMenuAction UiArchiveOriginAction(void);
void UiArchiveClose(void);
void UiArchiveTick(float dt);
int UiArchivePreviewClick(int x,int y);
int UiArchivePreviewMove(int x);
int UiArchivePreviewDragBegin(int x,int y);
void UiArchivePreviewRelease(void);
int UiArchivePreviewWheel(int x,int y,int direction);
void UiArchiveSetTab(int tab);
int UiArchiveEntryCount(void);
const char* UiArchiveEntryLabel(int index);
int UiArchiveSelection(void);
void UiArchiveSelect(int entry);
MenuGeo UiArchiveGeometry(void);
RECT UiArchiveTabRect(MenuGeo geometry,int tab);
int UiArchiveTabAt(int x,int y);
int UiArchiveRowAt(int x,int y);
int UiArchiveInDetail(int x);
void UiArchiveScrollDetail(int lines);
int UiArchiveDetailButtonAt(int x,int y);
void UiDrawArchivePage(MenuGeo geometry);
int UiArchiveTierKey(int key);
int UiArchiveTierClick(int x,int y);
/* Shared dossier presentation also used by shop, bank and upgrade pages. */
int UiDossierMeasure(const char* text,int width);
int UiDossierText(const char* text,int x,int y,int width,int bottom,unsigned int color);
int UiDossierScrolled(const char* text,int x,int y,int width,int bottom,unsigned color,int skip,int *remaining);
void UiDossierPortrait(int spriteId,RECT box,int identified);
#endif
