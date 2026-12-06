#ifndef CANITY_PLAN20_PROTOTYPES_H
#define CANITY_PLAN20_PROTOTYPES_H
/* Lab-only: one variable per opt-in run, isolated path required. */
typedef enum {
    P20_OFF=0, P20_GHOST_STEP, P20_SEALED, P20_RESCUE,
    P20_SCAV_120, P20_SCAV_30, P20_SCAV_15, P20_SCAV_8,
    P20_WARDEN_GAP, P20_MIMIC_CUE, P20_WARDEN_CONTROL, P20_FEATURE_COUNT
} Plan20Feature;
#define P20_RESCUE_KEY 0x77 /* F8; F9 remains the layout diagnostic. */
void Plan20PrototypeNewRun(void);
int Plan20PrototypeEnabled(Plan20Feature feature);
int Plan20TrialProfile(Plan20Feature feature);
float Plan20ScavSlowTime(float baseline);
int Plan20WardenGap(float remaining);
void Plan20CancelRescueQuote(void);
int Plan20RescuePress(unsigned now,int repeated);
#endif
