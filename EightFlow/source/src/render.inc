// 从上往下绘制。noteY 缓存音符中心，供暂停时的鼠标命中测试使用。

int rgb(int c) {
    return (c >> 16) | (c & 0xff00) | ((c & 255) << 16);
}

void box(int x, int y, int w, int h, int r, int c) {
    if (w <= 0 || h <= 0) return;
    y += drawOffsetY;
    SetDCBrushColor(dc, rgb(c));
    RoundRect(dc, x, y, x + w, y + h, r, r);
}

void label(int x, int y, int w, int h, int size, int color, const WideChar *s) {
    y += drawOffsetY;
    int rect[] = {x, y, x + w, y + h};
    SelectObject(dc, font[size]);
    SetTextColor(dc, rgb(color));
    DrawTextW(dc, s, -1, rect, 0x825);
}

int digits(WideChar *out, int n) {
    int i=0, factor=1;
    while (factor<=n/10) factor*=10;
    for (;factor;factor/=10) out[i++]='0'+(n/factor)%10;
    out[i]=0;
    return i;
}
void number(int x, int y, int w, int size, int color, int n) {
    WideChar str[16];
    digits(str,n);
    label(x,y,w,30,size,color,str);
}
void drawHeader(int t) {
    int ms=t<0?0:t/1000;
    int marker=20+(Word)(t<0?0:t)*480/DURATION_US;
    WideChar stamp[18];
    int pos=digits(stamp,ms/60000);
    stamp[pos++]=':';
    stamp[pos++]='0'+ms/10000%6;
    stamp[pos++]='0'+ms/1000%10;
    stamp[pos++]='.';
    stamp[pos++]='0'+ms/100%10;
    stamp[pos++]='0'+ms/10%10;
    stamp[pos]=0;
    box(16, 43, 114, 25, 12, showTotal ? 0x184458 : 0x192a40);
    label(19, 42, 80, 27, 0, showTotal ? ICE : WHITE, L"显示总物量");
    box(98, 49, 26, 13, 13, showTotal ? ICE : 0x506582);
    box(showTotal ? 112 : 100, 51, 9, 9, 9, showTotal ? INK : WHITE);
    int hits = landedCount(t);
    WideChar countText[32];
    int len=digits(countText,hits);
    if(showTotal) {
        countText[len++]=' ';
        countText[len++]='/';
        countText[len++]=' ';
        len+=digits(countText+len,totalKeys);
    }
    label(154,40,212,30,len>9?1:2,ICE,countText);
    if (selectedCount) {
        
        label(334, 41, 39, 30, 0, GOLD, L"已选");
        number(373, 41, 39, 0, GOLD, selectedCount);
    }
    label(412, 41, 102, 30, 1, WHITE, stamp);
    box(20, 80, 481, 6, 6, 0x304561);
    box(20, 80, marker - 20, 6, 6, ICE);
    for (int i = 1; i < 8; i++) box(19 + 60 * i, 78, 2, 10, 1, INK);
    box(marker - 8, 75, 17, 17, 16, paused ? GOLD : WHITE);
    label(10, 7, 153, 32, 2, WHITE, L"EIGHT FLOW");
    label(165, 7, 88, 32, 1, paused ? GOLD : ICE, done ? L"已结束" : paused ? L"已暂停" : t < 0 ? L"准备" : L"播放中");
    label(360, 8, 42, 30, 1, MUTED, L"−");
    label(402, 8, 42, 30, 1, MUTED, L"+");
    label(460, 6, 46, 32, 2, WHITE, L"×");
    WideChar zoom[] = {'0' + scale / 100, '0' + scale / 10 % 10, '0' + scale % 10, '%', 0};
    label(251, 7, 66, 32, 0, MUTED, zoom + (scale < 100));
}

void drawNotes(int t, int *age) {
    for (int i = 0; i < 8; i++) {
        age[i] = 999999;
        box(laneX(i), 105, 50, 303 + heightDelta, 10, i < 4 ? 0x102238 : 0x261c2a);
        for (int y = 143; y < 400 + heightDelta; y += 62) box(laneX(i) + 3, y, 44, 1, 0, i < 4 ? 0x1d364a : 0x402936);
    }
    for (int j = 0; j < NOTE_COUNT; j++) {
        noteY[j] = -100;
        for (int l = 0; l < 8; l++) if (laneMask(j) & (1 << l)) {
            int dt = hitTimeUs[j] - t;
            int gap = (j + 1 < NOTE_COUNT ? hitTimeUs[j + 1] : DURATION_US) - hitTimeUs[j];
            if (dt <= 0 && -dt < gap && -dt < age[l]) age[l] = -dt;
            if (dt < 0 || dt > travelTimeUs()) continue;
            int y = 390 + heightDelta - (Word)dt * (275 + heightDelta) / travelTimeUs(), x = laneX(l);
            noteY[j] = y;
            if (isChord(j) && l != mainLane[j]) {
                box(x - 2, y - 13, 54, 26, 12, 0xffe600);
                box(x + 1, y - 9, 48, 18, 9, INK);
            }
            box(x + 1, y - 8, 48, 16, 8, (selectedMask[j] & (1 << l)) ? GOLD : laneColor(l));
            box(x + 6, y - 6, 38, 3, 3, WHITE);
            if (selectedMask[j] & (1 << l)) box(x + 10, y - 1, 30, 5, 4, INK);
            if (j == activeNote && activeLane == l) box(x + 22, y - 1, 6, 5, 3, WHITE);
        }
    }
}

