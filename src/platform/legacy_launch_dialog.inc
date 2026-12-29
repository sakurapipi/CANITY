/* Windows only. No profile has been loaded when a legacy import is offered. */
static int ConfirmLauncherRecovery(const LegacyLaunchSlot *slot) {
    wchar_t message[640], date[48]=L"?";
    ULARGE_INTEGER ticks;
    ticks.QuadPart=(ULONGLONG)(slot->stamp*10000000.0);
    FILETIME stamp={ticks.LowPart,ticks.HighPart},local;
    SYSTEMTIME t;
    if (slot->stamp>0 && FileTimeToLocalFileTime(&stamp,&local) &&
        FileTimeToSystemTime(&local,&t))
        swprintf(date,48,L"%04u-%02u-%02u %02u:%02u",(unsigned)t.wYear,
                 (unsigned)t.wMonth,(unsigned)t.wDay,(unsigned)t.wHour,(unsigned)t.wMinute);
    int zh=PlatSystemLanguageZh();
    const wchar_t *kind=slot->backup ? (zh?L"备份":L"backup") : (zh?L"存档":L"save");
    const wchar_t *progress=slot->hasRun ? (zh?L"当前区域":L"Current sector")
                                        : (zh?L"最远区域":L"Best sector");
    swprintf(message,640,zh?
        L"发现旧版 CPU / Combine 启动器的%ls。槽位 %d，格式 v%d，%ls\n"
        L"%ls %d，携带金币 %d，银行 %d。\n\n要先备份，再复制到空槽 %d 吗？原档和已有进度都将保留。"
        L"\n\n选择“否”可跳过这份存档，选择“取消”可下次再决定。":
        L"Found a %ls from the old CPU / Combine launcher. Slot %d, format v%d, %ls\n"
        L"%ls %d, carried gold %d, bank %d.\n\nBack up and copy to empty slot %d? Existing saves will be kept."
        L"\n\nNo skips this save. Cancel asks again next time.",
        kind,slot->from+1,slot->version,date,progress,slot->level,slot->gold,slot->bank,slot->to+1);
    int answer=MessageBoxW(NULL,message,L"CANITY - Save recovery",MB_YESNOCANCEL|MB_DEFBUTTON3|MB_ICONQUESTION);
    return answer==IDYES?1:answer==IDNO?0:-1;
}

static void OfferLauncherRecovery(int manual) {
    int status=SaveBackendRecover253(manual,ConfirmLauncherRecovery);
    int zh=PlatSystemLanguageZh();
    const wchar_t *msg=NULL;
    if (status==LEGACY_IMPORT_SAVED)
        msg=zh?L"已备份并导入空槽。可在设置中切换存档槽。":
               L"Backed up and imported. You can switch save slots in Settings.";
    else if (status==LEGACY_IMPORT_FAILED)
        msg=zh?L"无法安全完成导入。旧目录和已有进度未被替换。":
               L"Import could not finish safely. Existing progress and the old directory were preserved.";
    else if (status==LEGACY_IMPORT_FULL)
        msg=zh?L"发现旧启动器存档，但没有可安全写入的空槽。请先备份并整理存档。":
               L"Old launcher save found but no safe empty slot is available. Back up and organize your saves first.";
    else if (manual && status==LEGACY_IMPORT_UNREADABLE)
        msg=zh?L"旧存档无法读取或不受当前版本支持。":L"Old save unreadable or unsupported by this version.";
    else if (manual && status==LEGACY_IMPORT_NONE)
        msg=zh?L"未发现旧启动器存档。":L"No old launcher save found.";
    if (msg) MessageBoxW(NULL,msg,L"CANITY - Save recovery",MB_OK|MB_ICONINFORMATION);
}
