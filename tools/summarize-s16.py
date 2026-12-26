#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Summarize S16 callbacks from a Tank Run Control Center log, without changing it."""

import argparse
from collections import Counter
from dataclasses import dataclass, field
from pathlib import Path
import re


PREFIX = re.compile(r"^L [^\n]+?: \[tankdirector_menu\.smx\] \[[\d.]+\] (?:EVENT )?")
LOAD = re.compile(r"插件已加载 v([^：\s]+)")
TRACK = re.compile(r"跟踪 Tank 客户端#(\d+) userid=(\d+) AI=[是否]（([^）]+)）")
BIRTH = re.compile(r"Tank 出生：userid=(\d+)\b")
CLEAN = re.compile(r"(?:清理 Tank 槽位 客户端#|Tank 死亡：#)(\d+)\b")
LABELS = {
    "拳种改选": "拳种改选",
    "投石选型": "投石选型",
    "投石视角锁定": "视角锁定",
    "投石释放后": "离手后回调",
    "拳击命中": "拳击命中前回调",
}
EVENT = re.compile(r"(" + "|".join(LABELS) + r")：Tank[#=](-?\d+)\b")
CHOICE = re.compile(r" 原版=(\d+) 实际=(\d+)(?: 锁定模式=(\d+))?")


@dataclass
class Counts:
    numbers: Counter = field(default_factory=Counter)
    first: dict = field(default_factory=dict)

    def add(self, label, line):
        self.numbers[label] += 1
        self.first.setdefault(label, line)


@dataclass
class Segment:
    version: str
    start: int
    end: int = 0
    totals: Counts = field(default_factory=Counts)
    lives: dict = field(default_factory=dict)
    examples: dict = field(default_factory=dict)
    choices: Counts = field(default_factory=Counts)


def read_segments(stream):
    segment = Segment("unknown", 1)
    active = {}
    for line, raw in enumerate(stream, 1):
        prefix = PREFIX.match(raw)
        segment.end = line
        if not prefix:
            continue
        message = raw[prefix.end():].strip()
        loaded = LOAD.match(message)
        if loaded:
            segment.end = line - 1
            if segment.version != "unknown" or segment.totals.numbers:
                yield segment
            segment = Segment(loaded[1], line, line)
            active.clear()
            continue
        if message.startswith(("地图开始", "地图结束", "回合开始", "回合结束")):
            active.clear()
            continue
        tracked = TRACK.match(message)
        if tracked:
            slot, uid, reason = tracked.groups()
            active[slot] = (uid, line if reason == "tank_spawn 事件" else None)
            continue
        birth = BIRTH.match(message)
        if birth:
            for slot, (uid, _) in active.items():
                if uid == birth[1]:
                    active[slot] = (uid, line)
            continue
        ended = CLEAN.match(message)
        if ended:
            active.pop(ended[1], None)
            continue
        event = EVENT.match(message)
        if event:
            label, slot = event.groups()
            uid, born = active.get(slot, (None, None))
            key = (slot, uid, born)
            if key not in segment.lives:
                segment.lives[key] = Counts()
            segment.lives[key].add(label, line)
            segment.totals.add(label, line)
            segment.examples.setdefault(label, (line, message))
            choice = CHOICE.match(message, event.end())
            if choice:
                original, actual, mode = choice.groups()
                detail = f"{label} {original}→{actual}"
                if mode is not None:
                    detail += f" (锁定模式 {mode})"
                segment.choices.add(detail, line)
    if segment.version != "unknown" or segment.totals.numbers:
        yield segment


def show(segment):
    print(f"v{segment.version}  L{segment.start}–L{segment.end}")
    print("  " + "  ".join(f"{name}={segment.totals.numbers[key]}" for key, name in LABELS.items()))
    if not segment.examples:
        return
    for choice, n in sorted(segment.choices.numbers.items()):
        print(f"  {choice} ×{n}  L{segment.choices.first[choice]}")
    print("  槽位 / userid / 出生行    事件次数@首次行号")
    for (slot, uid, born), counts in segment.lives.items():
        values = "  ".join(f"{LABELS[k]}={n}@{counts.first[k]}" for k, n in counts.numbers.items())
        print(f"  {slot} / {uid or '—'} / {born or '—'}    {values}")
    for label in LABELS:
        if label in segment.examples:
            line, message = segment.examples[label]
            print(f"  L{line} {message}")


def main():
    parser = argparse.ArgumentParser(description="按插件加载段和 Tank 身份汇总 S16 日志。默认显示最后一次加载。")
    parser.add_argument("log", type=Path, help="tankrun_control.log 路径")
    parser.add_argument("--version", help="显示这个版本的所有加载段，例如 2.2.9-dev")
    args = parser.parse_args()
    found = False
    last = None
    try:
        with args.log.open(encoding="utf-8-sig") as stream:
            for segment in read_segments(stream):
                last = segment
                if args.version and segment.version == args.version:
                    show(segment)
                    found = True
    except (OSError, UnicodeError) as error:
        parser.exit(1, f"无法读取日志：{error}\n")
    if not args.version and last:
        show(last)
        found = True
    if not found:
        parser.exit(1, "没有对应的插件加载段或 S16 事件。\n")
    print("次数按日志行统计。投石选型包含沿用原序列，离手取释放后回调，命中取拳击命中前回调。")
    print("同一出生可有多次攻击。以上计数无法逐次对应，也无法直接计算命中率。空白身份表示日志未提供归属。")


if __name__ == "__main__":
    main()