void drawKeys(int *age) {
    box(38, 389, 444, 3, 2, WHITE);
    for (int i = 0; i < 8; i++) {
        int x = laneX(i), lit = age[i] < 100000 && bindingLane < 0 && activeNote < 0;
        litLane[i] = lit;
        if (lit) box(x, 387, 50, 7, 5, laneColor(i));
        box(x, 413, 50, 43, 12, bindingLane == i ? GOLD : lit ? laneColor(i) : i < 4 ? 0x1b4057 : 0x50303a);
        int k = bindings[i];
        WideChar name[4] = {k, 0};
        if (k == 32) {
            name[0] = 'S';
            name[1] = 'P';
        }
        if (k >= 37 && k <= 40) name[0] = 0x2190 + k - 37;
        if (k >= 96 && k <= 111) {
            name[0] = 'N';
            name[1] = "0123456789*+,-./"[k - 96];
            if (k >= 109) name[1] = "-./"[k - 109];
        }
        if (k >= 186 && k <= 192) name[0] = ";=,-./`"[k - 186];
        if (k >= 219 && k <= 222) name[0] = "[\\]'"[k - 219];
        label(x, 413, 50, 43, 2, lit || bindingLane == i ? INK : laneColor(i), bindingLane == i ? L"…" : name);
    }
}

void drawSpeed(void) {
    WideChar rate[] = {'0' + speedTenths / 10, '.', '0' + speedTenths % 10, 0xd7, 0};
    label(10, 461, 80, 35, 1, MUTED, L"下落速度");
    label(88, 461, 60, 35, 1, ICE, rate);
    label(148, 461, 40, 35, 2, WHITE, L"−");
    box(190, 477, 215, 4, 4, 0x314258);
    int dx = (speedTenths - 5) * 214 / 25;
    if (dx) box(190, 477, dx, 4, 4, ICE);
    box(183 + dx, 472, 14, 14, 14, ICE);
    label(412, 461, 40, 35, 2, WHITE, L"+");
}

const WideChar *editorHint() {
    if (saveFailed) return L"设置未保存，当前仍可使用";
    if (bindingLane >= 0) return L"按下新键  ·  P 已保留  ·  Esc 取消";
    if (conflict) return L"同一时刻的两键不能重叠，请改选轨道或取消其中一键";
    if (activeNote >= 0) return L"ASDF JKL; 换轨    ↑↓ 主键    ←→ 同组    Esc 取消";
    return L"Ctrl + 单击多选    /    Ctrl + Z 撤销    /    点击键帽改键";
}

void drawButton(int id, int color, const WideChar *text) {
    Rect r = bounds(id);
    label(r.x, r.y, r.w, r.h, 1, color, text);
}

void drawFooter(void) {
    if (paused) {
        label(0, 499, VIEW_WIDTH, 31, 0, saveFailed ? FIRE : GOLD, editorHint());
        int dirty = layoutChanged(&baseline);
        drawButton(REPLAY, WHITE, L"重播");
        drawButton(SAVE, dirty ? GOLD : WHITE, L"保存");
        Rect save = bounds(SAVE);
        if (dirty) box(save.x + save.w - 22, save.y + 16, 7, 7, 7, GOLD);
        drawButton(RESET, MUTED, L"重置");
    }
    else {
        label(0, 499, VIEW_WIDTH, 31, 0, MUTED, L"拖动标题移动   /   上下边缘调高度   /   右下角缩放");
        label(0, 537, 360, 40, 1, MUTED, pauseHotkey && quitHotkey ? L"P 暂停    ·    Ctrl+Alt+Q 退出" : L"快捷键冲突，请用窗口按钮");
    }
    for (int i = 0; i < 3; i++) for (int j = 0; j <= i; j++) box(512 - j * 5, 582 - (i - j) * 5, 3, 3, 1, MUTED);
    if (paused) {
        Rect r = bounds(PLAY_PAUSE);
        box(r.x, r.y, r.w, r.h, 12, ICE);
        drawButton(PLAY_PAUSE, INK, done ? L"重播" : L"继续");
    }
    else {
        box(370, 538, 77, 37, 12, ICE);
        label(370, 538, 81, 37, 1, INK, L"暂停");
    }
    if (enabled(hoveredControl)) {
        Rect r = bounds(hoveredControl);
        drawOffsetY = 0;
        box(0, MAX_HEIGHT + 1, 5, 5, 0, 0xb3edff);
        GdiAlphaBlend(dc, r.x, r.y + heightDelta, r.w, r.h, dc, 1, MAX_HEIGHT + 2, 1, 1, 0x00480000);
    }
}

void render(int t) {
    drawOffsetY = 0;
    box(0, 0, VIEW_WIDTH, logicalHeight(), 0, INK);
    box(221, 2, 78, 4, 4, 0x53647e);
    box(221, logicalHeight() - 6, 78, 4, 4, 0x53647e);
    int age[8];
    drawHeader(t);
    drawNotes(t, age);
    drawOffsetY = heightDelta;
    drawKeys(age);
    drawSpeed();
    drawFooter();
}
