#ifndef CANITY_HELP_BOOK_H
#define CANITY_HELP_BOOK_H
void HelpBookOpen(void);
int HelpBookEntryCount(void);
const char *HelpBookEntryLabel(int row);
void HelpBookMouseMove(int x,int y);
void HelpBookDraw(void);
void HelpBookKey(int key);
int HelpBookSearching(void);
void HelpBookClearSearch(void);
void HelpBookWheel(int direction,int x,int y);
void HelpBookText(unsigned codepoint);
void HelpBookClick(int x,int y);
#endif
