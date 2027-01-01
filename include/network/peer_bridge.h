#pragma once
#ifdef CANITY_PEER3
int PeerResume(const char*,const char*,unsigned,unsigned,unsigned);
int PeerReturning(unsigned,unsigned);
unsigned long long PeerTicket(unsigned,unsigned,int);
int PeerStart(const char*,const char*,unsigned,int);
void PeerStop(void);
void PeerControl(int,int,int,int);
int PeerInfo(int,char*,int);
int PeerSend(int,const void*,int);
int PeerRead(int*,void*,int);
#else
#define PeerResume(a,b,c,d,e) 0
#define PeerReturning(a,b) 0
#define PeerTicket(a,b,c) 0ull
#define PeerStart(a,b,c,d) 0
#define PeerStop() ((void)0)
#define PeerControl(a,b,c,d) ((void)0)
#define PeerInfo(a,b,c) 0
#define PeerSend(a,b,c) 0
#define PeerRead(a,b,c) 0
#endif
int FriendMode(void);
void FriendProfile(int);
#define PEER_SOCKET ((uintptr_t)-1)
