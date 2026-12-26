#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Synthetic log fixtures and mutation tests. Never connects to a game server."""
from __future__ import annotations
import copy
import json
from pathlib import Path
import unittest
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_tankrun_spawn_v023_log import Validator

ROOT = Path(__file__).resolve().parents[1]


class Fixture:
    def __init__(self, session='synthetic-A', map_started=True):
        self.map_state = 'initializing'
        self.clock_comparable = False
        self.session = session
        self.events = []
        self.map = 0
        self.round = 0
        self.raws = []
        self.raw_order = 0
        self.raw_seq = 0
        self.anchor = None
        self.raw_first = self.raw_last = None
        self.raw_count = self.post_count = 0
        self.post_first = self.post_last = None
        self.safe_first = self.safe_confirmed = None
        self.safe_uid = self.safe_confirmed_uid = 0
        self.safe_events = self.spawns = 0
        self.seq = self.evseq = 0
        self.tanks = {}
        self.ambiguous = False
        self.emit('HOOK_OK', event='tank_spawn', required=1)
        self.map_state = 'active'
        self.clock_comparable = True
        self.emit('PLUGIN_LOAD', version='0.2.3', confirmed_semantics='client_state_sample', gametime=0)
        if map_started:
            self.map_start(0)

    def emit(self, event_kind, **fields):
        if event_kind == 'ROUND_RAW_ARCHIVE':
            fields.setdefault('raw_map_id', self.map)
            fields.setdefault('first_raw_order', self.raws[0][1] if self.raws else 0)
        fields.update(session=self.session, obs=len(self.events)+1,
                      ctx_map=self.map, ctx_round=self.round,
                      ctx_uid=f'm{self.map}-r{self.round}' if self.round else 'none',ctx_boundary_ambiguous=int(self.ambiguous),
                      ctx_map_state=self.map_state,ctx_attribution='current_map' if self.map_state=='active' else 'unassigned',
                      ctx_clock_comparable=int(self.clock_comparable))
        self.events.append((event_kind, fields))

    def counts(self):
        return dict(tracked_alive=len(self.tanks),
                    confirmed_alive=sum(t['state']=='confirmed' and not t.get('disc') for t in self.tanks.values()),
                    pending=sum(t['state']=='pending' for t in self.tanks.values()),
                    unconfirmed=sum(t['state'] in ('transient', 'unconfirmed') for t in self.tanks.values()))

    def map_start(self, now):
        self.map_state = 'initializing'
        self.clock_comparable = False
        self.emit('MAP_INIT_BEGIN',gametime=now,attribution='unassigned')
        if self.raws: self.archive(now)
        self.map_state = 'active'
        self.clock_comparable = True
        self.map += 1
        self.round = 0
        self.ambiguous = False
        self.emit('MAP_START', map_id=self.map, round=0, gametime=now, **self.counts())

    def raw(self, now):
        self.raw_order += 1
        self.raw_seq += 1
        self.raws.append((now, self.raw_order))
        self.emit('ROUND_START_RAW', raw_seq=self.raw_seq, event_order=self.raw_order, gametime=now, stats_reset=0,attribution='pending')
        self.emit('ROUND_START_DECISION', raw_seq=self.raw_seq, decision='buffer', stats_reset=0, candidate_count=len(self.raws),
                  first_raw_gametime=self.raws[0][0], last_raw_gametime=now)

    def archive(self, now):
        self.emit('ROUND_RAW_ARCHIVE', reason='expired_before_new_raw', count=len(self.raws),
                  first_raw_gametime=self.raws[0][0], last_raw_gametime=self.raws[-1][0], gametime=now, assigned=0)
        self.raws = []

    def assign(self, now, attribution='new_round'):
        if not self.raws:
            return
        self.emit('ROUND_RAW_ATTRIBUTION', round=self.round, attribution=attribution, assigned=1,
                  count=len(self.raws), first_raw_gametime=self.raws[0][0], last_raw_gametime=self.raws[-1][0], gametime=now)
        if self.raw_first is None:
            self.raw_first = self.raws[0][0]
        self.raw_last = self.raws[-1][0]
        self.raw_count += len(self.raws)
        self.raws = []

    def times(self, now, reason):
        self.emit('ROUND_TIMES', reason=reason, round=self.round, anchor_gametime=self.anchor,
                  anchor_origin=self.origin, anchor_confirmed_by='post_nav' if self.post_count else 'activity',
                  raw_count=self.raw_count, first_raw_gametime=self.raw_first if self.raw_first is not None else 'NA',
                  last_raw_gametime=self.raw_last if self.raw_last is not None else 'NA', post_nav_count=self.post_count,
                  post_nav_gametime=self.post_first if self.post_first is not None else 'NA',
                  last_post_nav_gametime=self.post_last if self.post_last is not None else 'NA',
                  post_nav_age=now-self.post_first if self.post_first is not None else 'NA', gametime=now)

    def begin(self, now, activity=False):
        if activity:
            self.emit('SAFE_EXIT_RAW',userid=7,is_survivor=1,gametime=now)
        else:
            self.raw_order += 1
            self.emit('ROUND_MARKER', marker='round_start_post_nav', gametime=now, event_order=self.raw_order)
        self.emit('ROUND_BOUNDARY_DECISION', decision='new', evidence='activity_fallback' if activity else 'end_raw_post_nav' if self.round else 'initial_post_nav',
                  gametime=now, ambiguous=int(activity))
        if self.round:
            self.summary(now)
            for seq in list(self.tanks):
                self.close(now, seq, 'TANK_STALE', 'round_begin')
        previous = self.round
        self.round += 1
        self.anchor = self.raws[0][0] if self.raws else now
        self.origin = 'round_start' if self.raws else 'implicit' if activity else 'post_nav'
        self.ambiguous = activity or self.origin == 'post_nav'
        self.raw_first = self.raw_last = self.post_first = self.post_last = None
        self.raw_count = self.post_count = self.spawns = self.safe_events = 0
        self.safe_first = self.safe_confirmed = None
        self.safe_uid = self.safe_confirmed_uid = 0
        self.emit('ROUND_BEGIN', round=self.round, previous_round=previous, stats_reset=1,
                  anchor_origin=self.origin, anchor_confirmed_by='activity' if activity else 'post_nav',
                  anchor_gametime=self.anchor, gametime=now, ambiguous=int(self.ambiguous))
        self.assign(now)
        self.times(now, 'begin')
        if activity:
            self.safe_first=self.safe_confirmed=now
            self.safe_uid=self.safe_confirmed_uid=7
            self.safe_events=1
            self.emit('SAFE_EXIT',userid=7,round=self.round,first_event=1,first_confirmed=1,is_survivor=1,
                      first_event_userid=7,first_confirmed_userid=7,safe_dt=0.,confirmed_safe_dt=0.,
                      events=1,gametime=now,round_dt=now-self.anchor)
        else:
            self.post_count = 1
            self.post_first = self.post_last = now
            self.times(now, 'post_nav')

    def post(self, now, ambiguous_ended=False):
        self.raw_order += 1
        self.emit('ROUND_MARKER', marker='round_start_post_nav', event_order=self.raw_order, gametime=now)
        if ambiguous_ended:
            self.emit('ROUND_POST_NAV_DECISION', decision='ambiguous', stats_reset=0, round=self.round, gametime=now)
            return
        self.assign(now, 'same_round_ambiguous')
        if not self.post_count:
            self.post_first = now
            self.emit('ROUND_ANCHOR_CONFIRMED', round=self.round, stats_reset=0, anchor_gametime=self.anchor, gametime=now)
        self.post_count += 1
        self.post_last = now
        self.emit('ROUND_POST_NAV_DECISION', decision='duplicate', stats_reset=0, round=self.round, gametime=now)
        self.times(now, 'post_nav')

    def safe(self, now, uid=7, survivor=1):
        self.emit('SAFE_EXIT_RAW', userid=uid, is_survivor=survivor, gametime=now)
        first, confirmed = int(uid>0 and self.safe_first is None), int(survivor and self.safe_confirmed is None)
        if first:
            self.safe_first, self.safe_uid = now, uid
        if confirmed:
            self.safe_confirmed, self.safe_confirmed_uid = now, uid
        self.safe_events += 1
        self.emit('SAFE_EXIT', userid=uid, round=self.round, first_event=first, first_confirmed=confirmed,
                  is_survivor=survivor, first_event_userid=self.safe_uid, first_confirmed_userid=self.safe_confirmed_uid,
                  safe_dt=now-self.safe_first if self.safe_first is not None else 'NA',
                  confirmed_safe_dt=now-self.safe_confirmed if self.safe_confirmed is not None else 'NA',
                  events=self.safe_events, gametime=now, round_dt=now-self.anchor)

    def spawn(self, now, uid=10, tankid=80, client=5, state='confirmed', reject=None, seq=None):
        self.evseq += 1
        self.emit('TANK_SPAWN_RAW', evseq=self.evseq, userid=uid, gametime=now)
        if reject:
            more = dict(spawn_seq=seq, spawn_state=self.tanks[seq]['state'], enriched=0) if seq else {}
            self.emit('TANK_SPAWN', evseq=self.evseq, accepted=0, reason=reject, userid=uid, tankid=tankid, client=client,
                      gametime=now, **more, **self.counts())
            return
        before = len(self.tanks)
        self.seq += 1
        self.spawns += 1
        self.tanks[self.seq] = dict(uid=uid, client=client, tankid=tankid, state=state, spawned=now, round=self.round)
        self.emit('TANK_SPAWN', evseq=self.evseq, accepted=1, seq=self.seq, round=self.round, round_seq=self.spawns,
                  userid=uid, tankid=tankid, client=client, spawn_state=state, tracked_before=before,
                  gametime=now, round_dt=now-self.anchor, **self.counts())
        return self.seq

    def transition(self, now, seq, event, state):
        tank = self.tanks[seq]
        old = tank['state']
        tank['state'] = state
        self.emit(event, spawn_seq=seq, userid=tank['uid'], client=tank['client'], previous_state=old,
                  gametime=now, **self.counts())

    def disconnect(self, now, seq, duplicate=False):
        tank = self.tanks[seq]
        tank['disc'] = True
        self.emit('TANK_DISCONNECT_PENDING', spawn_seq=seq, userid=tank['uid'], client=tank['client'],
                  duplicate=int(duplicate), gametime=now, **self.counts())

    def candidate(self, now, seq, target, reason='created'):
        tank = self.tanks[seq]
        if reason == 'created':
            tank['target'] = target
        self.emit('TANK_OWNER_TRANSFER_CANDIDATE', spawn_seq=seq, old_userid=tank['uid'], new_userid=target,
                  duplicate=int(reason!='created'), reason=reason, gametime=now)

    def transfer(self, now, seq, client):
        tank = self.tanks[seq]
        olduid, oldclient, disc = tank['uid'], tank['client'], int(tank.get('disc', False))
        tank['uid'], tank['client'], tank['disc'] = tank['target'], client, False
        self.emit('TANK_OWNER_TRANSFER', spawn_seq=seq, spawn_round=tank['round'], userid_old=olduid,
                  userid_new=tank['uid'], client_old=oldclient, client_new=client, tankid=tank['tankid'],
                  spawn_gametime=tank['spawned'], resolved_disconnect_pending=disc, gametime=now,
                  team=3, **{'class':8}, alive=1, ghost=0, **self.counts())

    def close(self, now, seq, event='TANK_KILLED', reason=None):
        tank = self.tanks.pop(seq)
        extra = dict(matched=1, tracked_delta=-1) if event=='TANK_KILLED' else dict(reason=reason)
        self.emit(event, spawn_seq=seq, spawn_round=tank['round'], userid=tank['uid'],
                  lifetime=max(0, now-tank['spawned']), tracked_before=len(self.tanks)+1, gametime=now,
                  confirmed_before=int(tank['state']=='confirmed' and not tank.get('disc'))+self.counts()['confirmed_alive'], **extra, **self.counts())

    def end(self, now, duplicate=False):
        self.raw_order += 1
        if not duplicate:
            self.assign(now, 'before_round_end')
        self.emit('ROUND_END', duplicate=int(duplicate), round=self.round, event_order=self.raw_order, gametime=now)

    def summary(self, now):
        self.times(now, 'superseded')
        self.emit('ROUND_SUMMARY', round=self.round, spawns=self.spawns, safe_events=self.safe_events,
                  post_nav=self.post_count, raw_dup=max(0,self.raw_count-1), round_dt=now-self.anchor,
                  gametime=now, **self.counts())

    def map_end(self, now):
        self.map_state = 'transition'
        self.emit('MAP_TRANSITION_BEGIN',gametime=now,map_id=self.map)
        if self.raws: self.archive(now)
        if self.round: self.summary(now)
        for seq in list(self.tanks):
            self.close(now, seq, 'TANK_STALE', 'map_end')
        self.emit('MAP_END', gametime=now, **self.counts())
        self.clock_comparable = False

    def lines(self):
        def value(v):
            return f'{v:.3f}' if isinstance(v, float) else str(v)
        return ['v023|'+event+'|'+ '|'.join(f'{k}={value(v)}' for k,v in f.items())+'\n' for event,f in self.events]


