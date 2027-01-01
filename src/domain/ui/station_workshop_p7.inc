/* Shared station menu flyout. Permanent skills remain in the lobby. */
static const char *groupName7(int g){
    const char *s[]={Tr("Tool belt","工具带"),Tr("Respirator","呼吸器"),Tr("Boots","靴具"),
        Tr("Flashlight","手电"),Tr("Wrench","扳手"),Tr("Wrist / route","腕表与路线"),Tr("Role plate","角色铭牌")};
    return s[g];
}
static const char *partName7(int g,int p){
    const char *s[]={Tr("Quick release","快拆扣"),Tr("Soft pouch","软包"),
        Tr("Regulator","稳压阀"),Tr("Filter","滤芯"),Tr("Launch cleats","起步钉"),
        Tr("Grip soles","稳步鞋底"),Tr("Spot","窄光"),Tr("Flood","漫射"),
        Tr("Long handle","长柄"),Tr("Hammer head","重锤")};
    return s[2*g+p-1];
}
static const char *partText7(int g,int p){
    const char *s[]={
        Tr("Item change animation and post-throw delay -25%.","投掷物切换动画和投后等待缩短 25%。"),
        Tr("Stone and glue impacts show whether salvage actually returned the item.","投石、黏胶落地时显示战术回收结果，不额外返还道具。"),
        Tr("Second contact within 2s costs 20% less sanity.","两秒内第二次受击的理智损失降低 20%。"),
        Tr("Safe room healing +25%.","安全屋恢复效率增加 25%。"),
        Tr("Sprint +15% for the first 0.8s. Sprint drain +8%.","冲刺起步 0.8 秒加速 15%，冲刺体耗增加 8%。"),
        Tr("Halve the slow from standing in glue.","踩入黏胶时，减速惩罚减半。"),
        Tr("Narrow beam. Range +30%.","光束收窄，射程增加 30%。"),
        Tr("Wide beam. Range -15%, power draw +15%.","照射范围变宽，射程缩短 15%，耗电增加 15%。"),
        Tr("Reach +0.35 cells. Keep normal recovery.","攻击距离增加 0.35 格，保持原冷却。"),
        Tr("Stun +35%. Light and heavy recovery +0.5s.","硬直增加 35%，轻重击基础冷却增加 0.5 秒。")};
    return s[2*g+p-1];
}
static void rankText7(int g,char *s,int cap){
    int n=RunUpgLevel(g);
    if(g==P7_BADGE){snprintf(s,cap,"%s",ProtocolRoleName(protocolRun.role));return;}
    if(g==P7_BELT)snprintf(s,cap,Tr("Standard capacity +%d","常规投掷物容量 +%d"),RunUpgCarryBonus());
    else if(g==P7_MASK)snprintf(s,cap,Tr("Grab resistance %.0f%%","受抓减伤 %.0f%%"),100*(1-RunUpgResistMul()*BenchFearDamageMul()));
    else if(g==P7_BOOTS)snprintf(s,cap,Tr("Sprint savings %.0f%%","冲刺节省 %.0f%%"),100*(1-RunUpgStaminaMul()*BenchSprintCostMul()));
    else if(g==P7_LAMP)snprintf(s,cap,Tr("Power draw %.0f%%","当前耗电 %.0f%%"),100*RunUpgFlashMul()*BenchFlashDrainMul());
    else if(g==P7_WRENCH)snprintf(s,cap,Tr("Heavy %.2f m / %.1f s","重击 %.2f 格 / %.1f 秒"),RunUpgWrenchRange(),RunUpgWrenchCooldown());
    else snprintf(s,cap,Tr("Route memory %d cells","路线记忆 %d 格"),6*n);
}
/* Stamped steel silhouettes. A lit rivet means a side part is fitted. */
static int fittingStamp7(int id,RECT r,unsigned ink){
    static const unsigned short stamp[P7_GROUPS][12]={
        {0,0,0x666,0xfff,0x999,0xfff,0x999,0x999,0x666,0,0,0},
        {0x1f8,0x30c,0x606,0x606,0x666,0x3fc,0xe67,0xbfd,0x9f9,0xe67,0x1f8,0},
        {0x780,0x480,0x780,0x480,0x780,0x4c0,0x460,0x438,0x406,0x7fe,0x7fe,0},
        {0,0,0x038,0x068,0xfc8,0x84b,0x848,0xfc8,0x068,0x038,0,0},
        {0x01c,0x030,0x033,0x037,0x07e,0x0e0,0x1c0,0x380,0x700,0xe00,0xa00,0x400},
        {0x1f8,0x108,0x3fc,0x606,0x622,0x642,0x642,0x606,0x3fc,0x108,0x1f8,0},
        {0x060,0x1f8,0x7fe,0x402,0x462,0x4f2,0x462,0x204,0x108,0x090,0x060,0}
    };
    int s=(r.bottom-r.top)/16,limit=(r.right-r.left)/112;
    if(s>limit)s=limit;
    if(s<1)return 0;
    int x=r.left+UIS(10),y=(r.bottom+r.top)/2-6*s;
    for(int j=0;j<12;j++)for(int k=0;k<12;){
        if(!(stamp[id][j]&(0x800>>k))){k++;continue;}
        int start=k++;
        while(k<12 && (stamp[id][j]&(0x800>>k)))k++;
        BlendRectWin(x+start*s,y+j*s,x+k*s,y+(j+1)*s,ink,.93f);
    }
    if(StationPart7(id))BlendRectWin(x+10*s,y+10*s,x+12*s,y+12*s,UiFieldAccent(),1);
    return s*15;
}
static void drawWorkshop7(void){
    int g=StationGroup7(),n=StationRows7(),sel=shopRow;
    if(sel<0 || sel>=n)sel=0;
    int x0,y0,x1,y1;ShopBackButtonRect(&x0,&y0,&x1,&y1);
    unsigned accent=UiFieldAccent();
    UiRow(x0,y0,x1,y1,UI_ROW_NORMAL,1);
    UiFitSettingLine((RECT){x0,y0,x1,y1},Tr("Back","返回"),accent,0);
    UiFitSettingLine((RECT){x1,0,winW*7/10,winH/7},g<0?Tr("FIELD WORKBENCH","局内改装台"):groupName7(g),UI_INK_TITLE,0);
    char buf[192],title[180]="",desc[380]="",status[192]="";
    if(trainingMode)snprintf(buf,sizeof buf,"%s",Tr("Unlimited G","无限金币"));else snprintf(buf,sizeof buf,"%d G",WalletRun());
    UiFitSettingLine((RECT){winW*7/10,0,winW*94/100,winH/7},buf,UI_GOLD,1);
    if(g>=0){
        int a=winW*6/100,b=winW*51/100;
        UiFitSettingLine((RECT){a,winH*15/100,b,winH*20/100},
            g==P7_BADGE?Tr("ROLE  /  SPECIALIZATION","角色专精"):g==P7_WATCH?Tr("DEVICE  /  RHYTHM","腕表与节律"):Tr("CORE  /  FITTINGS","基础与配件"),accent,-1);
        if(g!=P7_BADGE && n>3)UiFitSettingLine((RECT){a,winH*37/100,b,winH*43/100},Tr("MODULES","拓展模块"),accent,-1);
        /* The branch traces use actual prerequisite IDs, never a fabricated sequence. */
        int offset=g==P7_BADGE?0:3;
        for(int i=offset;i<n;i++){
            int node=StationNode7(g,i-offset),pre=BenchPrereqId(node);
            if(pre<0)continue;
            for(int j=offset;j<n;j++)if(j!=i && StationNode7(g,j-offset)==pre){
                RECT src,dst;SafehouseCardRect(i,&dst);SafehouseCardRect(j,&src);
                unsigned ink=BenchHas(pre)?accent:UI_EDGE;
                int w=UIS(2),u=(src.left+src.right)/2,v=(dst.left+dst.right)/2;
                int t=(src.top+src.bottom)/2,bottom=(dst.top+dst.bottom)/2;
                int mid=(int)(winW*.285f);
                if(u==v)BlendRectWin(u,t<bottom?t:bottom,u+w,t<bottom?bottom:t,ink,.86f);
                else{
                    BlendRectWin(u<mid?u:mid,t,u<mid?mid+w:u,t+w,ink,.86f);
                    if(t!=bottom)BlendRectWin(mid,t<bottom?t:bottom,mid+w,t<bottom?bottom:t,ink,.86f);
                    BlendRectWin(v<mid?v:mid,bottom,v<mid?mid+w:v,bottom+w,ink,.86f);
                }
            }
        }
    }
    char action[160]="";
    for(int i=0;i<n;i++){
        RECT r;SafehouseCardRect(i,&r);
        int extra=g==P7_BADGE?0:3;
        int node=g<0?-1:StationNode7(g,i-extra);
        int fitted=0,cost=-1;
        const char *name;
        if(g<0)name=groupName7(i);
        else if(node>=0){
            name=BenchNodeName(node);fitted=BenchHas(node);cost=BenchNodeCost(node);
        }else if(g==P7_WATCH && i==1){name=Tr("Resonator II","共振台升级");fitted=StationRhythm7();cost=120;}
        else if(g==P7_WATCH && i==2){name=Tr("Play rhythm","节律训练");cost=0;}
        else if(!i){name=Tr("Base upgrade","基础升级");cost=RunUpgCost(g);}
        else {name=partName7(g,i);cost=StationPartOwned7(g,i)?0:120;fitted=StationPart7(g)==i;}
        int legacy=g>=0 && node<0 && StationOld7(g) && !(g==P7_WATCH&&i>0);
        if(legacy){cost=-1;fitted=0;}
        int pre=node>=0?BenchPrereqId(node):-1;
        int blocked=pre>=0&&!BenchHas(pre);
        unsigned light=fitted?0x8bdbb5:blocked?UI_INK_DIM:accent;
        if(g<0){
            UiRow(r.left,r.top,r.right,r.bottom,sel==i?UI_ROW_SEL:UI_ROW_NORMAL,1);
            if(i==sel)BlendRectWin(r.left,r.top,r.left+UIS(4),r.bottom,accent,1);
            int inset=fittingStamp7(i,r,sel==i?accent:UI_INK);
            UiFitSettingLine((RECT){r.left+UIS(12)+inset,r.top,r.right-UIS(8),r.bottom},name,i==sel?UI_INK_TITLE:UI_INK,-1);
        }else{
            int x=r.left+UIS(9),y=r.top+UIS(7),w=UIS(6);
            BlendRectWin(r.left,r.top,r.right,r.bottom,sel==i?UI_BG_SEL:0x15191c,1);
            FrameRectWin(r.left,r.top,r.right,r.bottom,sel==i?accent:fitted?light:UI_EDGE,.95f,sel==i?UIS(2):1);
            if(fitted || i==sel)BlendRectWin(x,y,x+w,y+w,light,1);
            else FrameRectWin(x,y,x+w,y+w,light,.85f,1);
            UiFitSettingLine((RECT){r.left+UIS(5),y+w,r.right-UIS(5),r.bottom-UIS(4)},name,
                sel==i?UI_INK_TITLE:blocked?UI_INK_DIM:fitted?light:UI_INK,0);
        }
        if(sel!=i)continue;
        if(g<0)snprintf(action,sizeof action,"%s",Tr("Inspect","查看装备"));
        else if(legacy || cost<0)snprintf(action,sizeof action,"%s",legacy?Tr("Legacy","旧档保留"):Tr("Maxed","已满级"));
        else if(g==P7_WATCH && i==2)snprintf(action,sizeof action,"%s",Tr("Play","开始训练"));
        else if(fitted)snprintf(action,sizeof action,"%s",node<0 && g!=P7_WATCH?Tr("Remove","卸下配件"):Tr("Installed","已安装"));
        else if(blocked)snprintf(action,sizeof action,"%s",Tr("Locked","前置未解锁"));
        else if(!cost)snprintf(action,sizeof action,"%s",Tr("Install","安装"));
        else snprintf(action,sizeof action,Tr("%s   /   %d G","%s   /   %d G"),WalletRun()<cost?Tr("Need","余额不足"):Tr("Install","确认升级"),cost);
        snprintf(title,sizeof title,"%s",name);
        if(g<0){
            rankText7(i,desc,sizeof desc);
            int p=StationPart7(i);
            if(p)snprintf(status,sizeof status,"%s",partName7(i,p));
            else snprintf(status,sizeof status,"%s",i==P7_BADGE?Tr("Role abilities","角色专属能力"):Tr("Inspect equipment","查看装备"));
        }else if(node>=0){
            snprintf(desc,sizeof desc,"%s",BenchNodeDescription(node));
            int pre=BenchPrereqId(node);
            if(fitted)snprintf(status,sizeof status,"%s",Tr("Installed","已安装"));
            else if(node>=BENCH_COUNT)snprintf(status,sizeof status,"%s",ProtocolNodeStatus(node-BENCH_COUNT));
            else if(pre>=0 && !BenchHas(pre))snprintf(status,sizeof status,Tr("Requires %s","前置 %s"),BenchNodeName(pre));
            else snprintf(status,sizeof status,"%s",Tr("Available this run","本局可用"));
        }else if(g==P7_WATCH && (i==1 || i==2)){
            snprintf(desc,sizeof desc,"%s",i==1?Tr("Increase sanity restored per beat from 1.5x to 2x for this run.","本局每次命中节拍的理智恢复从 1.5 倍提高到 2 倍。"):Tr("Hit the notes to recover sanity.","跟随节拍按键，恢复理智。"));
            snprintf(status,sizeof status,Tr("Sanity x%.1f / Start x2.3","理智恢复 x%.1f / 初速 x2.3"),StationRhythm7()?2.:1.5);
        }else if(StationOld7(g)){
            rankText7(g,desc,sizeof desc);
            snprintf(status,sizeof status,"%s",Tr("Legacy bonus retained / read only","保留旧档效果，不重复收费"));
        }else if(!i){
            rankText7(g,desc,sizeof desc);
            int level=RunUpgLevel(g);
            if(cost<0)snprintf(status,sizeof status,"%s",Tr("Maximum rank","已满级"));
            else if(g==P7_BELT||g==P7_WATCH)snprintf(status,sizeof status,Tr("Next +%d cells total","下一级累计 +%d 格"),(level+1)*(g==P7_BELT?2:6));
            else if(g==P7_WRENCH){
                WrenchActionSpec next;
                Tact256WrenchSpec(WRENCH_ACT_HEAVY,level+1,&next);
                float cd=fmaxf(5.f,next.cooldown*BenchWrenchCooldownMul()*RunWrenchCooldownMul());
                snprintf(status,sizeof status,Tr("Next heavy %.2f m / %.1f s","下一级重击 %.2f 格 / %.1f 秒"),next.range,cd);
            }
            else snprintf(status,sizeof status,Tr("Next base reduction %d%%","下一级基础减免 %d%%"),g==P7_MASK?(level?18:10):(level?22:12));
        }else{
            snprintf(desc,sizeof desc,"%s",partText7(g,i));
            snprintf(status,sizeof status,"%s",fitted?Tr("Remove free","免费卸下"):Tr("One attachment per slot","同一部位只能安装一件"));
        }
    }
    int left=winW*54/100,right=winW*94/100;float h=winH*.01f;
    UiPanel9(left,15*h,right,86*h,0);
    left+=UIS(14);right-=UIS(14);
    UiFitSettingLine((RECT){left,19*h,right,31*h},title,accent,-1);
    UiFitReadingBlock((RECT){left,32*h,right,57*h},desc,UI_INK_TITLE);
    UiFitReadingBlock((RECT){left,58*h,right,71*h},status,UI_GOLD);
    RECT apply={winW*56/100,winH*73/100,winW*92/100,winH*84/100};
    UiRow(apply.left,apply.top,apply.right,apply.bottom,UI_ROW_SEL,1);
    UiFitSettingLine(apply,action,accent,0);
    UiFitSettingLine((RECT){winW/16,winH*88/100,right,winH*97/100},
        pickupMsgTimer>0 && pickupMsg?pickupMsg:g<0?Tr("This run only / Permanent skills stay in the lobby","仅本局生效，永久技能请前往大厅"):
        Tr("Select a module   /   Enter to confirm   /   Esc to return","选择模块预览   /   回车确认   /   Esc 返回"),UI_INK,0);
}
