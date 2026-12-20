// 绘制、悬停和点击共用按钮矩形，纵坐标相对于标准窗口高度。

int laneX(int l) {
    return 42 + 54 * l + (l >= 4 ? 6 : 0);
}

int laneColor(int l) {
    return l < 4 ? ICE : FIRE;
}

typedef struct {
    int x, y, w, h;
} Rect;

enum Control {
    REPLAY, SAVE, RESET, PLAY_PAUSE, SLOWER, SLIDER, FASTER, FIRST_KEY, CONTROL_COUNT = FIRST_KEY + 8
};
const Rect controls[] = {
    [REPLAY]     = {42, 537, 100, 40},
    [SAVE]       = {154, 537, 100, 40},
    [RESET]      = {266, 537, 100, 40},
    [PLAY_PAUSE] = {370, 537, 80, 40},
    [SLOWER]     = {148, 461, 40, 36},
    [SLIDER]     = {188, 461, 224, 36},
    [FASTER]     = {412, 461, 40, 36}
};

int enabled(int id) {
    return id >= 0 && id < CONTROL_COUNT && (paused || (id >= PLAY_PAUSE && id < FIRST_KEY));
}

Rect bounds(int i) {
    if (i == PLAY_PAUSE && paused) {
        Rect pausedButton = {376, 537, 100, 40};
        return pausedButton;
    }
    if (i < FIRST_KEY) return controls[i];
    Rect key = {laneX(i - FIRST_KEY), 413, 50, 43};
    return key;
}

int hitControl(int x, int y) {
    for (int i = 0; i < CONTROL_COUNT; i++) {
        if (!enabled(i)) continue;
        Rect r = bounds(i);
        if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) return i;
    }
    return -1;
}
