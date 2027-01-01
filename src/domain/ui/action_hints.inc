/* Interaction, charge and calibration share the HUD bar layout. */
static void DrawHudInteractionHints(const HudBarLayout* layout) {
    const int barW = layout->barW;
    const int barH = layout->barH;
    const int labelX = layout->labelX;
    const int barX = layout->barX;
    const int rowGap = layout->rowGap;
    const int y1 = layout->y1;
    const int y2 = layout->y2;
    (void)barW; (void)barH; (void)labelX; (void)barX;
    (void)rowGap; (void)y1; (void)y2;
    /* v3.0：**武器行已删除** */

    /* ==================================================================
     * 2026-11-06（用户实测）：**被蛛网缠住时的屏内倒计时**
     * ------------------------------------------------------------------
     * 用户原话：「你要保证那个倒计时跟那个每次减 0.5 秒是同步的，
     *           不然我好不容易戳到只剩 1 秒钟，我还要再等就很烦」。
     *
     * 做法：屏幕上直接显示**同一个时间源**（ControlTimeLeft），
     * 每次戳下去数字立刻掉 0.5 —— 看到的和判定的永远是同一个值。
     * 同时显示"还要按/还要等"，让玩家知道是被卡住了还是在推进。
     * ================================================================ */
    {
        /* 原型在 control_effect.h，这里不要再写（会撞类型） */
        if (currentState == STATE_PLAYING && ControlActive() &&
            ControlCurrent() == CTRL_SPIDER_WEB) {
            const ControlTimerView timer = ControlReadTimer();
            float t = timer.secondsLeft;
            static char wbuf[64];
            int atFloor = !timer.canShorten;
            if (atFloor)
                snprintf(wbuf, sizeof(wbuf), "%s  %.1fs",
                         (g_lang == LANG_ZH) ? "只能等" : "WAIT", (double)t);
            else
                snprintf(wbuf, sizeof(wbuf), "%s %s  %.1fs",
                         (g_lang == LANG_ZH) ? "连按" : "MASH",
                         VkName(g_bindings[ACT_DODGE]), (double)t);
            {
                const int right=HudCaptionRight(),width=right-UIS(20),y=winH/2-UIS(64);
                const unsigned col=atFloor?0x00A0A0A0u:0x00FFE060u;
                const HudCaption timerLine=HudFitCaption(wbuf,width,HudScale());
                HudPaintCaption(HudCaptionCenteredX(timerLine.width,right),y,wbuf,timerLine,col);
                if(qteHint){
                    char detail[96];snprintf(detail,sizeof detail,"%s",atFloor
                        ? Tr("THE WEB WILL WEAR OFF","蛛网将自行消散")
                        : Tr("QUICK PRESSES SHORTEN THE WEB","快速连按可缩短束缚"));
                    const HudCaption caption=HudFitCaption(detail,width,HudCaptionScale());
                    const int x=HudCaptionCenteredX(caption.width,right),pad=UIS(6);
                    const int top=y-caption.height-UIS(8);
                    BlendRectWin(x-pad,top-UIS(3),x+caption.width+pad,top+caption.height+UIS(3),UI_BG_PANEL,.90f);
                    HudPaintCaption(x,top,detail,caption,col);
                }
            }
        }
    }

    if(CircuitSurge()>0){
        /* Local arc only, no full-screen strobe. */
        int x=winW/2,y=winH/2;
        for(int k=0;k<7;k++){
            float a=k*.8976f+.4f;
            int r=UIS(18)+(int)(UIS(34)*(1-CircuitSurge()));
            int u=x+(int)(cosf(a)*r),v=y+(int)(sinf(a)*r);
            BlendRectWin(u,v,u+UIS(3),v+UIS(4),0xffdb86,CircuitSurge());
        }
    }
    /* 交互提示 + 长按进度 */
    int roomDevice=(hoverKind==4 && RoomThemeIsCurrent(hoverIndex)) ||
        (hoverKind==3 && hoverIndex>=0 && hoverIndex<roomPropCount && RoomPropIsControl(roomProps[hoverIndex].kind));
    if (hoverKind != 0 && hoverKind!=INTERACT_STORY_DEVICE && !roomDevice) {
        char pbuf[192];   /* 2026-11-06：舱门门槛文案最长（含数字）要 96 字节，64 会溢出 */
        /* v2.7：提示要用当前绑定，改过键之后写死 E 就是骗人 */
        if(hoverKind==3 && campaignMode && CampaignOpLabel(hoverIndex))
            snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  %s","长按 %s  %s"),VkName(g_bindings[ACT_INTERACT]),CampaignOpLabel(hoverIndex));
        else if (hoverKind == 1) {
            if(CanityRules256Active()&&hoverIndex>=0&&hoverIndex<containerCount){
                int locked=containers[hoverIndex].locked;
                if(SpatialCabinetTiers(&containers[hoverIndex]))
                    snprintf(pbuf,sizeof pbuf,containers[hoverIndex].lockCode!=CABINET_TOP_SEARCHED?
                        Tr("HOLD %s  SEARCH UPPER DRAWER","按住 %s 搜索上层"):
                        Tr("HOLD %s  SEARCH LOWER DRAWER","按住 %s 搜索下层"),VkName(g_bindings[ACT_INTERACT]));
                else snprintf(pbuf,sizeof pbuf,locked?Tr("PRESS %s  UNLOCK %s","按 %s 开锁：%s"):Tr("HOLD %s  SEARCH %s","长按 %s 搜索：%s"),
                         VkName(g_bindings[ACT_INTERACT]),Hud256ContainerName(hoverIndex));
            }else snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  SEARCH","长按 %s 搜索"),VkName(g_bindings[ACT_INTERACT]));
        }
        else if (hoverKind == 4) {
            /* AD-46：舱门提示**独占一行**，不和时间/搜索提示抢坐标 */
            char why[96];
            if (HatchGateCheck(hoverIndex, why, (int)sizeof(why)))
                snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  %s","长按 %s  %s"),VkName(g_bindings[ACT_INTERACT]),HatchTitle(hoverIndex));
            else
                sprintf(pbuf, "%s  -  %s", HatchTitle(hoverIndex), why);
        }
        else if (hoverKind == 3 && hoverIndex>=0 && hoverIndex<roomPropCount &&
                 RoomPropIsControl(roomProps[hoverIndex].kind)) {
            snprintf(pbuf,sizeof(pbuf),"%s  %s",VkName(g_bindings[ACT_INTERACT]),RoomThemeFixtureLine(hoverIndex));
        }
        else if (hoverKind == 3) {
            /* 2026-11-06：家具可以搜（货架 3 次 / 木箱堆 2 次 / 控制台 2 次）。
               提示里带上还剩几次 —— 否则玩家不知道"还能不能翻"。 */

            int left = 0;
            if (hoverIndex >= 0 && hoverIndex < MAX_ROOM_PROPS)
                left = roomProps[hoverIndex].searchLeft;
            const char* action=(hoverIndex>=0 && hoverIndex<roomPropCount && roomProps[hoverIndex].kind>=ROOMPROP_THEME_FIRST)?Tr("INSPECT DEVICE","检修装置"):Tr("SEARCH","搜查");
            if(CanityRules256Active()&&hoverIndex>=0&&hoverIndex<roomPropCount)
                snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  %s %s (%d LEFT)","长按 %s %s：%s（剩%d次）"),
                         VkName(g_bindings[ACT_INTERACT]),action,Hud256FurnitureName(roomProps[hoverIndex].kind),left);
            else snprintf(pbuf,sizeof(pbuf),Tr("HOLD %s  %s  (%d LEFT)","按住%s  %s（剩%d次）"),VkName(g_bindings[ACT_INTERACT]),action,left);
        }
        else if(hoverKind==2 && CircuitIsolated()){
            int mainSwitch=hoverIndex==CIRCUIT_MASTER;
            const char *key=VkName(g_bindings[ACT_INTERACT]);
            int lo=(int)(CircuitLow(hoverIndex)*100+.5f),hi=(int)(CircuitHigh(hoverIndex)*100+.5f);
            if(mainSwitch && !CircuitMasterReady()){
                snprintf(pbuf,sizeof pbuf,Tr("MAIN LOCKED  /  RELAYS %d/3","总闸锁定 / 分闸预压 %d/3"),grid257.done);
            }else if(CircuitCool7(hoverIndex)>0.f){
                snprintf(pbuf,sizeof pbuf,Tr("50%% / OVERLOAD  %.1fs","50%% / 保险过载  %.1f秒"),CircuitCool7(hoverIndex));
            }else if(CircuitNeedsRelease()){
                snprintf(pbuf,sizeof pbuf,Tr("RELEASE %s TO RESET","松开 %s 后重试"),key);
            }else if(CircuitStep7(hoverIndex)>=0){
                int stage=CircuitStep7(hoverIndex);
                if(mainSwitch && holdingNow && CircuitWarmup()<1)
                    snprintf(pbuf,sizeof pbuf,Tr("%d/4  /  WARMING  %d%%","%d/4  /  总闸预热 %d%%"),stage+1,(int)(100*CircuitWarmup()));
                else if(holdingNow && CircuitPressure(hoverIndex)>=CircuitLow(hoverIndex))
                    snprintf(pbuf,sizeof pbuf,Tr("%d%%  /  RELEASE %s NOW","%d%%  /  立即松开 %s"),25*(stage+1),key);
                else snprintf(pbuf,sizeof pbuf,Tr("%d%% > %d%%  /  HOLD %s  /  RELEASE %d-%d%%","%d%% > %d%%  /  按住 %s  /  %d-%d%% 松开"),stage*25,25*(stage+1),key,lo,hi);
            }else if(mainSwitch && !holdingNow && !CircuitBuffered() && fusesHeld>0){
                char use[32];snprintf(use,sizeof use,"%s",key);
                snprintf(pbuf,sizeof pbuf,Tr("MAIN  %s HOLD  /  %s + %s  FUSE -1","总闸 长按 %s / %s + %s 装入保险丝 -1"),
                         use,VkName(g_bindings[ACT_SPRINT]),use);
            }else if(mainSwitch && holdingNow && CircuitWarmup()<1){
                snprintf(pbuf,sizeof pbuf,Tr("WARMING  %d%%  /  KEEP HOLDING","总闸预热 %d%% / 继续按住"),(int)(100*CircuitWarmup()));
            }else{
                float value=CircuitPressure(hoverIndex);
                const char *label=mainSwitch?(CircuitBuffered()?Tr("DAMPED","降噪"):Tr("MAIN","总闸")):Tr("RELAY","分闸");
                if(holdingNow && value>=CircuitLow(hoverIndex))
                    snprintf(pbuf,sizeof pbuf,Tr("%s  /  RELEASE %s NOW","%s / 立即松开 %s"),label,key);
                else snprintf(pbuf,sizeof pbuf,Tr("%s  /  HOLD %s  /  RELEASE %d-%d%%","%s / 按住 %s / %d-%d%% 松开"),label,key,lo,hi);
            }
        }
        else if(grid257.count)
            snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  GRID %d/%d  %s","按住 %s  回路 %d/%d  %s"),
                     VkName(g_bindings[ACT_INTERACT]),hoverIndex+1,grid257.count,
                     fusesHeld?Tr("FUSE -1 / LESS NOISE","保险丝 -1 降低噪声"):Tr("LOUD","高噪声"));
        else if (fusesHeld >= fusesNeeded)
            snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  POWER ON","长按 %s 接通电源"),VkName(g_bindings[ACT_INTERACT]));
        else if(InteractionKnownFinalFuse()>=0 && containers[InteractionKnownFinalFuse()].locked)
            snprintf(pbuf,sizeof pbuf,Tr("LAST FUSE: LOCKED CHEST (%s MAP)","最后一根保险丝：上锁箱子（%s 地图）"),VkName(g_bindings[ACT_MAP]));
        else snprintf(pbuf,sizeof pbuf,Tr("NEED %d MORE FUSE","还差 %d 根保险丝"),fusesNeeded-fusesHeld);

        /* 2026-11-06（用户实测）：舱门的**后果说明**再画一行。
           第一次放在 +UIS(26)，正好压在长按进度条上（截图里叠成一条）。
           进度条占 py+30..py+38，所以这里放到 +UIS(46)，
           顺序读起来也顺：标题 -> 进度条 -> 后果。 */
        if (hoverKind == 4) {

            const char* eff = HatchEffectLine(hoverIndex);
            if (eff && eff[0]) {
                char line[320];snprintf(line,sizeof(line),"%s",eff);
                ClampRowText(line,winW-UIS(24));
                int tw2=HudWidth(line);
                HudText((winW-tw2)/2,winH-UIS(214)+UIS(46),line,0x00E0B050u);
            }
        }

        ClampRowText(pbuf,winW-UIS(24));
        int tw = HudWidth(pbuf);
        int px = (winW - tw) / 2;
        /* 2026-11-05：原来和「拾取 / 藏身」提示同在 winH-150，会叠字。
           往上挪一行，进度条跟着走。 */
        int py = winH - UIS(hoverKind == 4 ? 214 : 182);
        if(hoverKind==2 && CircuitIsolated())
            BlendRectWin(px-UIS(6),py-UIS(4),px+tw+UIS(6),py+UIS(26),0x081113,.86f);
        HudText(px, py, pbuf, (hoverKind == 2 && !grid257.count && fusesHeld < fusesNeeded) ? 0x00C05050u : 0x00E8E8E8u);

        int barW = UIS(240), barH = UIS(8);
        int bx = (winW - barW) / 2;
        int by = py + UIS(30);
        BlendRectWin(bx, by, bx + barW, by + barH, 0x00202020, 0.8f);
        if(hoverKind==2 && CircuitIsolated() && hoverIndex==CIRCUIT_MASTER && !CircuitMasterReady()){
            for(int k=0;k<3;k++){
                int x=bx+k*barW/3;
                BlendRectWin(x+1,by,x+barW/3-1,by+barH,CircuitPanelDone(k)?CircuitWireColor(k):0x563d33,1);
            }
        }else if(hoverKind==2 && CircuitIsolated()){
            float value=CircuitPressure(hoverIndex);
            int cursor=bx+(int)(barW*value);
            int left=bx+(int)(barW*CircuitLow(hoverIndex)),right=bx+(int)(barW*CircuitHigh(hoverIndex));
            BlendRectWin(bx,by,cursor,by+barH,0xb58b56,.90f);
            BlendRectWin(left,by,right,by+barH,0x36ba83,.98f);
            BlendRectWin(right,by,bx+barW,by+barH,0xbf4437,.95f);
            for(int k=0;k<2;k++){
                int edge=k?right:left;
                BlendRectWin(edge-1,by-UIS(2),edge+1,by+barH+UIS(2),0xe6d7ac,.9f);
            }
            BlendRectWin(cursor-UIS(2),by-UIS(4),cursor+UIS(2),by+barH+UIS(4),0xffffff,1);
            if(holdingNow && hoverIndex==CIRCUIT_MASTER && CircuitWarmup()<1)
                BlendRectWin(bx,by+barH+UIS(6),bx+(int)(barW*CircuitWarmup()),by+barH+UIS(9),0xe9b870,1);
        }else if (holdingNow) {
            float f=holdTimer/HeldInteractionSeconds(hoverKind);
            if (f > 1.0f) f = 1.0f;
            BlendRectWin(bx, by, bx + (int)(barW * f), by + barH, 0x00C8E8C8, 0.95f);
        }
        FrameRectWin(bx, by, bx + barW, by + barH, 0x00808080, 0.7f, 1);
    }

    /* v2.6：SAFE ZONE 原来单独占一条带（winH/2+40），会和主题名/武器行抢位置。
       现在并进 FUSES 那一行（见上方的 FUSES 绘制），不再单独画。 */
}

