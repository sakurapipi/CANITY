#ifndef CANITY_AUDIO_BANK_H
#define CANITY_AUDIO_BANK_H
/* Main thread initializes once. All clip storage outlives endpoint resets. */
#define CANITY_BANK_RATE 22050
void AudioBankPrepare(void);
int AudioBankLookup(int id,const short **samples,int *frames);
#endif
