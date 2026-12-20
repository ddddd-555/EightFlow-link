#include "files.inc"
// Window preferences never write draft notes or bindings.
void viewPreferences(int write) {
    if (!iniPath[0]) return;
    WideChar v[12] = {65 + alpha / 16, 65 + alpha % 16, 65 + speedTenths - 5, 65 + scale / 16, 65 + scale % 16, 65 + logicalHeight() / 256, 65 + logicalHeight() / 16 % 16, 65 + logicalHeight() % 16, 0};
    if (write) {
        WritePrivateProfileStringW(L"EightFlow", L"view08", v, iniPath);
        return;
    }
    if (GetPrivateProfileStringW(L"EightFlow", L"view08", L"", v, 12, iniPath) != 8) return;
    int a = (v[0] - 65) * 16 + v[1] - 65, b = (v[3] - 65) * 16 + v[4] - 65;
    if (a >= 100 && a <= 245) alpha = a;
    if (v[2] >= 65 && v[2] <= 90) speedTenths = v[2] - 60;
    if (b >= 50 && b <= 200) scale = b > maxScale ? maxScale : b;
    heightDelta = clampHeight((v[5] - 65) * 256 + (v[6] - 65) * 16 + v[7] - 65) - BASE_HEIGHT;
}

void confirmLayout(int saving) {
    modal = 1;
    hoveredControl = -1;
    int answer = MessageBoxW(windowHandle, saving ? L"保存当前键位绑定和全部音符分轨？下次启动将使用这份设置。" : L"恢复上次保存的键位绑定和音符分轨？当前未保存的修改将被替换。", saving ? L"确认保存" : L"确认重置", 0x40121);
    if (answer == 1) {
        if (saving) {
            saveLayout();
            if (saveFailed) MessageBoxW(windowHandle, L"无法写入配置。当前编辑仍保留，请检查写入权限。", L"保存失败", 0x40010);
        }
        else {
            if (layoutChanged(&baseline)) pushUndo();
            restoreLayout(&baseline);
        }
    }
    modal = 0;
}
