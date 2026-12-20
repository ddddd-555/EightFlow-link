// 窗口缩放和上下边缘独立拉伸。

int windowWidth(void) {
    return VIEW_WIDTH * scale / 100;
}

int logicalHeight(void) {
    return BASE_HEIGHT + heightDelta;
}

int windowHeight(void) {
    return logicalHeight() * scale / 100;
}

int clampHeight(int logical) {
    int max = screenHeight * 100 / scale;
    if (max > MAX_HEIGHT) max = MAX_HEIGHT;
    return logical < 460 ? 460 : logical > max ? max : logical;
}

void stretch(void) {
    int pt[2];
    GetCursorPos(pt);
    int d = pt[1] - startY;
    int pixels = initialRect[3] - initialRect[1] + (dragMode == DRAG_TOP ? -d : d);
    heightDelta = clampHeight((pixels * 100 + scale / 2) / scale) - BASE_HEIGHT;
    SetWindowPos(windowHandle, (Word)-1, initialRect[0], dragMode == DRAG_TOP ? initialRect[3] - windowHeight() : initialRect[1], windowWidth(), windowHeight(), 16);
}

void resize(int percent) {
    scale = percent < 50 ? 50 : percent > maxScale ? maxScale : percent;
    heightDelta = clampHeight(logicalHeight()) - BASE_HEIGHT;
    SetWindowPos(windowHandle, (Word)-1, 0, 0, windowWidth(), windowHeight(), 18);
}
