// Chart and edits live beside the executable. Integer fields are little endian.
static WideChar localFile[1024], temporary[1024];
static unsigned char bytes[12+CAPACITY*6];
static unsigned int chartId;

int localPath(WideChar *out, const WideChar *name) {
    int i=GetModuleFileNameW(0,out,1024);
    if(i<=0 || i>=990) return 0;
    while(i && out[i-1]!='\\') i--;
    while(*name) out[i++]=*name++;
    out[i]=0;
    return 1;
}

int readLocal(const WideChar *name) {
    if(!localPath(localFile,name)) return -1;
    Word h=CreateFileW(localFile,0x80000000,1,(Word)0,3,128,(Word)0);
    if(h==-1) return -1;
    int size=0;
    int ok=ReadFile(h,bytes,sizeof(bytes),&size,(Word)0);
    CloseHandle(h);
    return ok ? size : -1;
}

unsigned int u32(int i) {
    return bytes[i] | (bytes[i+1]<<8) | (bytes[i+2]<<16) | ((unsigned)bytes[i+3]<<24);
}

int loadChart(void) {
    int size=readLocal(L"chart.ef");
    if(size<12 || u32(0)!=0x31304645) return 0;
    NOTE_COUNT=u32(4);
    DURATION_US=u32(8);
    if(NOTE_COUNT<1 || NOTE_COUNT>CAPACITY || size!=12+NOTE_COUNT*6 ||
       DURATION_US<1 || DURATION_US>2100000000) return 0;
    chartId=2166136261u;
    for(int i=0;i<size;i++) chartId=(chartId^bytes[i])*16777619u;
    for(int i=0;i<NOTE_COUNT;i++) {
        int p=12+i*6;
        int t=u32(p), lane=bytes[p+4], mask=bytes[p+5];
        if(t<0 || t>=DURATION_US || (i && t<=hitTimeUs[i-1]) ||
           lane>7 || !(mask & (1<<lane))) return 0;
        hitTimeUs[i]=t;
        mainLane[i]=lane;
        chordMask[i]=mask;
        keyCounts[i]=pop(mask);
        prefix[i+1]=prefix[i]+keyCounts[i];
    }
    totalKeys=prefix[NOTE_COUNT];
    return localPath(iniPath,L"view.ini");
}

void loadLayout(void) {
    if(readLocal(L"layout.efsave")!=12+2*NOTE_COUNT || u32(0)!=chartId) return;
    for(int i=0;i<8;i++) {
        if(!canBindKey(bytes[i+4])) return;
        for(int j=0;j<i;j++) if(bytes[j+4]==bytes[i+4]) return;
    }
    for(int i=0;i<NOTE_COUNT;i++) {
        int lane=bytes[12+2*i],mask=bytes[13+2*i];
        if(lane>7 || !(mask & (1<<lane)) || pop(mask)!=keyCounts[i]) return;
    }
    for(int i=0;i<8;i++) bindings[i]=bytes[i+4];
    for(int i=0;i<NOTE_COUNT;i++) {
        mainLane[i]=bytes[12+2*i];
        chordMask[i]=bytes[13+2*i];
    }
}

void saveLayout(void) {
    saveFailed=1;
    if(!localPath(localFile,L"layout.efsave") || !localPath(temporary,L"layout.tmp")) return;
    for(int i=0;i<4;i++) bytes[i]=chartId>>(8*i);
    for(int i=0;i<8;i++) bytes[i+4]=bindings[i];
    for(int i=0;i<NOTE_COUNT;i++) {
        bytes[12+2*i]=mainLane[i];
        bytes[13+2*i]=chordMask[i];
    }
    Word h=CreateFileW(temporary,0x40000000,0,(Word)0,2,128,(Word)0);
    if(h==-1) return;
    int size=12+2*NOTE_COUNT,written=0;
    int ok=WriteFile(h,bytes,size,&written,(Word)0);
    CloseHandle(h);
    if(!ok || written!=size || !MoveFileExW(temporary,localFile,9)) return;
    saveFailed=0;
    captureLayout(&baseline);
}
