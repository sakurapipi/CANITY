 #include "tactical_tools.h"
/* Dedicated, non-paged counter. All quotes come from the same stock
   as the physical drawers. No render-time rerolls or side effects. */
/* Footer follows physical left-to-right order: keep, cycle, return, refresh. */
static RECT actionRect7(int n){
    const int edges[]={6,28,39,72,94};
    int i=n==1?0:n==4?1:n==2?2:3;
    return (RECT){winW*edges[i]/100+2,winH*76/100,winW*edges[i+1]/100-2,winH*86/100};
}
void StationRefreshRect7(RECT *r){*r=actionRect7(3);}
int CounterActionAt7(int x,int y){
    if(ShopStationDetail())for(int i=1;i<=4;i++){
        RECT r=actionRect7(i);
        if(x>=r.left && x<r.right && y>=r.top && y<r.bottom)return i;
    }
    return 0;
}
static void drawCounter7(void){
    int x0,y0,x1,y1;
    ShopBackButtonRect(&x0,&y0,&x1,&y1);
    int margin=winW/16,right=winW-margin,top=winH*15/100;
    int pad=winW/100+1;
    char text[180];
    unsigned accent=UiFieldAccent();
    UiPanel9(margin-pad,top-2*pad,right+pad,winH*96/100,0);
    UiRow(x0,y0,x1,y1,UI_ROW_NORMAL,1);
    UiFitSettingLine((RECT){x0,y0,x1,y1},Tr("BACK","返回"),accent,0);
    UiFitSettingLine((RECT){x1+pad,0,winW*63/100,top-pad},Tr("SUPPLY COUNTER","中转站补给柜"),UI_INK_TITLE,0);
    if(trainingMode)snprintf(text,sizeof text,"%s",Tr("Unlimited G","无限金币"));else snprintf(text,sizeof text,"%d G",WalletRun());
    UiFitSettingLine((RECT){winW*64/100,0,right,top-pad},text,UI_GOLD,1);
    for(int i=0;i<SHOP_OFFERS;i++){
        RECT r=trayRect7(i);
        int w=r.right-r.left,h=r.bottom-r.top,mid=r.top+h/2;
        int selected=i==shopRow,hover=safehouseHoverRow==i;
        int pending=ShopStationPending(i),cost=ShopPriceAt(i),after=WalletRun()-cost;
        int available=ShopCanBuyProduct(i);
        int icon=h-2*pad;
        if(icon>w/9)icon=w/9;
        if(icon<0)icon=0;
        UiRow(r.left,r.top,r.right,r.bottom,selected?UI_ROW_SEL:UI_ROW_NORMAL,1);
        if(selected || hover || pending){
            FrameRectWin(r.left,r.top,r.right,r.bottom,pending?UI_GOLD:accent,.95f,2);
            BlendRectWin(r.left,r.top,r.left+UIS(4),r.bottom,accent,1);
        }
        int col=r.left+pad;
        if(icon>0)DrawSupplyIcon(i,(RECT){col,mid-icon/2,col+icon,mid+(icon+1)/2});
        int label=col+icon+pad,info=r.left+w*34/100,price=r.left+w*75/100;
        UiFitSettingLine((RECT){label,r.top,info-pad,mid},ShopProductName(i),UI_INK_TITLE,-1);
        if(i==StationKeep7()){
            snprintf(text,sizeof text,Tr("HELD  /  %d owned","已保留  /  持有 %d"),ShopStockCount(i));
            BlendRectWin(r.right-UIS(6),r.top,r.right,r.bottom,UI_GOLD,1);
        }else if(shopOffer[i]==6 || shopOffer[i]==7)
            snprintf(text,sizeof text,Tr("Current %d","当前 %d"),ShopStockCount(i));
        else snprintf(text,sizeof text,Tr("Owned %d","持有 %d"),ShopStockCount(i));
        UiFitSettingLine((RECT){label,mid,info-pad,r.bottom},text,UI_INK_DIM,-1);
        int id=CounterItem(i);
        const char *brief=ShopProductDescription(i);
        switch(id){
        case 6:brief=Tr("Set an anchor for two returns.","布置相位锚点，最多返回两次。");break;
        case 7:brief=Tr("Dampen new sounds nearby.","降低范围内的新噪声，隔墙无效。");break;
        case 8:brief=Tr("Blind a light beast on hit.","命中致盲追光怪，打断蓄力。");break;
        case 9:brief=Tr("Clear webs and escape sooner.","清除蛛网，缩短受控时间。");break;
        case 10:brief=Tr("Pull back stolen gold.","分离被窃金币，落地拾取。");break;
        case 11:brief=Tr("Expose mimics and webs.","显露拟态呼吸、痕迹和蛛丝。");break;
        case 12:brief=Tr("Erase old hiding traces.","消除旧藏痕，不消除目击。");break;
        case 13:brief=Tr("Interrupt a warden scan.","打断守门人扫描，产生爆裂声。");break;
        }
        UiFitReadingBlock((RECT){info,r.top+2,price-pad,r.bottom-2},brief,UI_INK);
        if(ShopIsDiscounted(i))snprintf(text,sizeof text,"%d G  (-%d%%)",cost,(int)(100*shopDiscountPct+.5f));
        else snprintf(text,sizeof text,"%d G",cost);
        UiFitSettingLine((RECT){price,r.top,right-pad,mid},text,UI_GOLD,1);
        if(ShopCooldownOf(i)>0.f)snprintf(text,sizeof text,Tr("Restock %ds","补货 %d秒"),(int)ceilf(ShopCooldownOf(i)));
        else if(!available)snprintf(text,sizeof text,"%s",ShopP6Availability(i));
        else if(pending)snprintf(text,sizeof text,Tr("Confirm / %dG left","确认 / 余 %dG"),after);
        else snprintf(text,sizeof text,Tr("After %d G","购买后 %d G"),after);
        UiFitSettingLine((RECT){price,mid,right-pad,r.bottom},text,pending?UI_GOLD:available?accent:UI_INK_DIM,1);
    }
    int item=-1,paid=0,refund=StationRefund7(&item,&paid);
    for(int i=1;i<=4;i++){
        RECT box=actionRect7(i);
        int active=StationOption7()==i;
        int enabled=(i==1||i==3)?ShopRefreshAvailable():refund>0;
        unsigned ink=enabled?accent:UI_INK_DIM;
        UiRow(box.left,box.top,box.right,box.bottom,active?UI_ROW_SEL:UI_ROW_NORMAL,1);
        FrameRectWin(box.left,box.top,box.right,box.bottom,active?UI_GOLD:ink,.84f,active?2:1);
        const char *s;
        if(i==1)s=shopRefreshUsed?Tr("Hold closed","保留已结束"):StationKeep7()==shopRow?Tr("Release tray","取消保留"):Tr("Hold selected","保留当前货盘");
        else if(i==3)s=shopRefreshUsed?Tr("Refresh used","本站已刷新"):Tr("F5  Refresh 1/1","F5 刷新 1/1");
        else if(i==4)s=Tr("Next","换一件");
        else if(refund){
            snprintf(text,sizeof text,Tr("%s %s  +%d G","%s%s  +%d G"),
                StationNotice7(2)?Tr("Confirm","确认回收"):Tr("Return","回收"),InventoryName(item),refund);
            s=text;
        }else s=Tr("No eligible returns","暂无可回收物品");
        UiFitSettingLine(box,s,StationNotice7(i)?UI_GOLD:ink,0);
    }
    const char *hint=Tr("Select twice to buy   /   Left or right for services","选择后再次点击购买   /   左右切换柜台服务");
    if(shopRow==1 && StationOption7()==0){
        switch(StationIntel7(currentLevel+1)){
            case P7_RAIL:hint=Tr("Possible cart shortcut / plan for noise","可能有矿车捷径，注意行车噪声");break;
            case P7_GRID:hint=Tr("Next floor needs power / carry a light","下层需要复电，提前准备照明");break;
            case P7_VERTICAL:hint=Tr("Multiple decks / mark your way back","下层有楼梯，留意返程路线");break;
        }
    }
    if(refund && (StationOption7()==2 || StationOption7()==4)){
        snprintf(text,sizeof text,Tr("Paid %d G   /   Return 30%%   /   Once per station",
            "实付 %d G   /   回收返还 30%%   /   每站限一件"),paid);hint=text;
    }
    if(ShopStationPending(shopRow))hint=Tr("Select again to confirm  /  Esc to cancel","再次选择确认购买  /  Esc 取消");
    else if(pickupMsg && pickupMsgTimer>0)hint=pickupMsg;
    UiFitSettingLine((RECT){margin,winH*87/100,right,winH*95/100},hint,UI_INK_TITLE,0);
}
