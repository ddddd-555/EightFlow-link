// 单窗口共享状态。所有时间以微秒表示，坐标以缩放前的逻辑像素表示。
#define VIEW_WIDTH 520
#define BASE_HEIGHT 590
#define MAX_HEIGHT 2800
#define CAPACITY 65536
#define UNDO_LIMIT 64
#define CHORD_BEGIN 0
#define CHORD_END NOTE_COUNT
int NOTE_COUNT, DURATION_US, totalKeys;
#define ICE 0x64e5ff
#define FIRE 0xff9878
#define INK 0x0a101f
#define WHITE 0xf4f8ff
#define MUTED 0xa4b6d3
#define GOLD 0xffdf86

// 时间轴和轨道。固定快捷键不随物理绑定变化，186 是分号键。
const int laneShortcuts[] = {'A', 'S', 'D', 'F', 'J', 'K', 'L', 186};
int hitTimeUs[CAPACITY], mainLane[CAPACITY], bindings[8], chordMask[CAPACITY];
int keyCounts[CAPACITY], prefix[CAPACITY+1];
// 编辑快照不包含视图参数、播放位置或选区。
typedef struct {
    int bindings[8];
    unsigned char mainLane[CAPACITY];
    unsigned char chordMask[CAPACITY];
} Layout;

Layout baseline, history[UNDO_LIMIT];
int undoHead, undoCount;
int selectedMask[CAPACITY], selectedCount, conflict;
int bindingLane = -1, activeNote = -1, activeLane;
WideChar iniPath[1024];
int modal, saveFailed;

// 播放、绘制与窗口资源。
Word clockFrequency, startTimeUs, pausedTimeUs;
int paused, done, showTotal, speedTenths = 10;
Word windowHandle, dc, font[4], bitmap, previousBitmap;
int pauseHotkey, quitHotkey, alpha = 210;
int noteY[CAPACITY], litLane[8], drawOffsetY;
int heightDelta, screenHeight = 2000, scale = 100, maxScale = 200;

enum DragMode { DRAG_NONE, DRAG_SPEED, DRAG_SCALE, DRAG_TIME, DRAG_TOP, DRAG_BOTTOM };
enum DragMode dragMode;
int hoveredControl = -1;
int initialRect[4], startY, dragStartX, dragStartY, initialScale;
