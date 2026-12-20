# EightFlow · ADOFAI 转换版

基于 EightFlow 0.9 的 Windows x64 扩展。解压到可写文件夹后使用。沿用无声下落模式，无判定、无自动按键，不需要音乐和贴图。

## 直接体验

双击 examples/Chords-EightFlow/EightFlow.exe。21 个落点共 36 键，含单押、双押和三押。第二份 examples/56s-Reactor-EightFlow/EightFlow.exe 是上一版日蚀反应堆原文件的转换结果，139 个单押，首末相距 35.5 秒。原谱之前存在的事件错位原样保留。两个示例都无需 Python。

## 转换自己的文件

1. 需要 Python 3.9 或更新版本（含 Tcl/Tk）。保留 player 子目录。无需 pip 安装。
2. 双击 Convert.cmd 打开窗口，点击「添加谱面」选择一个或多个 .adofai 文件。也可拖文件到 Convert.cmd 预先选中。启动时的命令行窗口会随转换器关闭。
3. 点击「选择目录」或输入完整输出路径。默认留空，必须自行指定。列表显示各个目标文件夹名，遇到重名依次追加 -2、-3，不覆盖既有存档。
4. 按需调整多押角度和时间上限，点击「开始转换」。完成后点「打开结果」。单份成功时打开生成的子目录，多份成功时打开输出父目录。
5. 运行结果目录内的 EightFlow.exe。保留整个结果文件夹即可复制到其他 Windows x64 电脑。

PowerShell 直接转换（不弹窗，-o 指定输出父目录）

    py -3 .\convert.py ".\谱面.adofai" -o "D:\我的谱面" --angle 30 --ms 80

该命令生成 D:\我的谱面\谱面-EightFlow。未提供输出目录时会进入界面。支持多个输入文件。

--ms 0 禁用合押。--intervals 350,220,160,120,100,80,70 可替换各指加入门槛，程序默认采用 0.9 自带值，不读取旧版全局配置。

## 编辑

P 暂停或继续，Ctrl+Alt+Q 退出。暂停后滚轮微调、拖进度条定位。单击音符后按 A S D F J K L 分号，或点目标轨道。Ctrl 加单击多选，Esc 清空，Ctrl+Z 最多撤销 64 步。上下切换主键，左右循环同组音符。附加键有黄框。来自同组的键不能重叠。保存、重置都有确认，退出前要手动保存。可拖窗口上下边缘、右下角，Ctrl 加滚轮缩放。调速仅改变下落速度。

## 数据设计

- chart.json 是转换快照。groups 按时间递增，timeUs 为以首键为 0 的整数微秒。组内 notes[0] 为主键，其余为附加键。每键包含原始 floor、sourceUs、前一键到本键的 gapUs、有效旋转角 sweepDeg、BPM 和初始 lane。首键的角度与间隔用 0 作占位。offsetMs 仅记录原谱偏移。lane 从左到右为 0 至 7。mainLane 是主轨，laneMask 的第 n 位代表第 n 轨。
- chart.ef 为实际播放数据，小端序。文件头为 EF01、uint32 组数、uint32 结束微秒，每组依次为 uint32 timeUs、uint8 mainLane、uint8 laneMask。直接改 JSON 不改变播放。
- 布局保存至同目录 layout.efsave，含谱面校验值、八键绑定和每组主轨与掩码。视图参数写入 view.ini。存档不改时间或物量，同组附加键在播放器内按轨道区分，不追踪附加键之间的身份互换。
- 普通双球按有效旋转角和当前 BPM 算时间。绝对时间累计后舍入微秒。相邻原键满足两个上限就接入同一组，按每一对连续判断，因此三押首尾可超过 100 ms。对齐组首，后续组不提前。超过八押显式报错。
- 取相邻组首的间隔判断可用指位。末组沿用前一个组间隔，独组使用 500 ms。播放尾留最多 500 ms。按 0.9 左右交替，参与指位数量改变时重置指针。附加键不推进轮换，优先同手 1、3、2、4，再另一手，避开前后主键，宽押无空位时才放宽相邻限制。不会额外生成固定双押。

## 支持范围与检查

支持负角度和超过一圈的方向角，999 保留为中旋标记。支持常规双球 angleData、普通方向 pathData、单个 999 中旋、Twirl、整格 SetSpeed（绝对及倍率）。Pause 按额外拍数，Hold 按每单位两拍累加，仅显示按下时刻，不绘制长条或松键。按谱面原速计算，不模拟音高、游戏速度或设备延迟。部分特殊机制如多球、自由移动、带角度偏移的变速会报错。复杂事件组合及模组谱未完整模拟。上限 65,536 组、35 分钟。

运行 python test_convert.py 检查转换及 0.9 默认排键。source 内含 C 源码与 Linux x64 构建脚本，按 build.py 开头依赖构建后将生成的 EightFlow.exe 复制到 player。source/test.c 采用模拟文件接口，可在 source 下编译后从示例 Chords-EightFlow 目录运行。

    gcc -Os -fshort-wchar -ffunction-sections -Wl,--gc-sections test.c -o /tmp/ef-test
    (cd ../examples/Chords-EightFlow && /tmp/ef-test)
