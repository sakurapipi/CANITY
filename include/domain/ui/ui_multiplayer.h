#ifndef CANITY_UI_MULTIPLAYER_H
#define CANITY_UI_MULTIPLAYER_H

/* CANITY 2.6.0 Connection (C2 LAN)
 * Dark-violet industrial multiplayer UI state machine (mouse + keyboard + EN/ZH):
 *   1. Hub (LAN / Online[C3] / Reconnect when available)
 *   2. LAN Browser (Create / Auto-discovery list / Refresh / IP:Port + Password direct join)
 *   3. Create & Rule Settings (Normal 8F / Endless + first warning / Tier I-IV / 2-4 players)
 *   4. Lobby (4 character portrait stands / Tier + P/18 pressure / Role / Stake / Ready / 5s start)
 *   5. Dedicated Role Picker (00-03 all unlocked for trial / preview / 3 resources + active + coop)
 *   6. Rule Details Overlay (Tier multipliers, death refunds, 120s disconnect, map verify) */

void UiMultiplayerOpen(void);
void UiMultiplayerCloseToMainMenu(void);
void UiMultiplayerDraw(void);
void UiMultiplayerMouseMove(int mx, int my);
void UiMultiplayerMouseClick(int mx, int my);
void UiMultiplayerMouseWheel(int delta);
void UiMultiplayerKeyDown(int vk, int repeat);
void UiMultiplayerChar(unsigned int ch);
int  UiMultiplayerTextInputActive(void);

#endif /* CANITY_UI_MULTIPLAYER_H */
