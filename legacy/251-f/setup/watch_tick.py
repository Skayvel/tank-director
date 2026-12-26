# SPDX-License-Identifier: GPL-3.0-or-later
"""Time NEW telemetry arrivals on the same host. Never infer wall time from old logs."""
import argparse
from pathlib import Path
import re
import time


def sample(line, target, minimum, previous, now):
    fields = dict(re.findall(r'(\w+)=([^\s]+)', line))
    if fields.get('mode') != 'dedicated' or not fields.get('map'):
        raise ValueError('dedicated telemetry required')
    epoch = fields['map'] + '#' + str(int(fields['epoch']))
    start, end = int(fields['start_tick']), int(fields['end_tick'])
    if (end <= start or int(fields['requested']) != target or int(fields['tick_health']) != 0
            or not abs(float(fields['configured']) - target) <= 0.5
            or int(fields['native_tanks_min']) < minimum or int(fields['actors']) != 0):
        raise ValueError('check request, nominal, native load and telemetry health')
    if previous is not None:
        lastmap, lasttick, lasttime = previous
        if lastmap != epoch or lasttick != start or now <= lasttime:
            raise ValueError('map changed or missing/duplicate sample')
        elapsed = (now - lasttime) / 1e9
        hz = (end - lasttick) / elapsed
        print(f'end_tick={end} elapsed={elapsed:.4f}s wall_hz={hz:.3f} native_min={fields["native_tanks_min"]}', flush=True)
        if not 0.95 * target <= hz <= 1.05 * target:
            raise ValueError('slow, fast or buffered sample')
    return epoch, end, now


def follow(path, target, minimum, windows):
    previous = None
    count = 0
    with path.open('rb') as stream:
        stream.seek(0, 2)
        deadline = time.monotonic() + 20
        print('Waiting for new samples', flush=True)
        while count <= windows:
            if time.monotonic() >= deadline:
                raise TimeoutError('no new complete telemetry in 20 seconds')
            pos = stream.tell()
            if path.stat().st_size < pos:
                raise ValueError('log truncated')
            line = stream.readline()
            if not line.endswith(b'\n'):
                stream.seek(pos)
                time.sleep(0.02)
                continue
            now = time.monotonic_ns()
            if b'tick_reset ' in line:
                raise ValueError('clock reset, start a fresh window')
            if b'mode=' not in line:
                continue
            previous = sample(line.decode('utf8', 'replace'), target, minimum, previous, now)
            if count == 0:
                baseline = previous
            count += 1
            deadline = time.monotonic() + 20
    rate = (previous[1] - baseline[1]) * 1e9 / (previous[2] - baseline[2])
    print(f'PASS windows={windows} wall_hz={rate:.3f} map={previous[0]}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path', type=Path, nargs='?', default=Path(__file__).resolve().parent/'left4dead2/addons/sourcemod/logs/tankrun_tick.log')
    parser.add_argument('--tick', type=int, choices=(30, 100, 128), default=100)
    parser.add_argument('--min-tanks', type=int, default=0)
    parser.add_argument('--windows', type=int, default=12)
    args = parser.parse_args()
    if args.windows < 1 or args.min_tanks < 0:
        parser.error('positive windows, nonnegative tank count required')
    try:
        follow(args.path, args.tick, args.min_tanks, args.windows)
    except (KeyError, OSError, ValueError) as err:
        raise SystemExit(f'FAIL {err}')
