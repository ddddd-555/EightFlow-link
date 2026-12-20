"""ADOFAI -> EightFlow. Python 3.9+, standard library only."""
import argparse
from collections import defaultdict
from decimal import Decimal as D, DecimalException, ROUND_HALF_UP
import json
from pathlib import Path
import re
import shutil
import struct
import sys

ROOT = Path(__file__).resolve().parent
DIRECTIONS = {ch: i * 15 for i, ch in enumerate("RpJEToUqGQHWLxNZFVDYBCMA")}
DIRECTIONS["!"] = 999
PRIORITY = (5, 2, 3, 4, 6, 1, 7, 0)
LIMITS = (350, 220, 160, 120, 100, 80, 70)


def read_level(path):
    # Only clean comments and trailing commas outside quoted strings.
    raw = path.read_text(encoding="utf-8-sig")
    quoted = r'"(?:[^"\\]|\\.)*"'
    def clean(m):
        return m[0] if m[0].startswith('"') else ' '
    raw = re.sub(quoted + r'|//[^\n]*|/\*[\s\S]*?\*/', clean, raw)
    raw = re.sub(quoted + r'|,(?=\s*[}\]])', clean, raw)
    return json.loads(raw, parse_float=D)


def directions(level):
    result = []
    if level.get("angleData"):
        for index, raw in enumerate(level["angleData"], 1):
            try:
                if isinstance(raw, bool):
                    raise ValueError
                angle = D(str(raw))
                if not angle.is_finite():
                    raise ValueError
                # 999 denotes a midspin. Decimal remainder keeps the dividend sign.
                if angle != 999:
                    angle %= 360
                    if angle < 0:
                        angle += 360
            except (DecimalException, ValueError) as exc:
                raise ValueError(f"第 {index} 格角度无效：{raw!r}") from exc
            result.append(angle)
        return result
    for ch in level.get("pathData", ""):
        if ch not in DIRECTIONS:
            raise ValueError(f"未支持的相对方向 {ch}，请先用编辑器另存为 angleData")
        result.append(D(DIRECTIONS[ch]))
    return result


def micros(t):
    return int(t.to_integral_value(rounding=ROUND_HALF_UP))


def timeline(level):
    angles = directions(level)
    if not angles:
        raise ValueError("未找到轨道，请检查 angleData 或 pathData")
    if angles[0] == 999:
        raise ValueError("第 1 格不能是中旋标记 999")
    actions = defaultdict(list)
    for e in level.get("actions", []):
        if e.get("active", True) in (False, "Disabled", "False"):
            continue
        kind = e["eventType"]
        if kind in ("MultiPlanet", "FreeRoam", "AutoPlayTiles", "SetPlanetRotation", "SetPlanetCount"):
            raise ValueError(f"第 {e['floor']} 格存在暂不支持的 {kind}")
        if kind in ("Twirl", "SetSpeed", "Pause", "Hold"):
            if e.get("angleOffset", 0) or e.get("eventTag"):
                raise ValueError(f"第 {e['floor']} 格的 {kind} 含偏移或事件标签，请先展开")
            actions[e["floor"]].append(e)
    bpm = D(level["settings"]["bpm"])
    if bpm <= 0:
        raise ValueError("初始 BPM 必须大于零")
    time = D(0)
    direction = 1
    prev = None
    midspin = False
    pause = hold = D(0)
    for i, angle in enumerate(angles):
        for e in actions[i]:
            kind = e["eventType"]
            if kind == "SetSpeed":
                if e.get("speedType", "Bpm") == "Multiplier":
                    bpm *= D(e["bpmMultiplier"])
                else:
                    bpm = D(e["beatsPerMinute"])
                if bpm <= 0:
                    raise ValueError(f"第 {i} 格 BPM 无效")
            elif kind == "Twirl":
                direction *= -1
            elif kind == "Pause":
                pause += D(e["duration"])
            else:
                hold += D(e["duration"])
        if angle == 999:
            if midspin:
                raise ValueError(f"第 {i+1} 格出现连续 999")
            midspin = True
            continue
        sweep = gap = D(0)
        if prev is not None:
            sweep = (720 + (0 if midspin else 180) + direction * (prev - angle)) % 360 or D(360)
            beats = sweep / 180 + pause + 2 * hold
            gap = beats * 60000000 / bpm
            if gap <= 0:
                raise ValueError(f"第 {i+1} 格间隔无效")
            time += gap
        yield dict(floor=i+1, sourceUs=micros(time), sweepDeg=float(sweep),
                   gapUs=micros(gap), bpm=float(bpm)), gap
        prev, midspin = angle, False
        pause = hold = D(0)


