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
                    snprintf(pbuf,sizeof pbuf,containers[hoverIndex].lockCode==CABINET_TOP_UNSEARCHED?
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
        HudText(px, py, pbuf, (hoverKind == 2 && !grid257.count && fusesHeld < fusesNeeded) ? 0x00C05050u : 0x00E8E8E8u);

        int barW = UIS(240), barH = UIS(8);
        int bx = (winW - barW) / 2;
        int by = py + UIS(30);
        BlendRectWin(bx, by, bx + barW, by + barH, 0x00202020, 0.8f);
        if (holdingNow) {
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

        char cd[48];
        unsigned int cdc;
        if (calibActive) {
            snprintf(cd,sizeof(cd),"%s",Tr("CALIBRATING", "校准中"));
            cdc = UI_ACCENT;
        } else if (calibCooldown > 0.0f) {
            sprintf(cd, Tr("CALIB %ds", "校准冷却 %d 秒"),
                    (int)(calibCooldown + 0.5f));
            cdc = 0x00909090u;
        } else {
            /* v3.3 **只有真的能用时才写 READY** ——
               试玩实测：「HUD 底部常驻 CALIB READY，我按空格两次什么都没发生。
               这行字在提示一个当前不存在的操作。」
               校准只在安全屋或藏身点里能开（见 game.c 的 inSafe || hiddenIn >= 0）。 */

            if (playerInSafe || hiddenIn >= 0) {
                snprintf(cd,sizeof(cd),"%s",Tr("CALIB READY", "校准就绪"));
                cdc = 0x0060FF90u;
            } else {
                snprintf(cd,sizeof(cd),"%s",Tr("CALIB - HIDE TO USE", "校准 - 需躲进藏身点"));
                cdc = 0x00505050u;   /* 压暗，不抢视线 */
            }
        }
        HudText(labelX, y2 + rowGap - UIS(6), cd, cdc);
        /* ===== v3.3：两个操作提示并到这一行右侧 =====
           用户反馈「这两个都在屏幕中间太遮挡了」。
           现在跟在 CALIB 后面，同一条基线、**无边框、暗色小字**，
           不占额外空间也不抢视线：
             [B] 引导    训练营里引导没展开时才有
             [C] 激活诱饵  场上有未激活的玩偶时才有 */
        {
            int px2 = labelX + HudWidth(cd) + UIS(20);
            int py2 = y2 + rowGap - UIS(6);




            if (guideMode) {
                const char* gtxt = Tr("[B] TRAINING ARENA", "[B] 进入训练场");
                HudText(px2, py2, gtxt, 0x004A9480u);
                px2 += HudWidth(gtxt) + UIS(18);
            }
            {
                int unarmed = 0;
                for (int di = 0; di < MAX_DECOY; di++)
                    if (decoysArr[di].active && !decoysArr[di].armed) { unarmed = 1; break; }
                if (unarmed)
                    HudText(px2, py2, Tr("[C] ARM DECOY", "[C] 激活诱饵"), 0x00A8842Cu);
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
