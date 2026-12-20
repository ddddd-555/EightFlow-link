// Win32 消息分派、资源初始化和退出清理。

#define WM_DESTROY 2
#define WM_ERASEBKGND 20
#define WM_PAINT 15
#define WM_TIMER 0x113
#define WM_HOTKEY 0x312
#define WM_LBUTTONDOWN 0x201
#define WM_MOUSEMOVE 0x200
#define WM_MOUSELEAVE 0x2a3
#define WM_LBUTTONUP 0x202
#define WM_CAPTURECHANGED 0x215
#define WM_MOUSEWHEEL 0x20a
#define WM_KEYDOWN 0x100
Word windowProc(Word h, unsigned m, Word w, Word p) {
    switch (m) {
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        {
            Word ps[16];
            Word out = BeginPaint(h, ps);
            if (dc) {
                render((int)playbackTimeUs());
                SetStretchBltMode(out, 4);
                StretchBlt(out, 0, 0, windowWidth(), windowHeight(), dc, 0, 0, VIEW_WIDTH, logicalHeight(), 0xcc0020);
            }
            EndPaint(h, ps);
            return 0;
        }
    case WM_TIMER:
        if (w == 2) {
            SetWindowPos(h, (Word)-1, 0, 0, 0, 0, 19);
            return 0;
        }
        if (paused) return 0;
        break;
    case WM_HOTKEY:
        if (modal) return 0;
        if (w == 2) {
            DestroyWindow(h);
            return 0;
        }
        toggle();
        break;
    case WM_LBUTTONDOWN:
        {
            int x = (short)p * VIEW_WIDTH / windowWidth(), y = (short)(p >> 16) * logicalHeight() / windowHeight();
            if (x >= 493 && y >= logicalHeight() - 25) {
                dragMode = DRAG_SCALE;
                dragStartX = (short)p;
                dragStartY = (short)(p >> 16);
                initialScale = scale;
                SetCapture(h);
                return 0;
            }
            if (y < 10 || y >= logicalHeight() - 10) {
                int pt[2];
                GetCursorPos(pt);
                startY = pt[1];
                GetWindowRect(h, initialRect);
                dragMode = y < 10 ? DRAG_TOP : DRAG_BOTTOM;
                SetCapture(h);
                return 0;
            }
            if (y >= 70 && y <= 99) {
                if (paused) {
                    dragMode = DRAG_TIME;
                    SetCapture(h);
                    seekFromX(x);
                    SetFocus(h);
                }
                break;
            }
            if (y >= 461 + heightDelta && y < 497 + heightDelta && x >= 188 && x < 412) {
                dragMode = DRAG_SPEED;
                SetCapture(h);
            }
            clickAt(x, y, w & 8);
            break;
        }
    case WM_MOUSEMOVE:
        if (!dragMode) {
            int next = hitControl((short)p * VIEW_WIDTH / windowWidth(), (short)(p >> 16) * logicalHeight() / windowHeight() - heightDelta);
            if (next == hoveredControl) return 0;
            if (next >= 0) {
                Word track[] = {24LL + (2LL << 32), h, 0};
                TrackMouseEvent(track);
            }
            hoveredControl = next;
            break;
        }
        if (dragMode == DRAG_TIME) {
            if (paused) seekFromX((short)p * VIEW_WIDTH / windowWidth());
            break;
        }
        if (dragMode >= DRAG_TOP) {
            stretch();
            break;
        }
        if (dragMode == DRAG_SCALE) {
            int dx = ((short)p - dragStartX) * 100 / VIEW_WIDTH, dy = ((short)(p >> 16) - dragStartY) * 100 / logicalHeight();
            resize(initialScale + ((Word)dx * dx > (Word)dy * dy ? dx : dy));
        }
        else {
            int x = (short)p * VIEW_WIDTH / windowWidth();
            click(x < 190 ? 190 : x > 404 ? 404 : x, 478 + heightDelta);
        }
        break;
    case WM_MOUSELEAVE:
        hoveredControl = -1;
        break;
    case WM_LBUTTONUP:
        if (dragMode) {
            dragMode = DRAG_NONE;
            ReleaseCapture();
            viewPreferences(1);
        }
        return 0;
    case WM_CAPTURECHANGED:
        dragMode = DRAG_NONE;
        return 0;
    case WM_MOUSEWHEEL:
        if (w & 8) {
            resize(scale + ((short)(w >> 16) > 0 ? 5 : -5));
            viewPreferences(1);
            break;
        }
        if (paused) {
            pausedTimeUs += ((short)(w >> 16) > 0 ? -1 : 1) * 31250;
            if (pausedTimeUs < -travelTimeUs()) pausedTimeUs = -travelTimeUs();
            if (pausedTimeUs > DURATION_US-1) pausedTimeUs = DURATION_US-1;
            done = 0;
            bindingLane = -1;
        }
        break;
    case WM_KEYDOWN:
        handleKey(w, p);
        break;
    default:
        return DefWindowProcW(h, m, w, p);
    }
    InvalidateRect(h, (Word)0, 0);
    return 0;
}

