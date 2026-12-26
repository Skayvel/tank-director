# SPDX-License-Identifier: GPL-3.0-or-later
"""Join two adjacent roster snapshots and positive player_hurt events from one fresh cold boot."""
import argparse
from pathlib import Path
import re


def fields(text):
    return {k:int(v) for k,v in re.findall(r'(\w+)=(-?\d+)',text)}


def audit(samples, events, epoch, expected, hz, slots):
    rosters = []
    pending = []
    for line in samples:
        if ' native tick=' in line:
            pending.append(fields(line))
        elif ' native_roster ' in line:
            row = fields(line)
            if row['epoch']==epoch:
                ids = {(r['uid'],r['serial']):r['slot'] for r in pending}
                if (row['live_ai'] != expected or row['uncertain'] or row['slots'] != slots
                    or row['connected'] != expected+1 or len(pending)!=expected or len(ids)!=expected
                    or len(set(ids.values()))!=expected or any(r['tick']!=row['tick'] or r['hp']<=0
                    or r['uid']<=0 or not 1<=r['slot']<=slots for r in pending)):
                    raise ValueError('incomplete or unexpected roster')
                rosters.append((row['tick'],ids))
            pending = []
    if len(rosters)!=2:
        raise ValueError('need exactly two roster snapshots in the chosen map epoch')
    (first,ids),(last,after) = rosters
    if last-first < hz*60 or ids!=after:
        raise ValueError('less than 60 simulation seconds or roster changed')
    seen = set()
    targets = set()
    count = 0
    damage = 0
    for line in events:
        if ' native_hurt ' not in line:
            continue
        e = fields(line.split(' native_hurt ',1)[1])
        if e['epoch']!=epoch or not first<e['tick']<last or e['damage']<=0:
            continue
        pair = (e['src_uid'],e['serial'])
        if pair not in ids or e['dst_uid']==pair[0]:
            continue
        if e['dst_team']==3:
            raise ValueError('positive infected peer damage in window')
        if e['dst_team']==2 and e['dst_uid']>0:
            seen.add(pair)
            targets.add(e['dst_uid'])
            count+=1
            damage+=e['damage']
    if seen!=ids.keys() or len(targets)!=1:
        raise ValueError(f'missing slots {sorted(ids[k] for k in ids.keys()-seen)}, target UIDs {sorted(targets)}')
    return f'PASS same_roster={len(ids)} hit_survivor={len(seen)} events={count} damage={damage} target_uid={targets.pop()}'


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--epoch',type=int,required=True)
    parser.add_argument('--tick',type=int,choices=(30,100,128),default=100)
    parser.add_argument('--slots',type=int,choices=(65,66,101,255),required=True)
    parser.add_argument('--expect',type=int,choices=(63,64,100,253,254),required=True)
    parser.add_argument('--logs',type=Path,default=Path(__file__).resolve().parent/'left4dead2/addons/sourcemod/logs')
    args=parser.parse_args()
    try:
        with (args.logs/'tankrun_tick.log').open(encoding='utf8',errors='replace') as samples, \
             (args.logs/'tankrun_control.log').open(encoding='utf8',errors='replace') as events:
            print(audit(samples,events,args.epoch,args.expect,args.tick,args.slots))
    except (KeyError,ValueError,OSError) as exc:
        raise SystemExit(f'FAIL {exc}')
