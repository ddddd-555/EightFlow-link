// 播放时钟不依赖绘制帧率。调速仅影响预落时间。


Word clockUs(void) {
    Word t;
    QueryPerformanceCounter(&t);
    return t / clockFrequency * 1000000 + t % clockFrequency * 1000000 / clockFrequency;
}

Word playbackTimeUs(void) {
    if (paused) return pausedTimeUs;
    Word t = clockUs() - startTimeUs;
    if (t >= DURATION_US) {
        pausedTimeUs = DURATION_US;
        paused = done = 1;
        SetLayeredWindowAttributes(windowHandle, 0, 245, 2);
        return pausedTimeUs;
    }
    return t;
}

void play(int restart) {
    if (restart || done) {
        pausedTimeUs = -travelTimeUs();
        done = 0;
    }
    startTimeUs = clockUs() - pausedTimeUs;
    paused = 0;
    clearSelection();
    SetLayeredWindowAttributes(windowHandle, 0, alpha, 2);
}

void toggle(void) {
    if (paused) play(0);
    else {
        pausedTimeUs = playbackTimeUs();
        paused = 1;
        SetLayeredWindowAttributes(windowHandle, 0, 245, 2);
    }
}

void seekFromX(int x) {
    pausedTimeUs = (Word)(x - 20) * DURATION_US / 480;
    if (pausedTimeUs < 0) pausedTimeUs = 0;
    if (pausedTimeUs >= DURATION_US) pausedTimeUs = DURATION_US;
    done = pausedTimeUs == DURATION_US;
    bindingLane = -1;
}