void start(void) {
    Word inst = GetModuleHandleW((Word)0);
    Word wc[] = {0, (Word)windowProc, 0, inst, 0, LoadCursorW((Word)0, (Word)32512), 0, 0, (Word)L"EightFlow"};
    if (!RegisterClassW(wc)) ExitProcess(1);
    if (!loadChart()) {
        MessageBoxW(0, L"请将有效的 chart.ef 和 EightFlow.exe 放在同一目录。", L"EightFlow", 0x10);
        ExitProcess(3);
    }
    initializeBindings();
    screenHeight = GetSystemMetrics(1) - 50;
    maxScale = screenHeight * 100 / BASE_HEIGHT;
    int maxw = GetSystemMetrics(0) * 100 / VIEW_WIDTH;
    if (maxScale > maxw) maxScale = maxw;
    if (maxScale > 200) maxScale = 200;
    if (maxScale < 50) maxScale = 50;
    if (scale > maxScale) scale = maxScale;
    loadLayout();
    captureLayout(&baseline);
    viewPreferences(0);
    windowHandle = CreateWindowExW(0x80008, L"EightFlow", L"Eight Flow", 0x80000000, (GetSystemMetrics(0) - windowWidth()) / 2, (GetSystemMetrics(1) - windowHeight()) / 2, windowWidth(), windowHeight(), (Word)0, (Word)0, inst, (Word)0);
    if (!windowHandle) ExitProcess(2);
    Word out = GetDC(windowHandle);
    dc = CreateCompatibleDC(out);
    bitmap = CreateCompatibleBitmap(out, VIEW_WIDTH, MAX_HEIGHT + 8);
    ReleaseDC(windowHandle, out);
    previousBitmap = SelectObject(dc, bitmap);
    SelectObject(dc, GetStockObject(18));
    SelectObject(dc, GetStockObject(8));
    SetBkMode(dc, 1);
    for (int j = 0; j < 3; j++) font[j] = CreateFontW(j == 0 ? -13 : j == 1 ? -15 : -21, 0, 0, 0, j == 0 ? 400 : 700, 0, 0, 0, 1, 0, 0, 5, 0, L"Microsoft YaHei UI");
    QueryPerformanceFrequency(&clockFrequency);
    pauseHotkey = RegisterHotKey(windowHandle, 1, 0x4000, 'P');
    quitHotkey = RegisterHotKey(windowHandle, 2, 0x4003, 'Q');
    play(1);
    ShowWindow(windowHandle, 5);
    SetTimer(windowHandle, (Word)1, 15, (Word)0);
    SetTimer(windowHandle, (Word)2, 600, (Word)0);
    Word msg[8];
    while ((int)GetMessageW(msg, (Word)0, 0, 0) > 0) DispatchMessageW(msg);
    SelectObject(dc, previousBitmap);
    DeleteDC(dc);
    DeleteObject(bitmap);
    for (int j = 0; j < 3; j++) DeleteObject(font[j]);
    ExitProcess(0);
}
