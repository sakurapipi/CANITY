#ifndef CANITY_HELP_BOOK_H
#define CANITY_HELP_BOOK_H
void HelpBookDraw(void);
void HelpBookKey(int key);
int HelpBookSearching(void);
void HelpBookClearSearch(void);
void HelpBookWheel(int direction,int x);
void HelpBookText(unsigned codepoint);
void HelpBookClick(int x,int y);
#endif
