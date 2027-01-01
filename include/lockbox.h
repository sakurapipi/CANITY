/*
 * Canity — 上锁箱子（v3.0，移植自上游 v2.2.0）
 *
 * 六种锁型，纯鼠标操作：
 *   拨盘 DIAL     3 个转盘拨对数字（靠声音）
 *   接线 WIRE     把同色端子连起来
 *   均衡 EQ       3 根推子调到正确高度
 *   调波 TUNE     示波器调振幅/频率/相位
 *   过载 OVERLOAD 按住充能，在绿区松手（2026-11-05 新增）
 *   锯锁 SAW      按住来回拖，跟着节拍锯（2026-11-05 新增）
 */
#ifndef CANITY_LOCKBOX_H
#define CANITY_LOCKBOX_H

#include "common.h"

enum {
    LOCK_TYPE_DIAL = 0,
    LOCK_TYPE_WIRE = 1,
    LOCK_TYPE_EQ   = 2,
    LOCK_TYPE_TUNE = 3,
    /* 2026-11-05：两种新锁。
       OVERLOAD = 蓄力控制（按住→在绿区松手）
       SAW      = 节奏（按住来回拖，跟拍才涨进度，太快会卡锯） */
    LOCK_TYPE_OVERLOAD = 4,
    LOCK_TYPE_SAW      = 5,
    LOCK_TYPE_COUNT
};

/* 运行状态（定义在 lockbox.c） */
extern int lockActive;
extern int lockIgnoreVK;   /* 打开锁盘的那次按键：松开前不当作「任意键退出」 */

void LockTick(float dt);         /* 每帧推进（按住类锁需要时间轴） */
int LockTuneInput(int vk,int wheel);
int LockUsesHold(void);
void LockHoldCancel(void);
void LockHoldBegin(void);        /* 左键按下 */
void LockHoldEnd(void);          /* 左键松开（过载在这里判定） */

void LockOpenFor(int containerIndex, int type);   /* 打开某个箱子的锁盘 */
void LockClick(int mx, int my);
void DrawLockOverlay(void);
void CloseLockOverlay(void);   /* v3.0 */

extern int locksOpened;   /* v3.3：累计开锁数（成就用） */

#endif /* CANITY_LOCKBOX_H */
