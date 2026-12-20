// 每个选中掩码的第 n 位表示该落点的第 n 轨。一次批量编辑只写入一个撤销快照。

void clearSelection(void) {
    for (int j = 0; j < NOTE_COUNT; j++) selectedMask[j] = 0;
    selectedCount = conflict = 0;
    activeNote = bindingLane = -1;
}

void selectNote(int j, int l, int add) {
    if (!add) clearSelection();
    bindingLane = -1;
    conflict = 0;
    int flag = 1 << l;
    if (selectedMask[j] & flag) {
        selectedMask[j] ^= flag;
        selectedCount--;
        if (j == activeNote && activeLane == l) {
            activeNote = -1;
            for (int i = NOTE_COUNT - 1; i >= 0; i--) if (selectedMask[i]) {
                activeNote = i;
                activeLane = 0;
                while (!(selectedMask[i] & (1 << activeLane))) activeLane++;
                break;
            }
        }
    }
    else {
        selectedMask[j] |= flag;
        activeNote = j;
        activeLane = l;
        selectedCount++;
    }
}

void captureLayout(Layout *v) {
    for (int i = 0; i < 8; i++) v->bindings[i] = bindings[i];
    for (int i = 0; i < NOTE_COUNT; i++) v->mainLane[i] = mainLane[i];
    for (int i = CHORD_BEGIN; i < CHORD_END; i++) v->chordMask[i] = chordMask[i];
}

int layoutChanged(Layout *v) {
    for (int i = 0; i < 8; i++) if (bindings[i] != v->bindings[i]) return 1;
    for (int i = 0; i < NOTE_COUNT; i++) if (mainLane[i] != v->mainLane[i]) return 1;
    for (int i = CHORD_BEGIN; i < CHORD_END; i++) if (chordMask[i] != v->chordMask[i]) return 1;
    return 0;
}

void restoreLayout(Layout *v) {
    for (int i = 0; i < 8; i++) bindings[i] = v->bindings[i];
    for (int i = 0; i < NOTE_COUNT; i++) mainLane[i] = v->mainLane[i];
    for (int i = CHORD_BEGIN; i < CHORD_END; i++) chordMask[i] = v->chordMask[i];
    clearSelection();
}

void pushUndo(void) {
    captureLayout(&history[undoHead]);
    undoHead = (undoHead + 1) % UNDO_LIMIT;
    if (undoCount < UNDO_LIMIT) undoCount++;
}

void undo(void) {
    if (!undoCount) return;
    undoHead = (undoHead + UNDO_LIMIT - 1) % UNDO_LIMIT;
    undoCount--;
    restoreLayout(&history[undoHead]);
}

// 先检查整批冲突，再统一提交，防止部分移动。
int moveSelection(int l) {
    int target = 1 << l;
    for (int j = 0; j < NOTE_COUNT; j++) if (selectedMask[j]) {
        int m = selectedMask[j];
        if ((m & (m - 1)) || ((laneMask(j) & ~m) & target)) {
            conflict = 1;
            return 0;
        }
    }
    for (int j = 0; j < NOTE_COUNT; j++) if (selectedMask[j]) {
        if (selectedMask[j] != target) {
            pushUndo();
            break;
        }
    }
    for (int j = 0; j < NOTE_COUNT; j++) if (selectedMask[j]) {
        if (inChordSection(j)) chordMask[j] = (chordMask[j] & ~selectedMask[j]) | target;
        if (selectedMask[j] & (1 << mainLane[j])) mainLane[j] = l;
        selectedMask[j] = target;
    }
    activeLane = l;
    conflict = 0;
    return 1;
}

void navigateSelection(int key) {
    int j = activeNote, l = activeLane;
    if (key == 38 || key == 40) {
        j += key == 38 ? 1 : -1;
        if (j < 0 || j >= NOTE_COUNT) return;
        l = mainLane[j];
    }
    else {
        int other = laneMask(j) & ~(1 << activeLane);
        if (!other) return;
        do { l = (l + (key == 37 ? 7 : 1)) % 8; } while (!(other & (1 << l)));
    }
    selectNote(j, l, 0);
    if (hitTimeUs[j] < pausedTimeUs || hitTimeUs[j] > pausedTimeUs + travelTimeUs()) {
        pausedTimeUs = hitTimeUs[j] - travelTimeUs() / 2;
        if (pausedTimeUs < 0) pausedTimeUs = 0;
    }
    done = 0;
}