def normal():
    f=Fixture()
    f.spawn(0.1, uid=0, reject='userid_missing')
    f.raw(1.)
    f.raw(1.2)
    f.begin(2.)
    f.post(3.)
    f.safe(4.,uid=0,survivor=0)
    f.safe(5.)
    f.safe(6.,uid=8)
    one=f.spawn(7., state='pending')
    f.transition(12.,one,'TANK_UNCONFIRMED','unconfirmed')
    f.transition(13.,one,'TANK_CONFIRM','confirmed')
    f.spawn(13.1,reject='duplicate_userid_tankid',seq=one)
    f.raw(14.)
    f.post(17.)  # raw+post+long interval still does not split active round
    f.disconnect(18.,one)
    f.transition(18.,one,'TANK_UNCONFIRM_TRANSIENT','transient')
    f.candidate(19.,one,20)
    f.candidate(19.5,one,20,reason='same_candidate')
    f.emit('TANK_OWNER_TRANSFER_WAIT',spawn_seq=one,new_userid=20,reason='client_not_in_game',gametime=20.)
    f.transfer(21.,one,6)
    f.transition(21.,one,'TANK_RECONFIRM','confirmed')
    f.close(25.,one)
    f.emit('TANK_KILLED',matched=0,userid=20,tracked_before=0,confirmed_before=0,delta=0,gametime=25.1,**f.counts())
    f.end(30.)
    f.end(30.1,True)
    f.post(31.,ambiguous_ended=True)
    f.raw(32.)
    f.begin(33.)
    two=f.spawn(34.,uid=30,client=9,tankid=90)
    f.spawn(34.1,uid=40,client=9,tankid=91,reject='client_conflict')
    f.spawn(34.2,uid=40,client=10,tankid=90,reject='tankid_conflict')
    f.spawn(34.3,uid=30,client=9,tankid=91,reject='userid_tankid_conflict')
    three=f.spawn(35.,uid=50,client=10,tankid=91,state='pending')
    f.spawn(35.1,uid=30,client=9,tankid=91,reject='multi_key_conflict')
    f.disconnect(36.,two)
    f.transition(36.,two,'TANK_UNCONFIRM_TRANSIENT','transient')
    f.disconnect(36.1,two,True)
    f.transition(40.,three,'TANK_UNCONFIRMED','unconfirmed')
    f.close(46.,two,'TANK_DISCONNECT','client_disconnect_timeout')
    f.close(50.,three,'TANK_STALE','unconfirmed_timeout')
    f.map_end(55.)
    f.map_start(0.)
    f.begin(1.,activity=True)
    f.post(2.)
    f.spawn(3.,uid=60,tankid=80,client=5)
    f.map_end(10.)
    f.emit('PLUGIN_UNLOAD',gametime=10.1,**f.counts())
    return f


