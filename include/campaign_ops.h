#ifndef CANITY_CAMPAIGN_OPS_H
#define CANITY_CAMPAIGN_OPS_H
/* The props' ordinary searched flags are the disk representation; no new save format. */
void CampaignOpsPlace(void);
int CampaignOpsPresent(void);
int CampaignOpsStarCount(void);
int CampaignOpAtProp(int prop);
const char *CampaignOpLabel(int prop);
const char *CampaignOpNext(void);
int CampaignOpUse(int prop);
int CampaignOpsExitReady(void);
float CampaignOpSeconds(int prop);
void CampaignOpsTick(float dt);
int CampaignBlackboxRelayPowered(void);
float CampaignAmbientMulAt(float x,float y);
float CampaignBatteryMulAt(float x,float y);
float CampaignHazardSanityAt(float x,float y,int flashlight);
float CampaignArchiveNoiseMul(void);
int CampaignTaskAssets(void);
int CampaignTaskPressureGold(void);
#endif