static void DrawHudChargeHints(const HudBarLayout* layout) {
    const int barW = layout->barW;
    const int barH = layout->barH;
    const int labelX = layout->labelX;
    const int barX = layout->barX;
    const int rowGap = layout->rowGap;
    const int y1 = layout->y1;
    const int y2 = layout->y2;
    (void)barW; (void)barH; (void)labelX; (void)barX;
    (void)rowGap; (void)y1; (void)y2;
    /* v3.0：**武器行已删除** */

    /* 蓄力投掷进度条：按住鼠标左键时显示 */
    int mouseFree = (currentState != STATE_PLAYING) || (isMapOpen && mapFullScreen);
    /* 只有选中道具有库存时才显示蓄力条 */
    int hasItem = itemHasStock();   /* v1.18：按当前槽位判断，五种道具都能蓄力 */
    if (isCharging && mouseCharge > 0.0f && !mouseFree && hasItem) {
        int barW = UIS(280), barH = UIS(14);
        int bx = (winW - barW) / 2;
        /* v2.9：上移到 winH/2+48 —— 原来 +100 让百分比落在 420..451，
           正好压住 y=425..456 的武器行（报告 严重 #5）。 */
        int by = winH / 2 + UIS(48);
        /* 背景：深色半透明，带明显边框 */
        BlendRectWin(bx - 2, by - 2, bx + barW + 2, by + barH + 2, 0x00000000, 0.9f);
        BlendRectWin(bx, by, bx + barW, by + barH, 0x00101020, 0.95f);
        /* 填充：蓝→青→红渐变感 */
        unsigned int chargeCol;
        if (mouseCharge < 0.33f) chargeCol = 0x0040E0FFu;
        else if (mouseCharge < 0.66f) chargeCol = 0x0040FF80u;
        else if (mouseCharge < 1.0f) chargeCol = 0x00E0FF40u;
        else chargeCol = 0x00FF4040u;  /* 满蓄力红色警告 */
        BlendRectWin(bx, by, bx + (int)(barW * mouseCharge), by + barH, chargeCol, 1.0f);
        /* 发光边框 */
        FrameRectWin(bx, by, bx + barW, by + barH, chargeCol, 1.0f, 2);
        /* 标签带阴影 */
        /* v3.3 **标签要跟着真实行为走** ——
           试玩实测：「Help 写 THROW: RMB，屏幕上却显示 CHARGING KNOCK，
           松手后背包里的 FLARE 确实被消耗了」。玩家无法判断这一下是扔东西还是敲击。
           现在：手上选了投掷物 → CHARGING THROW；
                 没选（或该槽空）→ CHARGING KNOCK（真的只是敲击）。 */
        {


            int cnt[ITEM_SLOT_COUNT];InventoryCounts(cnt);
            int hasItem = (throwSelected >= 0 && throwSelected < ITEM_SLOT_COUNT && cnt[throwSelected] > 0);
            HudCenter(winW / 2, by - UIS(24),
                              hasItem ? Tr("CHARGING THROW", "投掷蓄力")
                                      : Tr("CHARGING KNOCK", "敲击蓄力"),
                              chargeCol);
        }
        /* 百分比数值 */
        char pct[16];
        sprintf(pct, "%d%%", (int)(mouseCharge * 100));
        HudCenter(winW / 2, by + barH + UIS(6), pct, 0x00FFFFFFu);
    }

    /* v3.0：**大招提示** —— 拿到之后在 HUD 上告诉玩家「按 Q」 */
    {


        if (runUltimate >= 0 && currentState == STATE_PLAYING) {
            const InRunDef *def=runUltimate<INRUN_COUNT?&inRunDefs[runUltimate]:NULL;
            const char *nm=def?Tr(def->name,def->nameZh):"?";
            char ub[80];
            if(!ultUsed)snprintf(ub,sizeof ub,"%s: %s",VkName(g_bindings[ACT_SWING]),nm);
            else snprintf(ub,sizeof ub,Tr("%s USED","%s 已用"),nm);
            /* Dock below the inventory when possible. Lower backing resolutions
               enlarge its window footprint; use the free middle-bottom lane then. */
            const int bottom=winH-UIS(14);
            const int above=winH-UIS(120)+2*HudCaptionHeight(HudScale())+UIS(8);
            const int scale=HudCaptionScale(),stacked=bottom-HudCaptionHeight(scale)>=above+UIS(3);
            const int right=stacked?winW-UIS(24):winW*2/3-UIS(20);
            const HudCaption caption=HudFitCaption(ub,winW/3-UIS(24),scale);
            HudPaintCaption(right-caption.width,bottom-caption.height,ub,caption,
                            ultUsed?UI_INK_DIM:UI_ACCENT);
        }
    }
}

