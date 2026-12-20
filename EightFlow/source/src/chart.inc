int travelTimeUs(void) { return 9000000 / speedTenths; }
int inChordSection(int j) { return j >= 0 && j < NOTE_COUNT; }
int laneMask(int j) { return chordMask[j]; }
int isChord(int j) { return keyCounts[j] > 1; }
int pop(int m) {
    int count=0;
    for (;m;m &= m-1) count++;
    return count;
}
void initializeBindings(void) {
    for (int i = 0; i < 8; i++) bindings[i] = laneShortcuts[i];
}

int canBindKey(int k) {
    if (k == 80) return 0;
    return (k >= 65 && k <= 90) || (k >= 48 && k <= 57) || (k >= 96 && k <= 111) || (k >= 186 && k <= 192) || (k >= 219 && k <= 222) || k == 32 || (k >= 37 && k <= 40);
}

int landedCount(int t) {
    int lo=0, hi=NOTE_COUNT;
    while (lo<hi) {
        int mid=(lo+hi)/2;
        if (hitTimeUs[mid]<=t) lo=mid+1;
        else hi=mid;
    }
    return prefix[lo];
}
