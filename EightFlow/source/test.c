#include "eight.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
// Host tests substitute the Windows filesystem, using real generated ef data.
static FILE *stream;
static int saving;
Word GetModuleFileNameW(Word x,WideChar *s,int cap){s[0]='x';return 1;}
Word CreateFileW(WideChar *s,unsigned mode,int sharing,Word sec,int openMode,int attr,Word unused){
    saving=mode==0x40000000;
    stream=fopen(s[0]=='c'?"chart.ef":"layout.mock",saving?"wb":"rb");
    return stream?1:-1;
}
Word ReadFile(Word h,void *p,int n,int *count,Word u){*count=fread(p,1,n,stream);return 1;}
Word WriteFile(Word h,void *p,int n,int *count,Word u){*count=fwrite(p,1,n,stream);return 1;}
Word CloseHandle(Word h){return fclose(stream)==0;}
Word MoveFileExW(WideChar *a,WideChar *b,int flags){return 1;}
int main(void){
    assert(loadChart());
    initializeBindings();
    assert(landedCount(-1)==0 && landedCount(0)==2 && landedCount(DURATION_US)==36);
    assert(keyCounts[2]==3);
    selectNote(2,mainLane[2],0);
    int start=activeLane;
    navigateSelection(39); int second=activeLane;
    navigateSelection(39); assert(activeLane!=start && activeLane!=second);
    assert(!moveSelection(start));
    int target=0;
    while(chordMask[2]&(1<<target))target++;
    int prior=chordMask[2];assert(moveSelection(target));
    int moved=chordMask[2];assert(prior!=moved && pop(moved)==3);
    saveLayout();assert(!saveFailed);
    undo();assert(chordMask[2]==prior);
    loadLayout();assert(chordMask[2]==moved);
    remove("layout.mock");
    puts("C player checks passed");
}