static void DrawHudCalibrationHints(const HudBarLayout* layout) {
    const int barW = layout->barW;
    const int barH = layout->barH;
    const int labelX = layout->labelX;
    const int barX = layout->barX;
    const int rowGap = layout->rowGap;
    const int y1 = layout->y1;
    const int y2 = layout->y2;
    (void)barW; (void)barH; (void)labelX; (void)barX;
    (void)rowGap; (void)y1; (void)y2;
    /* v3.0：**武器行已删除** */

    /* v3.0：**校准倒计时常驻显示** ——
       用户两次反馈「倒计时没有加进去」。
       之前只在 hiddenIn >= 0（藏进藏身点）时才画，玩家在走廊里
       根本看不到还剩多久。
       现在只要在游戏中且冷却中，就显示在 RUN 条下方一行。
       2026-11-16（用户：藏身时提示被遮罩盖掉）：这一行在左下角，
       藏身时正好落在遮罩黑区里 —— 画了也看不见，直接不画；
       藏身期间真正要用的提示改画在"缝隙"里（见 RenderFrameCalibration）。 */
    if (currentState == STATE_PLAYING && hiddenIn < 0) {

        char cd[48]={0};
        unsigned int cdc=UI_INK;
        if (calibActive) {
            snprintf(cd,sizeof(cd),"%s",Tr("CALIBRATING", "校准中"));
            cdc = UI_ACCENT;
        } else if (calibCooldown > 0.0f && (sanity<SanityMax()*.8f || hideSpotNear>=0)) {
            sprintf(cd, Tr("CALIB %ds", "校准冷却 %d 秒"),
                    (int)(calibCooldown + 0.5f));
            cdc = 0x00909090u;
        } else if(sanity<SanityMax()*.8f || hideSpotNear>=0) {
            /* CalibHandleInput accepts Space only inside cover. A safe-zone
               radius alone does not grant calibration. */
            snprintf(cd,sizeof(cd),"%s",Tr("CALIB - HIDE TO USE", "校准 - 需躲进藏身点"));
            cdc = 0x00c7d5dfu;
        }
        if(cd[0])HudText(labelX, y2 + rowGap - UIS(6), cd, cdc);
        /* ===== v3.3：两个操作提示并到这一行右侧 =====
           用户反馈「这两个都在屏幕中间太遮挡了」。
           现在跟在 CALIB 后面，同一条基线、**无边框、暗色小字**，
           不占额外空间也不抢视线：
             [B] 引导    训练营里引导没展开时才有
             [C] 激活诱饵  场上有未激活的玩偶时才有 */
        {
            int px2 = labelX + (cd[0]?HudWidth(cd)+UIS(20):0);
            int py2 = y2 + rowGap - UIS(6);




            {
                int unarmed = 0;
                for (int di = 0; di < MAX_DECOY; di++)
                    if (decoysArr[di].active && !decoysArr[di].armed) { unarmed = 1; break; }
                if (unarmed && g_bindings[ACT_ARM_DECOY]){
                    char hint[64];snprintf(hint,sizeof hint,Tr("[%s] ARM DECOY","[%s] 激活诱饵"),VkName(g_bindings[ACT_ARM_DECOY]));
                    HudText(px2,py2,hint,0x00A8842Cu);
                }
            }
        }

    }

    /* v3.0：**摇电只留一条黄线，不写任何文字** ——
       用户要求「改成之前底下有黄线的那一版，然后不带其他文字」。
       LIGHT 标签和 ON/OFF 状态照常显示，只在手电条下面压一条 4px 的
       黄色进度线。位置取 y1 与 y2（RUN 行）之间的空隙，不会碰到任何东西。 */
    if (cranking) {
        float cc = crankTimer/(2.4f*RunCrankTimeMul()*SkillCrankTimeMul()*BenchCrankTimeMul());
        if (cc > 1.0f) cc = 1.0f;
        int lineY = y1 + barH + UIS(2);
        int lineH = UIS(4);
        /* 空隙不够就往上贴，绝不压到 RUN 行 */
        if (lineY + lineH > y2 - UIS(2)) {
            lineY = y2 - UIS(2) - lineH;
            if (lineY < y1 + barH) lineY = y1 + barH;
        }
        unsigned int ccol = (cc >= 1.0f) ? 0x0060FF90u : UI_ACCENT;
        BlendRectWin(barX, lineY, barX + barW, lineY + lineH, 0x00202020u, 0.80f);
        BlendRectWin(barX, lineY, barX + (int)(barW * cc), lineY + lineH, ccol, 1.0f);
    }

    /* 金币（GOLD）是大厅货币，游戏过程中用不到 —— 不放进 HUD。
       「M CLOSE MAP」也删掉了：地图标题上已经写着
       「M: FULL  M: CLOSE」，再在底部挂一行是重复的。 */
}

static void DrawHudActionHints(const HudBarLayout* layout) {
    DrawHudDamageHints(layout);
    DrawHudInteractionHints(layout);
    DrawHudChargeHints(layout);
    DrawHudCalibrationHints(layout);
}
