#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Summarize a SourceMod tankrun_m08_probe.log without running the game."""

import argparse
import re
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path


HEADER = re.compile(
    r"\bM08 run=(\d+) arm=(\S+) tick=(-?\d+) gt=(-?[\d.]+) event=(\w+)\s*(.*)"
)


@dataclass
class Event:
    line: int
    tick: int
    time: str
    name: str
    fields: dict

    def describe(self):
        fields = " ".join(f"{k}={v}" for k, v in self.fields.items()
                          if k not in ("tank", "birth", "uid"))
        return f"L{self.line}  {self.time}s  {self.name} {fields}".rstrip()


def segments(lines):
    """A restarted plugin may reuse a run number and an arm label."""
    current = []
    identity = None
    for line_number, line in enumerate(lines, 1):
        match = HEADER.search(line.rstrip())
        if not match:
            if "M08 run=" in line:
                print(f"第 {line_number} 行的探针记录头不完整，后续记录另列一段", file=sys.stderr)
                if current:
                    yield identity, current
                    current = []
            continue
        run, arm, tick, time, name, payload = match.groups()
        row = Event(line_number, int(tick), time, name,
                    dict(re.findall(r"(\w+)=([^\s]+)", payload)))
        if current and (name == "BEGIN" or identity != (run, arm) or row.tick < current[-1].tick):
            yield identity, current
            current = []
        identity = run, arm
        current.append(row)
        if name == "END":
            yield identity, current
            current = []
    if current:
        yield identity, current


def summarize_birth(identity, rows):
    birth, tank, uid = identity
    print(f"  出生 {birth} / Tank #{tank} / userid {uid}")
    if not any(row.name == "SPAWN" for row in rows):
        print("    输入缺少这次出生的 SPAWN")
    if not any(row.name == "LIFE_END" for row in rows):
        print("    输入缺少这次出生的 LIFE_END")
    observations = Counter()
    pending = defaultdict(list)
    pairs = 0
    for row in rows:
        fields = row.fields
        if row.name in ("ACTIVITY_SEEN", "SEQUENCE_SEEN"):
            key = "activity" if row.name == "ACTIVITY_SEEN" else "model_sequence"
            observations[(key, fields.get(key, "?"))] += 1
            continue
        print(f"    {row.describe()}")
        if row.name not in ("RELEASE_PRE", "RELEASE_PAIRED"):
            continue
        rock, ref = fields.get("rock"), fields.get("rock_ref")
        key = rock, ref, str(row.tick)
        if row.name == "RELEASE_PRE":
            pending[key].append(row.line)
        elif (rock is not None and ref not in (None, "-1")
              and fields.get("pre_tick") == str(row.tick) and len(pending[key]) == 1):
            print(f"      释放记录配对 L{pending.pop(key)[0]} → L{row.line}")
            pairs += 1
        else:
            print("      输入中找不到唯一的同 tick / 同 rock_ref 的释放前记录")
    for numbers in pending.values():
        if numbers:
            print("    待配对 RELEASE_PRE 行 " + ", ".join(map(str, numbers)))
    if observations:
        print("    采样 " + "，".join(f"{k}={v} ×{n}"
                                   for (k, v), n in observations.items()))
    print(f"    可复核的释放前后配对 {pairs} 组")


def report(index, identity, rows):
    run, arm = identity
    print(f"\n录制段 {index}  run={run}  arm={arm}  L{rows[0].line}–L{rows[-1].line}")
    if rows[0].name != "BEGIN":
        print("  缺少 BEGIN，起始设置未知")
    if rows[-1].name != "END":
        print("  缺少 END，记录可能中断")
    births = defaultdict(list)
    for row in rows:
        birth, tank, uid = (row.fields.get(k) for k in ("birth", "tank", "uid"))
        if birth not in (None, "0") and tank not in (None, "0") and uid not in (None, "0"):
            births[(birth, tank, uid)].append(row)
        else:
            attribution = ""
            if row.name not in ("BEGIN", "END", "CONFIG", "CONFIG_CHANGED"):
                attribution = f" [出生归属未知 tank={tank or '?'} uid={uid or '?'}]"
            print(f"  {row.describe()}{attribution}")
    for identity, events in births.items():
        summarize_birth(identity, events)


def main():
    parser = argparse.ArgumentParser(description="按录制段和 Tank 出生汇总 M08 探针日志")
    parser.add_argument("log", type=Path, help="tankrun_m08_probe.log 文件路径")
    args = parser.parse_args()
    count = 0
    try:
        with args.log.open(encoding="utf-8-sig") as stream:
            for count, (identity, rows) in enumerate(segments(stream), 1):
                report(count, identity, rows)
    except (OSError, ValueError) as exc:
        parser.exit(1, f"{args.log}: {exc}\n")
    if count == 0:
        parser.exit(1, "没有找到 M08 探针记录，请使用 tankrun_m08_probe.log。\n")
    print("\nCONTACT_PROXY 是探针估算的接敌时刻。recent_attempt 大于 0 时指向同一只 Tank "
          "近期返回的激活尝试。判断首石策略的效果，请对照控制中心日志中同一次出生的开窗、"
          "激活及窗口结果，核实是否超时或已通过石头实体确认离手。")


if __name__ == "__main__":
    main()