class Tests(unittest.TestCase):
    def check(self, fixture, ok=True):
        v=Validator()
        v.validate(fixture.lines())
        if ok:
            self.assertEqual(v.errors,[], '\n'.join(v.errors))
        else:
            self.assertTrue(v.errors, 'corrupt synthetic log incorrectly passed')
        return v

    def test_normal(self):
        f=normal()
        self.check(f)
        (ROOT/'build/spawn-logger-v023/synthetic-normal.log').write_text(''.join(f.lines()),encoding='utf-8')
        corrupt=copy.deepcopy(f)
        next(fields for e,fields in corrupt.events if e=='TANK_SPAWN')['tracked_alive']=99
        (ROOT/'build/spawn-logger-v023/synthetic-corrupt.log').write_text(''.join(corrupt.lines()),encoding='utf-8')
        self.check(corrupt,False)

    def test_begin_ambiguity_propagation(self):
        for activity,raw in [(True,False),(False,False),(False,True),(True,True)]:
            with self.subTest(activity=activity,raw=raw):
                f=Fixture()
                if raw:f.raw(.5)
                f.begin(1.,activity=activity)
                f.spawn(2.)
                self.check(f)
                expected=int(activity or not raw)
                begin=next(fields for e,fields in f.events if e=='ROUND_BEGIN')
                self.assertEqual((begin['ambiguous'],begin['ctx_boundary_ambiguous']),(expected,expected))
                bad=copy.deepcopy(f)
                next(fields for e,fields in bad.events if e=='ROUND_BEGIN')['ctx_boundary_ambiguous']=1-expected
                self.check(bad,False)
                if expected:
                    bad=copy.deepcopy(f)
                    next(fields for e,fields in bad.events if e=='TANK_SPAWN')['ctx_boundary_ambiguous']=0
                    self.check(bad,False)
        # A later confirmed raw/post_nav round may reset an earlier ambiguous
        # round, without carrying its flag into the new round.
        f=Fixture();f.begin(1.);f.end(2.);f.raw(3.);f.begin(4.)
        self.check(f)
        begins=[fields for event,fields in f.events if event=='ROUND_BEGIN']
        self.assertEqual([fields['ctx_boundary_ambiguous'] for fields in begins],[1,0])

    def test_raw_archive_unload_without_round(self):
        f=Fixture();f.raw(1.)
        f.emit('ROUND_RAW_ARCHIVE',reason='unload_unassigned',count=1,first_raw_gametime=1.,last_raw_gametime=1.,gametime=2.,assigned=0)
        f.emit('PLUGIN_UNLOAD',gametime=2.,**f.counts())
        validator=self.check(f)
        self.assertEqual(validator.candidate_raw,[])

    def test_pending_transfer_death_observation_only(self):
        for role in ['owner','candidate']:
            with self.subTest(role=role):
                f=Fixture();f.begin(1.);seq=f.spawn(2.);f.candidate(3.,seq,20)
                uid=10 if role=='owner' else 20
                f.emit('TANK_OWNER_TRANSFER_DEATH_OBS',spawn_seq=seq,owner_userid=10,candidate_userid=20,
                       death_userid=uid,death_role=role,kill_evseq=1,gametime=4.,candidate_since=3.,candidate_age=1.,
                       disconnect_pending=0,action='observe_only',**f.counts())
                validator=self.check(f)
                self.assertEqual((len(validator.active),validator.active[seq].target,validator.active[seq].candidate),(1,20,3.))
                if role=='owner':
                    f.close(4.,seq)
                else:
                    f.emit('TANK_KILLED',matched=0,userid=20,tracked_before=1,confirmed_before=1,delta=0,gametime=4.,**f.counts())
                self.check(f)
                bad=copy.deepcopy(f)
                next(fields for e,fields in bad.events if e=='TANK_OWNER_TRANSFER_DEATH_OBS')['candidate_userid']=99
                self.check(bad,False)

    def test_state_snapshot_and_reset_after_map(self):
        f=Fixture();f.begin(1.);seq=f.spawn(2.)
        f.emit('TANK_STATE',gametime=2.,confirmed_records=1,transient=0,confirmed_semantics='client_state_sample',**f.counts())
        f.safe(3.);f.map_end(10.);f.map_start(0.)
        f.emit('TANK_SPAWN_RAW',evseq=2,userid=0,gametime=.1)
        f.emit('TANK_SPAWN',evseq=2,userid=0,accepted=0,reason='userid_missing',gametime=.1,safe_dt='NA',round_dt='NA',**f.counts())
        self.check(f)
        next(fields for e,fields in f.events if e=='TANK_STATE')['confirmed_records']=2
        self.check(f,False)

    def test_unknown_event_and_sample_semantics(self):
        f=Fixture();f.emit('UNKNOWN_EVENT');self.check(f,False)
        f=Fixture();f.emit('TANK_STATE',gametime=0.,confirmed_records=0,transient=0,confirmed_semantics='real_entity_total',**f.counts());self.check(f,False)

    def test_multiple_sessions(self):
        f=normal()
        second=normal()
        for _,fields in second.events:
            fields['session']='synthetic-B'
        f.events+=second.events
        self.check(f)

    def test_empty_and_wrong_schema(self):
        for lines in [[], ['v021|PLUGIN_LOAD|version=0.2.1\n']]:
            v=Validator(); v.validate(lines); self.assertTrue(v.errors)

    def test_mutated_fields(self):
        cases=[('ROUND_BEGIN','round',7),('ROUND_BEGIN','stats_reset',2),('ROUND_BEGIN','anchor_gametime',999.),
               ('ROUND_START_DECISION','stats_reset',1),('ROUND_TIMES','anchor_gametime',99.),
               ('ROUND_TIMES','raw_count',10),('ROUND_TIMES','post_nav_age',123),
               ('TANK_SPAWN','tracked_alive',99),('TANK_SPAWN','pending',99),('TANK_SPAWN','unconfirmed',99),
               ('TANK_SPAWN','confirmed_alive',99),('TANK_SPAWN','accepted',3),
               ('SAFE_EXIT','first_event',1),('SAFE_EXIT','first_confirmed',1),('SAFE_EXIT','round_dt',-1),
               ('SAFE_EXIT','first_event_userid',99),('SAFE_EXIT','safe_dt',77),
               ('TANK_OWNER_TRANSFER','userid_old',999),('TANK_OWNER_TRANSFER','userid_new',999),
               ('TANK_OWNER_TRANSFER','spawn_gametime',0),('TANK_OWNER_TRANSFER','ghost',1),
               ('TANK_OWNER_TRANSFER','class',-1),('TANK_OWNER_TRANSFER','alive',0),
               ('TANK_KILLED','tracked_delta',0),('TANK_KILLED','tracked_before',99),('TANK_KILLED','lifetime',999),
               ('ROUND_SUMMARY','post_nav',99),('ROUND_SUMMARY','spawns',99),('ROUND_SUMMARY','safe_events',99),
               ('PLUGIN_LOAD','session',''),('PLUGIN_LOAD','obs',99),('PLUGIN_LOAD','version','0.2.1'),
               ('MAP_START','ctx_map',99),('MAP_START','ctx_round',99),('MAP_START','ctx_uid','bad')]
        for event,key,value in cases:
            with self.subTest(event=event,key=key):
                f=normal()
                match=next(fields for e,fields in f.events if e==event)
                match[key]=value
                self.check(f,False)

    def test_missing_fields_and_truncation(self):
        for event,key in [('PLUGIN_LOAD','session'),('TANK_SPAWN','pending'),('TANK_SPAWN','evseq'),('ROUND_BEGIN','anchor_gametime'),
                          ('TANK_OWNER_TRANSFER','spawn_seq'),('ROUND_END','event_order')]:
            f=normal()
            del next(fields for e,fields in f.events if e==event)[key]
            self.check(f,False)
        v=Validator();v.validate(['v023|PLUGIN_LOAD|session=A|session=B\n']);self.assertTrue(v.errors)

    def test_reused_seq_after_map(self):
        f=normal()
        next(fields for e,fields in reversed(f.events) if e=='TANK_SPAWN' and fields['accepted']==1)['seq']=1
        self.check(f,False)

    def test_early_disconnect_close(self):
        f=Fixture();f.begin(1.);seq=f.spawn(2.);f.disconnect(3.,seq)
        f.transition(3.,seq,'TANK_UNCONFIRM_TRANSIENT','transient')
        f.close(4.,seq,'TANK_DISCONNECT','client_disconnect_timeout')
        self.check(f,False)

    def test_pending_disconnect_still_expires_and_timeout(self):
        f=Fixture();f.begin(1.);seq=f.spawn(2.,state='pending');f.disconnect(3.,seq);f.candidate(4.,seq,20)
        f.transition(7.,seq,'TANK_UNCONFIRMED','unconfirmed')
        f.emit('TANK_OWNER_TRANSFER_TIMEOUT',spawn_seq=seq,new_userid=20,keep_old=0,reason='ghost_unknown',gametime=14.)
        f.close(14.,seq,'TANK_STALE','transfer_timeout_old_invalid')
        self.check(f)

    def test_expired_raw_archive_and_future_boundary(self):
        f=Fixture();f.raw(1.);f.begin(2.);f.end(10.);f.raw(11.);f.post(42.,True)
        f.archive(100.);f.raw(100.);f.begin(101.)
        self.check(f)

    def test_transfer_chain(self):
        f=Fixture();f.begin(1.);seq=f.spawn(2.);f.candidate(3.,seq,20)
        f.emit('TANK_OWNER_TRANSFER_CHAIN',spawn_seq=seq,owner_userid=10,previous_target=20,new_userid=30,gametime=4.,deadline_kept=1)
        f.tanks[seq]['target']=30
        f.transfer(5.,seq,9)
        self.check(f)

    def test_transient_recovery_and_timeout(self):
        f=Fixture();f.begin(1.);seq=f.spawn(2.)
        f.transition(3.,seq,'TANK_UNCONFIRM_TRANSIENT','transient')
        f.transition(4.,seq,'TANK_RECONFIRM','confirmed')
        f.transition(5.,seq,'TANK_UNCONFIRM_TRANSIENT','transient')
        f.close(15.,seq,'TANK_STALE','confirmed_lost_timeout')
        self.check(f)

    def test_transfer_conflict_rejected(self):
        f=Fixture();f.begin(1.);one=f.spawn(2.);two=f.spawn(3.,uid=20,tankid=81,client=6)
        f.candidate(4.,one,20)
        f.emit('TANK_OWNER_TRANSFER_WAIT',spawn_seq=one,new_userid=20,reason='new_userid_already_tracked',gametime=4.)
        f.emit('TANK_OWNER_TRANSFER_TIMEOUT',spawn_seq=one,new_userid=20,keep_old=1,reason='new_userid_already_tracked',gametime=14.)
        self.check(f)
        f=Fixture();f.begin(1.);one=f.spawn(2.);f.spawn(3.,uid=20,tankid=81,client=6);f.candidate(4.,one,20);f.transfer(5.,one,6)
        self.check(f,False)

    def test_active_round_cannot_split(self):
        f=Fixture();f.raw(1.);f.begin(2.);f.raw(10.);f.begin(11.)
        self.check(f,False)

    def test_invalid_raw_cannot_initialize(self):
        f=Fixture();f.begin(1.,activity=True)
        next(fields for e,fields in f.events if e=='SAFE_EXIT_RAW')['is_survivor']=0
        self.check(f,False)

    def test_duplicate_state_rejected(self):
        f=Fixture();f.begin(1.);seq=f.spawn(2.)
        f.transition(3.,seq,'TANK_UNCONFIRM_TRANSIENT','transient')
        f.transition(4.,seq,'TANK_UNCONFIRM_TRANSIENT','transient')
        self.check(f,False)


if __name__=='__main__':
    (ROOT/'build/spawn-logger-v023').mkdir(parents=True, exist_ok=True)
    suite=unittest.defaultTestLoader.loadTestsFromTestCase(Tests)
    result=unittest.TextTestRunner(verbosity=2).run(suite)
    report=dict(kind='synthetic logs only', game_dynamic_validation='NOT TESTED',
                test_methods=result.testsRun,failures=len(result.failures),errors=len(result.errors),passed=result.wasSuccessful())
    (ROOT/'build/spawn-logger-v023/synthetic-tests.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    raise SystemExit(not result.wasSuccessful())
