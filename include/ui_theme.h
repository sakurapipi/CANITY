#ifndef CANITY_UI_THEME_H
#define CANITY_UI_THEME_H

/* ------------------------------------------------------------------ */
/* UI 主题接口 —— 语义色、间距与通用组件                              */
/*                                                                     */
/* 勘查报告的核心结论：真正要重写的不是 28 个界面，而是                  */
/* 「每个界面各写一套面板/选中态/滚动条」这个习惯。                      */
/*                                                                     */
/* 所以这个文件定义三件事：                                              */
/*   ① 一套**语义色**（供新改界面优先复用）                    */
/*   ② 一套**间距网格**（4 的倍数；按内容区选择）               */
/*   ③ 三个**通用组件**：UiPanel / UiRow / UiBar                        */
/*                                                                     */
/* 历史颜色字面量尚未全量迁移；新改处复用语义色，局部迁移需说明范围。       */
/* ------------------------------------------------------------------ */

/* Presentation only; never use this resolver for gameplay difficulty. */
int UiThemeTier(void);
unsigned int UiThemeColor(int role);
unsigned UiThemeText(int role);
/* ==================== ① 语义色 ==================== */
/* 文字 */
#define UI_INK        (UiThemeText(0))   /* 正文 */
#define UI_INK_DIM    (UiThemeText(1))   /* 次要提示（实际对比度另行测量） */
#define UI_INK_FAINT  (UiThemeText(2))   /* 极弱（装饰） */
#define UI_INK_TITLE  (UiThemeText(3))   /* 标题 */

/* 语义 */
#define UI_GOLD       0x00E5BD66u   /* Currency only; never use to represent the selected theme. */
#define UI_ACCENT     (UiThemeColor(0))   /* 强调（冰蓝）—— 选中/已购 */
#define UI_DANGER     0x00E2341Au   /* 危险/不可用 */
#define UI_OK         0x009DDDAEu   /* 安全/可执行 */
#define UI_WARN       0x00E9BC74u   /* 警告/冷却中 */
#define UI_INFO       0x008DC9EDu   /* 信息/中性蓝 */

/* 面（背景） */
#define UI_BG_PANEL   (UiThemeColor(2))   /* 面板底 */
#define UI_BG_ROW     (UiThemeColor(3))   /* 行底（可点） */
#define UI_BG_SEL     (UiThemeColor(4))   /* 行底（选中） */
#define UI_BG_HOVER   (UiThemeColor(6))   /* 行底（悬停） */
#define UI_BG_LOCKED  0x00111B29u   /* 行底（锁定） */

/* 边 */
#define UI_EDGE       (UiThemeColor(5))   /* 面板外框 */
#define UI_EDGE_HOT   (UiThemeColor(1))   /* 面板外框（聚焦） */
#define UI_EDGE_DIM   0x002B4258u   /* 分隔线 */

/* ==================== ② 间距网格 ==================== */
/* 4 的倍数。这里是设计单位；UIS() 与当前 UI 逻辑画布的变换须一致核对。 */
#define SP1  4
#define SP2  8
#define SP3 12
#define SP4 16
#define SP5 20
#define SP6 24
#define SP7 32
#define SP8 40
#define SP9 48

/* ==================== ③ 通用组件 ==================== */


/* ---- 面板：统一 6 套手写面板 ----
   kind: 0=普通 1=聚焦（游戏中要操作） 2=危险（存档失败等） 3=空白（无框） */
#define UI_PANEL_NORMAL 0
#define UI_PANEL_HOT    1
#define UI_PANEL_DANGER 2
#define UI_PANEL_BARE   3
void UiPanel(int x0, int y0, int x1, int y1, int kind);

/* ---- 行：统一 3 套选中态 ----
   state: 0=普通 1=选中 2=悬停 3=禁用 4=锁定（前置没满足） */
#define UI_ROW_NORMAL  0
#define UI_ROW_SEL     1
#define UI_ROW_HOVER   2
#define UI_ROW_DISABLED 3
#define UI_ROW_LOCKED  4
void UiRow(int x0, int y0, int x1, int y1, int state, float alpha);

/* ---- 进度条：统一 7 条手写进度条 ----
   frac 0..1；kind: 0=普通 1=低值警告 2=危险 */
#define UI_BAR_NORMAL 0
#define UI_BAR_WARN   1
#define UI_BAR_DANGER 2
void UiBar(int x, int y, int w, int h, float frac, int kind, unsigned int col);

/* ---- 保留的既有原语 ---- */
void UiPanel9(int x0, int y0, int x1, int y1, int hot);
void UiRowSel(int x0, int y0, int x1, int y1, float alpha);
void UiCursor(int x, int y, int size, float alpha);
void UiTitle(int cx, int y, const char* s);
void UiLabel(int x, int y, unsigned int col, const char* s);
void UiHint(int cx, int y, const char* s);
void UiSectionRule(int cx, int y, int w);
void UiFooterRule(int x0, int x1, int y);
void UiCornerMarks(int x0, int y0, int x1, int y1);

void UiDecayFrame(void);
void UiDreamFrame(void);
void UiCorrodeRect(int x0,int y0,int x1,int y1);
#endif
