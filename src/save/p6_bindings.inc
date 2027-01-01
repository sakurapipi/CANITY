/* Legacy SaveBlob.words[29..31] belong to the wheel & schema forever.
 * New action indices are runtime-only; never use them to index that array. */
#define P6_BIND_COUNT (ACT_COUNT-ACT_BACKPACK)
static SaveCarryChunk* P6Chunk(unsigned id){
    for(int i=0;i<s_carry.count;i++)if(s_carry.chunks[i].id==id)return &s_carry.chunks[i];
    return NULL;
}
static int P6Put(unsigned short id,const void *data,unsigned size){
    SaveCarryChunk *c=P6Chunk(id);
    if(c && c->schema!=1)return 0;
    if(!data){
        if(c){free(c->data);memmove(c,c+1,(size_t)(&s_carry.chunks[s_carry.count]-c-1)*sizeof *c);--s_carry.count;}
        return 1;
    }
    if(!c && s_carry.count+!P6Chunk(SC_LEGACY29)>=SAVE_MAX_CHUNKS)return 0;
    unsigned char *copy=malloc(size);if(!copy)return 0;memcpy(copy,data,size);
    if(c)free(c->data);else c=&s_carry.chunks[s_carry.count++];
    *c=(SaveCarryChunk){id,1,size,copy};return 1;
}
static int P6KeyAvailable(int vk,int stop){
    if(!vk)return 0;
    for(int a=0;a<stop;a++)if(g_bindings[a]==vk)return 0;
    const SaveCarryChunk *t=P6Chunk(SC_TACTICAL_ITEMS_V1);
    if(t){TacticalState state;Shot flying[MAX_SHOTS];
        if(TacticalWireDecode(&state,flying,t->data,(int)t->size))
            for(int j=0;j<4;j++)if(state.key[j]==vk)return 0;}
    return 1;
}
static int P6LegacyKey(int i){
    const int old[P6_BIND_COUNT]={'J','T',VK_TAB,'C','X'};
    static const int modern[ACT_COUNT]=BINDINGS_DEFAULT;
    int stop=ACT_BACKPACK+i;
    if(P6KeyAvailable(old[i],stop))return old[i];
    if(P6KeyAvailable(modern[stop],stop))return modern[stop];
    return 0;
}
static int P6PersistBindings(void){
    unsigned char keys[P6_BIND_COUNT];
    int same=1;
    for(int i=0;i<P6_BIND_COUNT;i++){
        int vk=g_bindings[ACT_BACKPACK+i];if(vk<0 || vk>255)return 0;
        keys[i]=(unsigned char)vk;same&=vk==P6LegacyKey(i);
    }
    /* An opaque directory at its historical limit may retain legacy bindings. */
    if(!P6Chunk(SC_P6_INPUT) && same)return 1;
    return P6Put(SC_P6_INPUT,keys,sizeof keys);
}
static void P6RestoreBindings(void){
    const SaveCarryChunk *c=P6Chunk(SC_P6_INPUT);
    int missing=0;
    for(int i=0;i<P6_BIND_COUNT;i++){
        int vk=c && c->schema==1 && c->size==P6_BIND_COUNT ? c->data[i]:P6LegacyKey(i);
        g_bindings[ACT_BACKPACK+i]=vk && !strcmp(VkName(vk),"?") ? 0:vk;
        missing|=!c&&!g_bindings[ACT_BACKPACK+i];
    }
    if(missing)UiShowActionError(Tr("Some new actions have no free binding. Check Settings.","部分新动作无可用按键，请在设置中绑定。"));
}
