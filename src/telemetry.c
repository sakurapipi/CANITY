/* Local-only economy observations. Each schema has its own candidate-only
 * basename inside the selected data directory. No cwd/EXE/stock fallback. */
#include "common.h"
#include "telemetry.h"
#include "plan20_ledger.h"

#define TELEM_FILE "canity-plan20-runs.csv"
#define TELEM_CAP 500

static int telemetryPath(char *out, size_t cap, const char *base) {
    const char *dir=getenv("CANITY_DATA_DIR");
    if(!dir || !*dir) return 0;
    int n=snprintf(out,cap,"%s/%s",dir,base);
    return n>=0 && (size_t)n<cap;
}

/* Count comparable decisions only, retaining the rarities and anonymous run/floor
   identity for deduplication during analysis. No offer or telemetry leaves the device. */
void TelemetryBootChoice(unsigned uidLo,unsigned uidHi,int floor,const int *offered,int count,int chosen){
    int light=0,scout=0,selected=0;
    if(!offered || count<=0 || count>3 || floor<=0)return;
    for(int k=0;k<count;k++){
        light|=offered[k]==1;scout|=offered[k]==9;selected|=offered[k]==chosen;
    }
    if(!light || !scout || !selected || chosen<0)return;
    char path[MAX_PATH+64];
    if(!telemetryPath(path,sizeof path,"canity_p5_boot_choices.csv"))return;
    FILE *f=fopen(path,"ab+");if(!f)return;
    if(fseek(f,0,SEEK_END)){fclose(f);return;}
    long size=ftell(f);if(size<0 || size>512*1024){fclose(f);return;}
    if(!size)fputs("run_lo,run_hi,floor,light_rarity,scout_rarity,selected_id\n",f);
    fprintf(f,"%u,%u,%d,0,1,%d\n",uidLo,uidHi,floor,chosen);
    fclose(f);
}

void TelemetryRunEnd(int level, int banked, int carried,
                     int survived, float seconds, int caught) {
    char path[MAX_PATH+64];
    if(!telemetryPath(path,sizeof path,TELEM_FILE)) return;
    FILE *f=fopen(path,"ab+");
    if(!f)return;
    if(fseek(f,0,SEEK_END)){fclose(f);return;}
    long len=ftell(f);
    if(len<0 || len>(long)TELEM_CAP*256L){fclose(f);return;}
    /* Separate bounded legacy-format experiment log; never rotate, rename or
     * remove any file. Stop rather than risk damaging old installations. */
    int lines=0,ch;
    rewind(f);
    while(lines<=TELEM_CAP && (ch=fgetc(f))!=EOF)if(ch=='\n')++lines;
    if(ferror(f) || lines>TELEM_CAP || fseek(f,0,SEEK_END)){fclose(f);return;}
    if(!len)fputs("level,banked,carried,survived,seconds,caught\n",f);
    fprintf(f,"%d,%d,%d,%d,%.1f,%d\n",
            level,banked,carried,survived,(double)seconds,caught);
    fclose(f);
}

/* A separate schema: never put new fields under an existing runs.csv header.
 * Human reports distinguish gross returned money from true net bank growth.
 * Keep at most 2 MiB and fail silently if the player's selected data directory
 * is unavailable; never redirect candidate analytics into a different profile. */
void TelemetryPlan20Settle(const P20LedgerState *s, P20ShadowInput i, P20ShadowResult o,
                           int bankBefore,int bankAfter,int endingBonus,int sealAward,
                           int floor,int mode,int role,int tier,int seed,float seconds){
    if(!s)return;
    char path[MAX_PATH+64], net[32]="";
    if(!telemetryPath(path,sizeof path,"canity_plan20_settlements.csv"))return;
    if(s->known)snprintf(net,sizeof(net),"%lld",(long long)bankAfter-s->bankStart);
    FILE *f=fopen(path,"ab+"); if(!f)return;
    if(fseek(f,0,SEEK_END)!=0){fclose(f);return;}
    long pos=ftell(f); if(pos<0 || pos>=2*1024*1024){fclose(f);return;}
    if(!pos)fputs("ledger_schema,mode,role,room_seed,last_floor,tier,survived,game_seconds,"
        "start_observed,bank_start,bank_before_settlement,bank_after,bank_net_since_start,"
        "opening_principal,closing_cash,bank_history_peak,positive_cash_profit,principal_returned,"
        "cash_credits_including_recoveries,cash_purchases,stolen,bank_purchases,counters_saturated,"
        "performance,depth,contract,skill,carry_ratio,ending_bonus,sealed_base_at_end,sealed_bonus_at_end,"
        "separate_seal_award,A_wallet_credit_before_bank_cap,A_actual_bank_credit_all,"
        "B_shadow_wallet_credit_before_bank_cap,C_stress_only_wallet_credit_before_bank_cap\n",f);
    fprintf(f,"1,%d,%d,%d,%d,%d,%d,%.3f,%d,%d,%d,%d,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,"
        "%.6f,%.6f,%.6f,%.6f,%.6f,%d,%d,%d,%d,%d,%lld,%d,%d\n",
        mode,role,seed,floor,tier,!!i.survived,(double)seconds,s->known,s->bankStart,
        bankBefore,bankAfter,net,i.principal,i.wallet,i.histPeak,o.rawProfit,o.principalReturned,
        s->cashFromPlay,s->cashSpent,s->cashStolen,s->bankSpent,s->countersSaturated,
        (double)i.performance,(double)i.depth,(double)i.contract,(double)i.skill,(double)o.carriedRatio,
        endingBonus,s->sealedBase,s->sealedBonus,sealAward,i.actualBaseGain,
        (long long)bankAfter-bankBefore,o.b,o.c);
    fclose(f);
}

void TelemetryFloorRecord256(unsigned uidLo, unsigned uidHi, int level, int floorSeed,
                             int survived, int extracted, int carryGoldNow, int stagedBonus,
                             int ordinaryFuses, int unlockedFuses, int directSupplies,
                             int minRouteSteps, float floorSeconds, float sanityEnd,
                             float batteryEnd, int noDamage, int noSpotted, int noLight) {
    char path[MAX_PATH + 64];
    if (!telemetryPath(path, sizeof path, "canity_256_floor_stats.csv")) return;
    FILE *f = fopen(path, "ab+");
    if (!f) return;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return; }
    long pos = ftell(f);
    if (pos < 0 || pos >= 2 * 1024 * 1024) { fclose(f); return; }
    if (!pos) {
        fputs("schema,run_uid,floor,floor_seed,survived,extracted,carry_gold,staged_bonus,"
              "ordinary_fuses,unlocked_fuses,direct_supplies,min_route_steps,"
              "floor_seconds,sanity_end,battery_end,no_damage,no_spotted,no_light\n", f);
    }
    fprintf(f, "256rc1,%08x%08x,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f,%d,%d,%d\n",
            uidHi, uidLo, level, floorSeed, !!survived, !!extracted, carryGoldNow, stagedBonus,
            ordinaryFuses, unlockedFuses, directSupplies, minRouteSteps,
            (double)(isfinite(floorSeconds) ? floorSeconds : 0.f),
            (double)(isfinite(sanityEnd) ? sanityEnd : 0.f),
            (double)(isfinite(batteryEnd) ? batteryEnd : 0.f),
            !!noDamage, !!noSpotted, !!noLight);
    fclose(f);
}
