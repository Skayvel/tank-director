# SPDX-License-Identifier: GPL-3.0-or-later
from audit_hits import audit

for slots,n in ((65,63),(65,64),(66,64),(101,100),(255,253),(255,254)):
    for hz in (30,100,128):
        rows=[]
        for t in (1,1+hz*60):
            rows.extend(f'L native tick={t} slot={i} uid={i+100} serial={i+500} hp=3000' for i in range(2,n+2))
            rows.append(f'L native_roster epoch=1 tick={t} live_ai={n} uncertain=0 connected={n+1} slots={slots}')
        logs=[f'L native_hurt epoch=1 src_uid={i+100} dst_uid=101 tick=44 serial={i+500} dst_team=2 damage=24'
              for i in range(2,n+2)]
        assert audit(rows,logs,1,n,hz,slots).startswith('PASS')
        for key in ('damage=24','dst_team=2','serial=502','epoch=1'):
            try:
                audit(rows,[logs[0].replace(key,key.split('=')[0]+'=0'),*logs[1:]],1,n,hz,slots)
            except ValueError:
                continue
            raise AssertionError(key)
        try:
            audit(rows,logs+[logs[0].replace('dst_team=2','dst_team=3')],1,n,hz,slots)
        except ValueError:
            continue
        raise AssertionError('peer damage')
print('PASS synthetic roster and real-event field joins, missing and invalid hits rejected')