def group_hits(level, max_angle=30, max_ms=100):
    groups = []
    for note, gap in timeline(level):
        # Compare adjacent original hits, never the rounded group times.
        if not groups or note["sweepDeg"] > max_angle or gap > max_ms * 1000:
            groups.append(dict(timeUs=note["sourceUs"], notes=[]))
        group = groups[-1]
        if len(group["notes"]) >= 8:
            raise ValueError(f"第 {note['floor']} 格形成超过八押的连续组，请降低阈值")
        group["notes"].append(note)
    return groups


def arrange(groups, limits=LIMITS):
    times = [g["timeUs"] for g in groups]
    gaps = [b-a for a, b in zip(times, times[1:])]
    gaps.append(gaps[-1] if gaps else 500000)
    last_hand = None
    active = 0
    for group, gap in zip(groups, gaps):
        if gap <= 0:
            raise ValueError("两个独立落点的间距小于微秒精度")
        n = 1 + sum(gap < ms * 1000 for ms in limits)
        if n != active:
            cursor = [0, 0]
            active = n
        hand = 1 if last_hand is None or n == 1 else 1-last_hand
        choices = [lane for lane in PRIORITY[:n] if lane // 4 == hand]
        group["mainLane"] = choices[cursor[hand]]
        cursor[hand] = (cursor[hand] + 1) % len(choices)
        last_hand = hand
    for i, group in enumerate(groups):
        main = group["mainLane"]
        adjacent = {groups[j]["mainLane"] for j in (i-1, i+1) if 0 <= j < len(groups)}
        hands = ((3, 1, 2, 0), (4, 6, 5, 7))
        order = hands[main//4] + hands[1-main//4]
        # Only relax the neighbour preference for very wide chords.
        lanes = [main] + sorted((x for x in order if x != main), key=lambda x: x in adjacent)
        for note, lane in zip(group["notes"], lanes):
            note["lane"] = lane
        group["laneMask"] = sum(1 << n["lane"] for n in group["notes"])
    return times[-1] + min(gaps[-1], 500000)


def destination(parent, source, reserved=()):
    """Find a free chart folder without writing during preview."""
    stem = source.stem + "-EightFlow"
    candidate = parent / stem
    number = 1
    while candidate in reserved or candidate.exists() or candidate.is_symlink():
        number += 1
        candidate = parent / f"{stem}-{number}"
    return candidate


def convert(path, output, max_angle=30, max_ms=100, limits=LIMITS):
    if not output:
        raise ValueError("请选择输出目录")
    parent = Path(output).expanduser().resolve()
    level = read_level(path)
    groups = group_hits(level, max_angle, max_ms)
    duration = arrange(groups, limits)
    if len(groups) > 65536 or duration > 2100000000:
        raise ValueError("播放器上限为 65536 组、35 分钟")
    doc = dict(format="EightFlow/1", source=path.name, offsetMs=float(level["settings"].get("offset",0)),
               timeOrigin="firstHit", maxAngle=max_angle, maxMs=max_ms, intervalsMs=limits,
               durationUs=duration, groups=groups)
    payload = b"".join(struct.pack("<IBB", g["timeUs"],g["mainLane"],g["laneMask"]) for g in groups)
    data = struct.pack("<4sII", b"EF01", len(groups), duration) + payload
    parent.mkdir(parents=True, exist_ok=True)
    while True:
        out = destination(parent, path)
        try:
            out.mkdir()
            break
        except FileExistsError:
            continue
    try:
        (out/"chart.json").write_text(json.dumps(doc, indent=2, ensure_ascii=False), encoding="utf-8")
        (out/"chart.ef").write_bytes(data)
        shutil.copyfile(ROOT/"player"/"EightFlow.exe", out/"EightFlow.exe")
    except Exception:
        for name in ("chart.json", "chart.ef", "EightFlow.exe"):
            (out/name).unlink(missing_ok=True)
        out.rmdir()
        raise
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", type=Path)
    parser.add_argument("--angle", type=float, default=30)
    parser.add_argument("--ms", type=float, default=100)
    parser.add_argument("--intervals", default="350,220,160,120,100,80,70")
    parser.add_argument("-o", "--output", type=Path, help="输出父目录，未指定时打开图形界面")
    args = parser.parse_args()
    if not 0 <= args.angle <= 360 or not 0 <= args.ms <= 10000:
        parser.error("角度范围 0~360，毫秒范围 0~10000")
    limits = tuple(map(int,args.intervals.split(",")))
    if len(limits)!=7 or min(limits)<=0 or list(limits)!=sorted(set(limits),reverse=True):
        parser.error("需要七个递减的正整数阈值")
    if not args.files or not args.output:
        from gui import launch
        return launch(args.files, args.output, args.angle, args.ms, limits)
    failed = False
    for path in args.files:
        try:
            print(convert(path.resolve(), args.output, args.angle, args.ms, limits))
        except (OSError, ValueError, KeyError, TypeError, ArithmeticError) as err:
            print(f"{path} 转换失败：{err}", file=sys.stderr)
            failed = True
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
