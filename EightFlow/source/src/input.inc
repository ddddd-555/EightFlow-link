// 暂停时优先处理音符选择，然后处理定位与物理键绑定。

void clickAt(int x, int y, int ctrl) {
    int actual = y;
    if (y >= 410 + heightDelta) y -= heightDelta;
    else if (y > 409) y = 409;
    if (y < 42) {
        if (x >= 452) {
            DestroyWindow(windowHandle);
            return;
        }
        if (x < 360) {
            SendMessageW(windowHandle, 0xa1, 2, 0);
            return;
        }
        alpha += x < 402 ? -15 : 15;
        if (alpha < 100) alpha = 100;
        if (alpha > 245) alpha = 245;
        SetLayeredWindowAttributes(windowHandle, 0, alpha, 2);
        viewPreferences(1);
        return;
    }
    if (x >= 16 && x < 130 && actual >= 43 && actual < 68) {
        showTotal = !showTotal;
        return;
    }
    int button = hitControl(x, actual - heightDelta);
    if (button >= SLOWER && button <= FASTER) {
        Word t = playbackTimeUs();
        int old = travelTimeUs();
        if (x < 188) speedTenths--;
        else if (x >= 412) speedTenths++;
        else speedTenths = 5 + ((x - 190) * 25 + 107) / 214;
        if (speedTenths < 5) speedTenths = 5;
        if (speedTenths > 30) speedTenths = 30;
        if (t < 0) {
            pausedTimeUs = t * travelTimeUs() / old;
            if (!paused) startTimeUs = clockUs() - pausedTimeUs;
        }
        if (!dragMode) viewPreferences(1);
        return;
    }
    if (button == PLAY_PAUSE) {
        toggle();
        return;
    }
    if (!paused) return;
    if (button == REPLAY) {
        play(1);
        return;
    }
    if (button == SAVE || button == RESET) {
        confirmLayout(button == SAVE);
        return;
    }
    for (int l = 0; l < 8; l++) if (x >= laneX(l) && x < laneX(l) + 50) {
        if (!ctrl && activeNote >= 0 && ((actual >= 100 && actual < 410 + heightDelta) || button >= FIRST_KEY)) {
            if (moveSelection(l)) clearSelection();
            return;
        }
        if (!ctrl && button >= FIRST_KEY) {
            bindingLane = l;
            SetFocus(windowHandle);
            return;
        }
        if (actual < 100 || actual >= 410 + heightDelta) return;
        int best = 14, hit = -1;
        for (int j = 0; j < NOTE_COUNT; j++) if (noteY[j] >= 0 && (laneMask(j) & (1 << l))) {
            int d = actual - noteY[j];
            if (d < 0) d = -d;
            if (d < best && d <= (isChord(j) && l != mainLane[j] ? 13 : 9)) {
                best = d;
                hit = j;
            }
        }
        if (hit >= 0) {
            selectNote(hit, l, ctrl);
            SetFocus(windowHandle);
            return;
        }
    }
    if (!ctrl) clearSelection();
}

void click(int x, int y) {
    clickAt(x, y, 0);
}

void handleKey(Word w, Word p) {
    if (paused && w == 'Z' && (GetKeyState(17) & 0x8000)) {
        if (!(p & 0x40000000)) undo();
        return;
    }
    if (w == 80 && !pauseHotkey && !(p & 0x40000000)) {
        toggle();
        return;
    }
    if (w == 27) {
        clearSelection();
        return;
    }
    if (paused && activeNote >= 0) {
        if (w >= 37 && w <= 40) {
            navigateSelection(w);
            return;
        }
        for (int i = 0; i < 8; i++) if (w == laneShortcuts[i]) {
            moveSelection(i);
            break;
        }
        return;
    }
    if (paused && bindingLane < 0 && (w == 37 || w == 39)) {
        if (w == 37) {
            int i = NOTE_COUNT - 1;
            while (i > 0 && hitTimeUs[i] >= pausedTimeUs) i--;
            pausedTimeUs = hitTimeUs[i];
        }
        else {
            int i = 0;
            while (i < NOTE_COUNT - 1 && hitTimeUs[i] <= pausedTimeUs) i++;
            pausedTimeUs = hitTimeUs[i];
        }
        done = 0;
        return;
    }
    if (paused && bindingLane >= 0 && canBindKey(w)) {
        if (bindings[bindingLane] != w) pushUndo();
        for (int j = 0; j < 8; j++) if (bindings[j] == w) bindings[j] = bindings[bindingLane];
        bindings[bindingLane] = w;
        bindingLane = -1;
    }
}
