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
#endif
