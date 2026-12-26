# SPDX-License-Identifier: GPL-3.0-or-later
from watch_tick import sample

for hz in (30, 100, 128):
    line = (f'mode=dedicated map=abc epoch=1 start_tick=5000 end_tick={5000+hz*5} requested={hz} '
            f'configured={hz}.00 tick_health=0 native_tanks_min=64 actors=0')
    prev = ('abc#1',5000,0)
    now = 5000000000
    assert sample(line,hz,64,prev,now) == ('abc#1',5000+hz*5,now)
    for bad, stamp in [(line,now*2),(line,now//2),(line,0),(line.replace('abc','def'),now),
                       (line.replace('epoch=1','epoch=2'),now),
                       (line.replace('start_tick=5000','start_tick=5001'),now),
                       (line.replace('min=64','min=63'),now),(line.replace('health=0','health=2'),now)]:
        try:
            sample(bad,hz,64,prev,stamp)
        except ValueError:
            continue
        raise AssertionError((bad,stamp))
print('PASS synthetic wall samples')
