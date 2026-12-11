#ifndef CANITY_LANG_H
#define CANITY_LANG_H

/* ------------------------------------------------------------------ */
/* v2.0 双语                                                            */
/*   用法： Tr("English", "中文")                                       */
/*   故意做成"就地成对"而不是 key 表：字符串就在调用点旁边，             */
/*   改文案的时候不会出现「表里有键、界面里没有」的漂移。                */
/* ------------------------------------------------------------------ */

typedef enum {
    LANG_EN = 0,
    LANG_ZH = 1,
    LANG_COUNT
} LangId;

/* Wire values 0/1 are existing manual choices. AUTO is a preference, never
 * a rendered language or an index into bilingual text. */
enum { LANG_PREF_AUTO = LANG_COUNT, LANG_PREF_COUNT };
extern int g_lang;
extern int g_langPreference;
void LangSetPreference(int preference);

const char* LangTr(const char* en, const char* zh);
static inline const char* Tr(const char* en, const char* zh) {
    return LangTr(en, zh);
}

/* 绘制层翻译：找不到就原样返回（动态字符串按前缀造） */
const char* Transl(const char* en);

const char* LangName(int id);        /* "ENGLISH" / "中文" */
void LangToggle(void);

#endif
