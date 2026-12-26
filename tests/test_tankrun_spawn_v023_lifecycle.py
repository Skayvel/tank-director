#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline reference-model and log-contract tests. NOT SourcePawn VM/game tests.

The model
uses injected event order, client samples and timer outcomes; no server access.
"""
from __future__ import annotations
import copy
import json
from pathlib import Path
import unittest
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_tankrun_spawn_v023_log import Validator
from test_tankrun_spawn_v023_log import Fixture

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/spawn-logger-v023'
RESULTS={}

class Model(Fixture):
    def __init__(self, start=True):
        self.clients={}
        self.active_round=False
        self.ended=False
        self.end_time=self.end_order=None
        self.kill_seq=0
        self.raw_seq=0
        super().__init__(session='synthetic-v023',map_started=False)
        if start: self.map_start(0.)

    def sample(self, uid, client, **overrides):
        self.clients[uid]=dict(client=client,in_game=True,valid=True,team=3,zclass=8,alive=True,ghost=0)
        self.clients[uid].update(overrides)

    def reason(self, uid):
        c=self.clients.get(uid)
        if not c or c['client']<=0: return 'userid_unresolved'
        if not c['in_game']: return 'client_not_in_game'
        if not c['valid']: return 'entity_invalid'
        if c['team']!=3: return 'team_changed'
        if c['zclass'] is None: return 'class_unknown'
        if c['zclass']!=8: return 'class_changed'
        if not c['alive']: return 'not_alive'
        if c['ghost'] is None: return 'ghost_unknown'
        return 'ghost' if c['ghost'] else 'ok'

    def counts(self):
        d=super().counts()
        d['confirmed_alive']=sum(t['state']=='confirmed' and not t.get('disc') and self.reason(t['uid'])=='ok'
                                 and self.clients[t['uid']]['client']==t['client'] for t in self.tanks.values())
        return d

    def gate(self, now, trigger):
        if self.map_state=='active': return True
        self.emit('MAP_ACTIVITY_REJECT',trigger=trigger,reason='map_not_active',gametime=now,
                  stats_reset=0,attribution='unassigned',ambiguous=1)
        return False

    def map_start(self, now, timer_ok=True):
        self.map_state='initializing';self.clock_comparable=False
        self.emit('MAP_INIT_BEGIN',gametime=now,previous_map=self.map,attribution='unassigned')
        if self.raws:self.archive(now,'map_start_unassigned')
        if self.active_round:self.summary(now)
        for seq in list(self.tanks):self.close(now,seq,'TANK_STALE','map_change')
        self.map+=1;self.round=0;self.ambiguous=False
        self.active_round=False;self.ended=False
        self.anchor=self.raw_first=self.raw_last=self.post_first=self.post_last=None
        self.raw_count=self.post_count=self.spawns=self.safe_events=0
        self.safe_first=self.safe_confirmed=None;self.safe_uid=self.safe_confirmed_uid=0
        if not timer_ok:
            self.emit('TIMER_FAIL',timer='reconcile',interval=1.)
            return
        self.map_state='active';self.clock_comparable=True
        self.emit('MAP_START',map_id=self.map,round=0,gametime=now,**self.counts())

    def map_end(self, now):
        self.map_state='transition'
        self.emit('MAP_TRANSITION_BEGIN',gametime=now,map_id=self.map)
        if self.raws:self.archive(now,'map_end_unassigned')
        if self.active_round:self.summary(now)
        for seq in list(self.tanks):self.close(now,seq,'TANK_STALE','map_end')
        self.active_round=False;self.ended=False
        self.emit('MAP_END',gametime=now,**self.counts())
        self.clock_comparable=False

    def unload(self, now):
        if self.raws:self.archive(now,'unload_unassigned')
        if self.active_round:self.summary(now)
        for seq in list(self.tanks):self.close(now,seq,'TANK_STALE','plugin_unload')
        self.emit('PLUGIN_UNLOAD',gametime=now,**self.counts())

    def archive(self, now, reason='expired_before_new_raw'):
        self.emit('ROUND_RAW_ARCHIVE',reason=reason,count=len(self.raws),first_raw_gametime=self.raws[0][0],
                  last_raw_gametime=self.raws[-1][0],gametime=now,assigned=0,ambiguous=1,
                  raw_map_id=self.map,first_raw_order=self.raws[0][1],clock_comparable=int(self.clock_comparable))
        self.raws=[]

    def raw(self, now):
        self.raw_seq+=1
        if self.map_state!='active':
            self.raw_order+=1
            self.emit('ROUND_START_RAW',raw_seq=self.raw_seq,event_order=self.raw_order,gametime=now,
                      stats_reset=0,attribution='unassigned')
            self.gate(now,'round_start')
            self.emit('ROUND_START_DECISION',raw_seq=self.raw_seq,event_order=self.raw_order,decision='unassigned',
                      reason='map_not_active',gametime=now,stats_reset=0,candidate_count=0,assigned=0,ambiguous=1)
            return
        if self.active_round and not self.ended:self.ambiguous=True
        # Mirror raw-first logging even when an older candidate must expire.
        self.raw_order+=1
        self.emit('ROUND_START_RAW',raw_seq=self.raw_seq,event_order=self.raw_order,gametime=now,stats_reset=0,attribution='pending')
        if self.raws and (now<self.raws[0][0] or now-self.raws[0][0]>30.):
            self.archive(now,'clock_regressed_before_new_raw' if now<self.raws[0][0] else 'expired_before_new_raw')
        self.raws.append((now,self.raw_order))
        self.emit('ROUND_START_DECISION',raw_seq=self.raw_seq,decision='buffer',stats_reset=0,candidate_count=len(self.raws),
                  first_raw_gametime=self.raws[0][0],last_raw_gametime=now)

    def fresh(self, now):
        return bool(self.raws and 0<=now-self.raws[0][0]<=30. and
                    (not self.ended or self.raws[0][1]>self.end_order and self.raws[0][0]>=self.end_time))

    def post(self, now):
        if self.map_state!='active':
            self.raw_order+=1
            self.emit('ROUND_MARKER',marker='round_start_post_nav',event_order=self.raw_order,gametime=now)
            self.gate(now,'round_start_post_nav');return
        if not self.active_round or self.ended and self.fresh(now):
            super().begin(now)
            self.active_round=True;self.ended=False
        else:
            if not self.ended:self.ambiguous=True
            super().post(now,ambiguous_ended=self.ended)

    def end(self, now, duplicate=False):
        if self.map_state!='active':
            self.raw_order+=1
            self.gate(now,'round_end')
            self.emit('ROUND_END',round=0,round_uid='none',event_order=self.raw_order,duplicate=0,
                      note='map_not_active',gametime=now,attribution='unassigned',**self.counts());return
        if not self.active_round:
            self.raw_order+=1;self.emit('ROUND_END',round=0,event_order=self.raw_order,duplicate=0,gametime=now);return
        duplicate=self.ended
        super().end(now,duplicate)
        if not duplicate:self.end_time,self.end_order=now,self.raw_order
        self.ended=True

    def safe(self, now, uid=7, survivor=1):
        if self.map_state!='active':
            self.emit('SAFE_EXIT_RAW',userid=uid,is_survivor=survivor,gametime=now)
            self.gate(now,'player_left_safe_area')
            self.emit('SAFE_EXIT_REJECT',userid=uid,reason='map_not_active',gametime=now,stats_reset=0,attribution='unassigned');return
        return super().safe(now,uid,survivor)

    def spawn(self, now, uid=10, tankid=80, client=5, state='confirmed', **kwargs):
        if self.map_state!='active':
            self.evseq+=1
            self.emit('TANK_SPAWN_RAW',evseq=self.evseq,userid=uid,tankid=tankid,client=client,gametime=now)
            self.gate(now,'tank_spawn')
            self.emit('TANK_SPAWN',evseq=self.evseq,accepted=0,reason='map_not_active',userid=uid,tankid=tankid,
                      client=client,gametime=now,attribution='unassigned',**self.counts());return
        if 'reject' not in kwargs:
            self.sample(uid,client,in_game=state=='confirmed')
        return super().spawn(now,uid,tankid,client,state,**kwargs)

    def summary(self, now):
        start=len(self.events);super().summary(now)
        if not self.clock_comparable:
            for _,f in self.events[start:]:
                for key in ('round_dt','post_nav_age'):
                    if key in f:f[key]='NA'

    def close(self, now, seq, event='TANK_KILLED', reason=None):
        before=self.counts()['confirmed_alive']
        super().close(now,seq,event,reason)
        f=self.events[-1][1];f['confirmed_before']=before
        if not self.clock_comparable:f['lifetime']='NA'

    def disconnect_owner(self, now, uid):
        if not self.gate(now,'client_disconnect'):return
        for seq,t in self.tanks.items():
            if t['uid']!=uid:continue
            duplicate=bool(t.get('disc'));super().disconnect(now,seq,duplicate)
            if not duplicate:t['disc_since']=now
            if t['state']=='confirmed':self.transition(now,seq,'TANK_UNCONFIRM_TRANSIENT','transient');t['invalid_since']=now
            return

    def replace(self, now, old, new):
        self.emit('OWNER_REPLACE_RAW',kind='synthetic_replace',old_userid=old,new_userid=new,gametime=now)
        if not self.gate(now,'owner_replace'):return
        seq=next((seq for seq,t in self.tanks.items() if t['uid']==old),None)
        if seq is None and old>0 and new>0 and old!=new:
            candidates=[seq for seq,t in self.tanks.items() if t.get('target')==old]
            if len(candidates)==1:
                seq=candidates[0];t=self.tanks[seq]
                if t['uid']!=new and not any(other['uid']==new or s!=seq and other.get('target')==new for s,other in self.tanks.items()):
                    t['target']=new
                    self.emit('TANK_OWNER_TRANSFER_CHAIN',spawn_seq=seq,owner_userid=t['uid'],previous_target=old,new_userid=new,gametime=now,deadline_kept=1)
                    self.retry(now,seq);return
                self.emit('TANK_OWNER_TRANSFER_CONFLICT',spawn_seq=seq,old_userid=old,new_userid=new,reason='chain_target_occupied',gametime=now);return
        if seq is None or old<=0 or new<=0 or old==new:
            self.emit('TANK_OWNER_TRANSFER_FAIL',old_userid=old,new_userid=new,reason='no_active_old_record',gametime=now);return
        t=self.tanks[seq]
        if t.get('target') is not None:
            same=t['target']==new
            self.candidate(now,seq,new,reason='same_candidate' if same else 'different_candidate_conflict');return
        self.candidate(now,seq,new);t['since']=now
        self.retry(now,seq)

    def retry(self, now, seq):
        if self.map_state!='active' or seq not in self.tanks:return
        t=self.tanks[seq];target=t.get('target')
        if target is None:return
        reason=self.reason(target);client=self.clients.get(target,{}).get('client',0)
        others=[other for s,other in self.tanks.items() if s!=seq]
        if any(other['uid']==target for other in others):reason='new_userid_already_tracked'
        elif client>0 and any(other['client']==client for other in others):reason='new_client_already_tracked'
        elif any(other.get('target')==target for other in others):reason='new_userid_reserved'
        if reason=='ok':
            super().transfer(now,seq,client)
            self.events[-1][1]['wait']=now-t['since']
            t.pop('target',None);t.pop('since',None);t.pop('last_reason',None)
            if t['state']!='confirmed':
                event='TANK_RECONFIRM' if t['state']=='transient' else 'TANK_CONFIRM'
                self.transition(now,seq,event,'confirmed')
            return
        if reason!=t.get('last_reason'):
            self.emit('TANK_OWNER_TRANSFER_WAIT',spawn_seq=seq,old_userid=t['uid'],new_userid=target,
                      new_client=client,reason=reason,gametime=now)
            t['last_reason']=reason
        if now-t['since']<10.:return
        keep=self.reason(t['uid'])=='ok' and not t.get('disc')
        self.emit('TANK_OWNER_TRANSFER_TIMEOUT',spawn_seq=seq,old_userid=t['uid'],new_userid=target,
                  reason=reason,gametime=now,keep_old=int(keep))
        t.pop('target');t.pop('since');t.pop('last_reason',None)
        if not keep:self.close(now,seq,'TANK_STALE','transfer_timeout_old_invalid')

    def kill(self, now, uid):
        self.kill_seq+=1
        for seq,t in list(self.tanks.items()):
            if t.get('target') is not None and uid in (t['uid'],t['target']):
                self.emit('TANK_OWNER_TRANSFER_DEATH_OBS',kill_evseq=self.kill_seq,spawn_seq=seq,owner_userid=t['uid'],
                          candidate_userid=t['target'],death_userid=uid,death_role='owner' if uid==t['uid'] else 'candidate',
                          gametime=now,candidate_since=t['since'],candidate_age=now-t['since'],
                          disconnect_pending=int(bool(t.get('disc'))),action='observe_only',**self.counts())
        matches=[seq for seq,t in self.tanks.items() if t['uid']==uid]
        if len(matches)==1:self.close(now,matches[0])
        else:self.emit('TANK_KILLED',matched=0,userid=uid,userid_matches=len(matches),tracked_before=len(self.tanks),
                       confirmed_before=self.counts()['confirmed_alive'],delta=0,gametime=now,**self.counts())

    def reconcile(self, now):
        if self.map_state!='active':return
        for seq in list(self.tanks):
            if seq not in self.tanks:continue
            t=self.tanks[seq]
            if t['state']=='confirmed' and (self.reason(t['uid'])!='ok' or t.get('disc')):
                self.transition(now,seq,'TANK_UNCONFIRM_TRANSIENT','transient');t['invalid_since']=now
            elif t['state']=='pending' and now-t['spawned']>=5.:
                self.transition(now,seq,'TANK_UNCONFIRMED','unconfirmed')
            self.retry(now,seq)
            if seq not in self.tanks:continue
            if t.get('target') is not None:continue
            if t.get('disc'):
                if now-t['disc_since']>=10.:self.close(now,seq,'TANK_DISCONNECT','client_disconnect_timeout')
                continue
            if t['state']=='unconfirmed' and now-t['spawned']>=15.:self.close(now,seq,'TANK_STALE','unconfirmed_timeout')
            elif t['state']=='transient' and now-t['invalid_since']>=10.:self.close(now,seq,'TANK_STALE','confirmed_lost_timeout')

class Tests(unittest.TestCase):
    def save(self, name, f, expected_ok=True, note=''):
        v=Validator();v.validate(f.lines())
        self.assertEqual(not bool(v.errors),expected_ok,'\n'.join(v.errors))
        (OUT/(name+'.log')).write_text(''.join(f.lines()),encoding='utf-8')
        RESULTS[name]=dict(result='PASS',kind='offline reference-model / synthetic log contract',
                           checker_expected='PASS' if expected_ok else 'FAIL',records=len(f.events),errors=v.errors,
                           note=note,game_dynamic_validation='NOT TESTED')
        return v

    def ready(self):
        f=Model();f.post(1.);seq=f.spawn(2.);return f,seq

    def test_S01_normal_map(self):
        f=Model();self.assertEqual((f.map_state,f.map,f.round),('active',1,0));self.save('S01',f)
    def test_S02_late_load(self):
        f=Model(False);f.post(10.);self.assertEqual((f.map,f.round,f.anchor),(0,1,10.));self.save('S02',f)
    def test_S03_post_before_map_start(self):
        f=Model();f.map_end(20.);f.post(1.);f.map_start(1.);self.assertEqual(f.round,0);self.save('S03',f)
    def test_S04_transition_spawn(self):
        f=Model();f.map_end(20.);f.spawn(1.);self.assertFalse(f.tanks);self.assertEqual(f.round,0);self.save('S04',f)
    def test_S05_transition_safe(self):
        f=Model();f.post(1.);f.safe(2.);f.map_end(20.);f.safe(1.);self.assertEqual(f.safe_events,1);self.save('S05',f)
    def test_S06_transition_raw(self):
        f=Model();f.map_end(20.);f.raw(1.);f.map_start(1.);self.assertFalse(f.raws);f.post(2.)
        self.assertEqual(f.anchor,2.);self.save('S06',f)
    def test_S07_continuous_maps(self):
        f=Model()
        for _ in range(3):f.post(1.);f.map_end(20.);f.raw(1.);f.post(1.);f.map_start(1.)
        self.assertEqual(f.map,4);self.save('S07',f)
    def test_S08_normal_new_round(self):
        f=Model();f.raw(.5);f.post(1.);f.end(10.);f.raw(11.);f.post(12.)
        self.assertEqual((f.round,f.anchor),(2,11.));self.save('S08',f)
    def test_S09_duplicate_post(self):
        f=Model();f.post(1.);f.post(5.);self.assertEqual((f.round,f.anchor,f.post_count),(1,1.,2));self.save('S09',f)
    def test_S10_duplicate_raw(self):
        f=Model();f.raw(1.);f.raw(1.);f.post(2.);f.raw(3.);f.raw(4.);f.post(5.)
        self.assertEqual((f.round,f.anchor,f.raw_count),(1,1.,4));self.save('S10',f)
    def test_S11_active_no_end(self):
        f,seq=self.ready();f.raw(50.);f.post(51.);self.assertEqual((f.round,list(f.tanks)),(1,[seq]));self.save('S11',f)
    def test_S12_kill_cleanup(self):
        f,seq=self.ready();f.kill(3.,10);f.kill(3.1,10);f.map_end(4.);self.assertFalse(f.tanks);self.save('S12',f)
    def test_S13_chain_deadline(self):
        f,seq=self.ready();f.replace(3.,10,20);f.replace(4.,20,30);f.replace(5.,10,30)
        self.assertEqual(f.tanks[seq]['since'],3.);f.sample(30,9);f.reconcile(6.)
        self.assertEqual((f.tanks[seq]['uid'],f.tanks[seq]['spawned'],seq),(30,2.,1));self.save('S13',f)
    def test_S14_candidate_death(self):
        f,seq=self.ready();f.replace(3.,10,20);f.kill(4.,20)
        self.assertEqual((f.tanks[seq]['target'],f.tanks[seq]['since']),(20,3.));self.save('S14',f)
    def test_S15_kill_near_map_end(self):
        for first in (True,False):
            f,seq=self.ready()
            if first:f.kill(3.,10)
            f.map_end(3.)
            if not first:f.kill(1.,10)
            f.map_start(1.);self.assertFalse(f.tanks);self.save('S15-'+str(first),f)
        RESULTS['S15']=dict(result='PASS',kind='two synthetic orderings',game_dynamic_validation='NOT TESTED')
    def test_S16_transition_replace(self):
        f,seq=self.ready();f.replace(3.,10,20);f.map_end(4.);f.sample(20,6);f.replace(1.,10,20);f.reconcile(1.)
        self.assertFalse(f.tanks);self.assertFalse(any(e=='TANK_OWNER_TRANSFER' for e,_ in f.events));self.save('S16',f)
    def test_S17_unload_raw(self):
        for active in (True,False):
            f=Model()
            if active:f.post(1.)
            f.raw(2.);f.unload(3.);self.assertFalse(f.raws);self.save('S17-'+str(active),f)
        RESULTS['S17']=dict(result='PASS',kind='with/without active round',game_dynamic_validation='NOT TESTED')
    def test_S18_timer_failure(self):
        f=Model(False);f.map_start(1.,timer_ok=False);f.post(1.)
        self.assertEqual(f.map_state,'initializing');self.assertEqual(f.round,0)
        # OnMapStart increments map context before Timer fails. No MAP_START is emitted;
        # the checker deliberately reports incomplete/failed initialization.
        self.save('S18',f,False,'Injected timer failure; static code confirms TIMER_FAIL + SetFailState. Not native fault injection.')
    def test_S19_equal_timestamps(self):
        f=Model();f.post(1.);f.end(10.);f.post(10.);f.raw(10.);self.assertEqual(f.round,1);f.post(10.)
        self.assertEqual(f.round,2);self.save('S19',f)
    def test_S20_regression(self):
        report=json.loads((OUT/'synthetic-tests.json').read_text())
        self.assertTrue(report['passed']);self.assertEqual(report['test_methods'],20)
        RESULTS['S20']=dict(result='PASS',kind='20 forked v022-r1 regression methods including corruption cases',game_dynamic_validation='NOT TESTED')

    def test_O01_normal(self):
        f,seq=self.ready();f.sample(20,6);f.replace(3.,10,20);self.assertEqual(f.tanks[seq]['uid'],20);self.save('O01',f)
    def test_O02_chain(self):
        self.test_S13_chain_deadline();RESULTS['O02']=dict(RESULTS['S13'])
    def test_O03_not_ready_and_properties(self):
        for reason,props in [('client_not_in_game',dict(in_game=False)),('team_changed',dict(team=2)),
                             ('class_unknown',dict(zclass=None)),('class_changed',dict(zclass=1)),('not_alive',dict(alive=False)),
                             ('ghost_unknown',dict(ghost=None)),('ghost',dict(ghost=1)),('entity_invalid',dict(valid=False))]:
            f,seq=self.ready();f.sample(20,6,**props);f.replace(3.,10,20);self.assertEqual(f.tanks[seq]['last_reason'],reason)
            f.sample(20,6);f.reconcile(4.);self.assertEqual(f.tanks[seq]['uid'],20);self.save('O03-'+reason,f)
        RESULTS['O03']=dict(result='PASS',kind='8 injected client-state reasons and subsequent retry',game_dynamic_validation='NOT TESTED')
    def test_O04_occupied(self):
        f,seq=self.ready();f.spawn(2.5,uid=20,tankid=81,client=6);f.replace(3.,10,20);f.reconcile(13.)
        self.assertEqual(len(f.tanks),2);self.assertEqual(f.tanks[seq]['uid'],10);self.save('O04',f)
    def test_O05_reserved(self):
        f,one=self.ready();two=f.spawn(2.5,uid=30,tankid=81,client=6);f.replace(3.,10,20);f.replace(4.,30,20)
        f.sample(20,7);f.reconcile(5.);self.assertFalse(any(e=='TANK_OWNER_TRANSFER' for e,_ in f.events))
        self.save('O05',f)
    def test_O06_owner_death(self):
        f,seq=self.ready();f.replace(3.,10,20);f.kill(4.,10);self.assertNotIn(seq,f.tanks);f.sample(20,6);f.reconcile(5.);self.save('O06',f)
    def test_O07_candidate_death(self):
        self.test_S14_candidate_death();RESULTS['O07']=dict(RESULTS['S14'])
    def test_O08_candidate_later_alive(self):
        f,seq=self.ready();f.replace(3.,10,20);f.kill(4.,20);f.sample(20,6);f.reconcile(5.)
        self.assertEqual(f.tanks[seq]['uid'],20)
        self.save('O08',f,note='PASS means existing behavior reproduced: candidate death does not cancel. Whether later live sample is same Tank remains UNKNOWN / dynamic NOT TESTED.')
    def test_O09_disconnect_candidate(self):
        f,seq=self.ready();f.disconnect_owner(3.,10);f.replace(3.5,10,20);f.sample(20,6);f.reconcile(13.)
        self.assertIn(seq,f.tanks);self.assertEqual(f.tanks[seq]['uid'],20);self.save('O09',f)
    def test_O10_disconnect_before_replace(self):
        self.test_O09_disconnect_candidate();RESULTS['O10']=dict(RESULTS['O09'])
    def test_O11_replace_before_disconnect(self):
        f,seq=self.ready();f.replace(3.,10,20);f.disconnect_owner(3.5,10);f.sample(20,6);f.reconcile(4.)
        f.disconnect_owner(5.,10);self.assertEqual(f.tanks[seq]['uid'],20);self.save('O11',f)
    def test_O12_duplicate_active_userid(self):
        f,one=self.ready();f.spawn(3.,uid=10,tankid=81,client=6)
        self.save('O12',f,False,'Artificial invariant corruption: checker rejects duplicate accepted userid. Normal source entry rejects; no automatic registry repair added.')
    def test_O13_multiple_pending_targets(self):
        f,one=self.ready();two=f.spawn(2.5,uid=30,tankid=81,client=6);f.replace(3.,10,20);f.replace(3.,30,20)
        f.replace(4.,20,40) # non-unique reservation cannot chain
        f.sample(20,7);f.reconcile(5.);self.assertEqual([t['uid'] for t in f.tanks.values()],[10,30])
        f.reconcile(13.);self.save('O13',f,note='Both wait while reservation conflicts. At expiry sequential release may permit later slot commit; retained baseline semantics and recorded residual risk.')
    def test_O14_transition(self):
        self.test_S16_transition_replace();RESULTS['O14']=dict(RESULTS['S16'])
    def test_O15_timeout_near_death(self):
        for death_first in (True,False):
            f,seq=self.ready();f.disconnect_owner(3.,10);f.replace(3.,10,20)
            if death_first:f.kill(13.,10)
            f.reconcile(13.)
            if not death_first:f.kill(13.,10)
            self.assertFalse(f.tanks);self.save('O15-'+str(death_first),f)
        RESULTS['O15']=dict(result='PASS',kind='both serial callback orderings',game_dynamic_validation='NOT TESTED')

    def test_extra_mapstart_fallback_clock(self):
        f,seq=self.ready();f.raw(3.);f.map_start(0.)
        self.assertFalse(f.tanks);self.assertFalse(f.raws);self.save('X01-mapstart-fallback-clock',f)
        close=next(fields for e,fields in f.events if e=='TANK_STALE');self.assertEqual(close['lifetime'],'NA')
    def test_extra_raw_expiry_order(self):
        f=Model();f.raw(1.);f.raw(40.);f.post(41.);self.assertEqual(f.anchor,40.);self.save('X02-raw-expiry',f)
    def test_extra_late_success(self):
        f,seq=self.ready();f.replace(3.,10,20);f.sample(20,6);f.reconcile(20.)
        self.assertEqual(f.tanks[seq]['uid'],20);self.save('X03-late-success',f,note='Existing success-before-timeout behavior; not a strict maximum transfer age guarantee.')
    def test_extra_transition_end(self):
        f,seq=self.ready();f.map_end(20.);f.end(1.);self.save('X04-transition-end',f)
    def test_extra_actual_order_pair(self):
        f=Model()
        for _ in range(2):
            f.map_end(600.)
            f.emit('ROUND_MARKER',marker='round_start_pre_entity',gametime=1.)
            f.post(1.);f.raw(1.);f.map_start(1.)
        self.assertFalse(any(e=='ROUND_BEGIN' for e,_ in f.events))
        self.assertEqual(f.map,3)
        self.save('X06-actual-event-order-model',f,note='Uses observed order only, no inference that gap events belong to the new map.')
    def test_extra_raw_clock_regression(self):
        f=Model();f.raw(40.);f.raw(1.);f.post(2.)
        self.assertEqual(f.anchor,1.);self.save('X07-raw-clock-regression',f,note='Injected same-context clock regression archives old candidate with an explicit reason; does not prove actual engine behavior.')
    def test_extra_session_gap(self):
        f=Model();f.raw(1.)
        second=Model()
        for _,fields in second.events:fields['session']='synthetic-second'
        f.events+=second.events
        self.save('X08-session-unarchived-raw',f,False)
    def test_extra_mutation_detection(self):
        f,seq=self.ready();f.map_end(20.);f.raw(1.);f.post(1.);f.map_start(1.);f.post(2.)
        for i,(event,fields) in enumerate(f.events):
            for key in ('ctx_map_state','ctx_attribution','ctx_clock_comparable','event_order','raw_map_id','raw_seq'):
                if key not in fields:continue
                bad=copy.deepcopy(f);value=bad.events[i][1][key]
                bad.events[i][1][key]='bad' if isinstance(value,str) else -7
                v=Validator();v.validate(bad.lines());self.assertTrue(v.errors,(event,key))
        bad=copy.deepcopy(f)
        marker=next(i for i,(e,x) in enumerate(bad.events) if e=='ROUND_MARKER' and x['ctx_map_state']=='transition')
        # Replace reject with fabricated formal boundary in a transition.
        bad.events[marker+1]=('ROUND_BOUNDARY_DECISION',dict(bad.events[marker+1][1],decision='new',evidence='initial_post_nav'))
        self.save('X05-forbidden-boundary-mutation',bad,False)

if __name__=='__main__':
    (ROOT/'build/spawn-logger-v023').mkdir(parents=True, exist_ok=True)
    result=unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(Tests))
    report=dict(kind='offline reference model plus synthetic log validation; not SourcePawn VM execution',
                game_dynamic_validation='NOT TESTED',methods=result.testsRun,failures=len(result.failures),errors=len(result.errors),
                passed=result.wasSuccessful(),cases=RESULTS)
    (OUT/'lifecycle-tests.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    raise SystemExit(not result.wasSuccessful())
