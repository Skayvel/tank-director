#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check complete v023 logs; synthetic checks are NOT game dynamic validation.

Preserves anomalous evidence. Fails on malformed/missing state, identity,
counts, timing, session order, or boundary invariants. confirmed_alive is a
client-state sample, so only its bounds, never real entity counts, are proven.
"""
from __future__ import annotations
import argparse
from dataclasses import dataclass
import math
from pathlib import Path
import sys
from collections import Counter


@dataclass
class Tank:
    userid: int
    client: int
    tankid: int
    state: str
    spawned: float
    round: int
    disconnect: float | None = None
    transient: float | None = None
    target: int | None = None
    candidate: float | None = None


def parse_line(raw: str):
    marker = raw.find('v023|')
    if marker < 0:
        return None
    parts = raw[marker + 5:].rstrip('\r\n').split('|')
    fields = {}
    for part in parts[1:]:
        if '=' not in part:
            raise ValueError(f'malformed field {part!r}')
        key, value = part.split('=', 1)
        if not key or key in fields:
            raise ValueError(f'empty/duplicate field {key!r}')
        fields[key] = value
    return parts[0], fields


class Validator:
    def __init__(self):
        self.errors = []
        self.counts = Counter()
        self.parsed = 0
        self.session = None
        self.sessions = set()
        self.obs = 0
        self.loaded = False
        self.unloaded = False
        self.map = 0
        self.round = 0
        self.ended = False
        self.map_ended = False
        self.active = {}
        self.sequences = set()
        self.last_spawn = 0
        self.anchor = None
        self.origin = None
        self.first_post = None
        self.last_post = None
        self.raw_first = None
        self.raw_last = None
        self.raw_count = 0
        self.post_count = 0
        self.safe_first = None
        self.safe_confirmed = None
        self.safe_uid = 0
        self.safe_confirmed_uid = 0
        self.spawns = 0
        self.safe_events = 0
        self.reset_count = 0
        self.last_summary = None
        self.boundary = None
        self.end_time = None
        self.end_order = None
        self.candidate_raw = []
        self.spawn_raw = {}
        self.safe_raw = None
        self.last_post_raw = None
        self.round_ambiguous = False
        self.map_state = 'initializing'
        self.boundary_order = 0
        self.raw_pending = None
        self.last_raw_seq = 0
        self.map_init_seen = False

    def fail(self, message):
        self.errors.append(f'line {self.line}: {message}')

    def integer(self, f, key):
        if key not in f:
            raise ValueError(f'missing {key}')
        return int(f[key])

    def number(self, f, key, nullable=False):
        if key not in f:
            raise ValueError(f'missing {key}')
        if nullable and f[key] == 'NA':
            return None
        v = float(f[key])
        if not math.isfinite(v):
            raise ValueError(f'non-finite {key}')
        return v

    def equal(self, actual, expected, message):
        if actual is None or expected is None:
            ok = actual is None and expected is None
        elif isinstance(actual, float) or isinstance(expected, float):
            ok = actual is not None and expected is not None and abs(actual - expected) <= .0031
        else:
            ok = actual == expected
        if not ok:
            self.fail(f'{message}: got {actual}, expected {expected}')

    def need_tank(self, f):
        seq = self.integer(f, 'spawn_seq')
        if seq not in self.active:
            raise ValueError(f'inactive spawn_seq={seq}')
        return seq, self.active[seq]

    def snapshots(self, f):
        expected = {
            'tracked_alive': len(self.active),
            'pending': sum(t.state == 'pending' for t in self.active.values()),
            'unconfirmed': sum(t.state in ('unconfirmed', 'transient') for t in self.active.values()),
        }
        if 'confirmed_records' in f:
            self.equal(self.integer(f, 'confirmed_records'), sum(t.state == 'confirmed' for t in self.active.values()), 'confirmed_records')
        if 'transient' in f:
            self.equal(self.integer(f, 'transient'), sum(t.state == 'transient' for t in self.active.values()), 'transient')
        for key, value in expected.items():
            if key in f:
                self.equal(self.integer(f, key), value, key)
        upper = sum(t.state == 'confirmed' and t.disconnect is None for t in self.active.values())
        for key in ('confirmed_alive', 'confirmed_before'):
            if key in f:
                value = self.integer(f, key)
                # before snapshots are checked for range against pre-change separately.
                if key == 'confirmed_alive' and not 0 <= value <= upper:
                    self.fail(f'{key}={value} exceeds currently eligible confirmed records {upper}')
                if value < 0:
                    self.fail(f'{key} is negative')
        if 'max_tracked_alive' in f and self.integer(f, 'max_tracked_alive') < len(self.active):
            self.fail('max_tracked_alive below current tracked count')
        if 'max_confirmed_alive' in f and 'confirmed_alive' in f:
            if self.integer(f, 'max_confirmed_alive') < self.integer(f, 'confirmed_alive'):
                self.fail('max_confirmed_alive below current sample')

    def pre_counts(self, f):
        for key, value in [('tracked_before', len(self.active)),
                           ('pending_before', sum(t.state == 'pending' for t in self.active.values())),
                           ('unconfirmed_before', sum(t.state in ('unconfirmed', 'transient') for t in self.active.values()))]:
            if key in f:
                self.equal(self.integer(f, key), value, key)
        if 'confirmed_before' in f:
            upper = sum(t.state == 'confirmed' and t.disconnect is None for t in self.active.values())
            if not 0 <= self.integer(f, 'confirmed_before') <= upper:
                self.fail('confirmed_before exceeds eligible pre-change records')

    def validate(self, lines):
        for self.line, raw in enumerate(lines, 1):
            try:
                parsed = parse_line(raw)
                if parsed is None:
                    continue
                event, f = parsed
                self.parsed += 1
                self.counts[event] += 1
                self.consume(event, f)
            except (ValueError, KeyError, TypeError) as error:
                self.fail(str(error))
        if self.parsed == 0:
            self.errors.append('no v023 records (empty/wrong-schema log cannot PASS)')
        if not self.loaded:
            self.errors.append('no PLUGIN_LOAD in final session; complete log required')
        if self.raw_pending is not None:
            self.errors.append('raw event without decision at EOF')
        if self.boundary is not None:
            self.errors.append('new boundary decision without ROUND_BEGIN')
        if self.spawn_raw or self.safe_raw is not None:
            self.errors.append('unfinished raw activity evidence at EOF')
        return self.errors

    def consume(self, event, f):
        known = {'HOOK_OK','HOOK_FAIL','TIMER_FAIL','PLUGIN_LOAD','PLUGIN_UNLOAD','MAP_START','MAP_END',
                 'EVENT_NULL','ROUND_START_RAW','ROUND_START_DECISION','ROUND_MARKER','ROUND_POST_NAV_DECISION',
                 'ROUND_BOUNDARY_DECISION','ROUND_BEGIN','ROUND_TIMES','ROUND_RAW_ATTRIBUTION','ROUND_RAW_ARCHIVE',
                 'ROUND_ANCHOR_CONFIRMED','ROUND_REANCHOR','ROUND_REANCHOR_REJECT','ROUND_ACTIVITY_AMBIGUOUS',
                 'ROUND_END','ROUND_SUMMARY','SAFE_EXIT_RAW','SAFE_EXIT_REJECT','SAFE_EXIT',
                 'TANK_SPAWN_RAW','TANK_SPAWN','TANK_KILLED','TANK_STATE','TANK_CLEAR','TANK_STALE','TANK_DISCONNECT',
                 'TANK_DISCONNECT_PENDING','TANK_CONFIRM','TANK_RECONFIRM','TANK_UNCONFIRMED','TANK_UNCONFIRM_TRANSIENT',
                 'OWNER_REPLACE_RAW','TANK_OWNER_TRANSFER_FAIL','TANK_OWNER_TRANSFER_CANDIDATE','TANK_OWNER_TRANSFER_WAIT',
                 'TANK_OWNER_TRANSFER_CHAIN','TANK_OWNER_TRANSFER_CONFLICT','TANK_OWNER_TRANSFER','TANK_OWNER_TRANSFER_TIMEOUT',
                 'TANK_OWNER_TRANSFER_DEATH_OBS','LOG_TRUNCATED','MAP_INIT_BEGIN','MAP_TRANSITION_BEGIN','MAP_ACTIVITY_REJECT'}
        if event not in known:
            raise ValueError(f'unknown event {event}')
        required = {
            'TANK_STATE': ('tracked_alive','confirmed_alive','pending','unconfirmed','confirmed_records','transient','confirmed_semantics'),
            'ROUND_SUMMARY': ('spawns','safe_events','post_nav','raw_dup','tracked_alive','pending','unconfirmed'),
            'ROUND_BEGIN': ('round','previous_round','stats_reset','anchor_gametime','anchor_origin','anchor_confirmed_by','ambiguous'),
            'TANK_SPAWN': ('evseq','userid','accepted','tracked_alive','confirmed_alive','pending','unconfirmed'),
            'TANK_KILLED': ('matched','tracked_before','tracked_alive','confirmed_before','confirmed_alive'),
        }.get(event, ())
        missing = [key for key in required if key not in f]
        if missing:
            raise ValueError('missing fields: ' + ', '.join(missing))
        session = f.get('session', '')
        if not session or session == 'none':
            raise ValueError('missing/invalid session')
        if session != self.session:
            if session in self.sessions:
                raise ValueError('reused/interleaved session')
            if self.session is not None and self.active:
                self.fail('session changed with active records and no cleanup')
            if self.session is not None and (self.candidate_raw or self.raw_pending is not None
                    or self.spawn_raw or self.safe_raw is not None or self.boundary is not None):
                self.fail('session changed with unresolved raw/boundary evidence')
            old_errors, old_counts, old_parsed, old_sessions, line = self.errors, self.counts, self.parsed, self.sessions, self.line
            self.__init__()
            self.errors, self.counts, self.parsed, self.sessions, self.line = old_errors, old_counts, old_parsed, old_sessions, line
            self.session = session
            self.sessions.add(session)
        state = f.get('ctx_map_state')
        if state not in ('active', 'transition', 'initializing'):
            raise ValueError('missing/invalid ctx_map_state')
        for key in ('ctx_attribution', 'ctx_clock_comparable'):
            if key not in f: raise ValueError(f'missing {key}')
        comparable = self.integer(f, 'ctx_clock_comparable')
        if comparable not in (0, 1): self.fail('clock flag is not boolean')
        if state == 'active': self.equal(comparable, 1, 'active map clock must be comparable')
        if event in ('PLUGIN_LOAD', 'MAP_START'):
            if event == 'MAP_START' and not self.map_init_seen: self.fail('MAP_START without MAP_INIT_BEGIN')
            self.map_state = 'active'
            self.equal(comparable, 1, 'active clock')
        elif event == 'MAP_TRANSITION_BEGIN':
            self.map_state = 'transition'
        elif event == 'MAP_INIT_BEGIN':
            self.map_state = 'initializing'
            self.map_init_seen = True
            self.equal(comparable, 0, 'initializing clock')
        self.equal(state, self.map_state, 'map lifecycle state')
        self.equal(f['ctx_attribution'], 'current_map' if state == 'active' else 'unassigned', 'event attribution context')
        formal = event in ('ROUND_BEGIN','ROUND_BOUNDARY_DECISION','ROUND_RAW_ATTRIBUTION','ROUND_ANCHOR_CONFIRMED',
                          'SAFE_EXIT','TANK_OWNER_TRANSFER','TANK_OWNER_TRANSFER_CANDIDATE','TANK_OWNER_TRANSFER_CHAIN',
                          'TANK_CONFIRM','TANK_RECONFIRM','TANK_UNCONFIRMED','TANK_UNCONFIRM_TRANSIENT')
        formal = formal or event == 'TANK_SPAWN' and f.get('accepted') == '1'
        if formal and state != 'active': self.fail('formal state mutation outside active map')
        if 'event_order' in f:
            order = self.integer(f, 'event_order')
            if event in ('ROUND_START_RAW','ROUND_MARKER','ROUND_END'):
                if order <= self.boundary_order: self.fail('boundary event order is not session-monotonic')
                self.boundary_order = order
            elif event in ('ROUND_START_DECISION','ROUND_BOUNDARY_DECISION'):
                self.equal(order, self.boundary_order, 'decision event order')
        if event == 'ROUND_START_RAW':
            if self.raw_pending is not None: self.fail('raw event without previous decision')
            self.equal(self.integer(f, 'raw_seq'), self.last_raw_seq + 1, 'raw sequence progression')
            self.last_raw_seq = self.integer(f, 'raw_seq')
            self.raw_pending = (self.number(f, 'gametime'), self.integer(f, 'event_order'), self.map, state)
            if state != 'active': self.equal(f.get('attribution'), 'unassigned', 'transition raw attribution')
        if event == 'ROUND_START_DECISION':
            if self.raw_pending is None: raise ValueError('raw decision without raw event')
            self.equal(self.integer(f, 'raw_seq'), self.last_raw_seq, 'raw decision sequence')
            stamp, order, raw_map, raw_state = self.raw_pending
            if raw_state != 'active':
                self.equal(f.get('decision'), 'unassigned', 'transition raw decision')
                self.equal(self.integer(f, 'candidate_count'), 0, 'transition raw not buffered')
                self.equal(self.integer(f, 'stats_reset'), 0, 'transition raw reset')
            else:
                self.candidate_raw.append((stamp, order))
            self.raw_pending = None
        if event in ('ROUND_RAW_ARCHIVE', 'ROUND_RAW_ATTRIBUTION') and self.candidate_raw:
            # Archives may run under the next map clock, but refer to the old stored map context.
            if event == 'ROUND_RAW_ARCHIVE':
                self.equal(self.integer(f, 'raw_map_id'), self.map, 'archive source map')
                self.equal(self.integer(f, 'first_raw_order'), self.candidate_raw[0][1], 'archive first order')
        if event == 'MAP_START' and self.candidate_raw:
            self.fail('MAP_START silently discarded raw candidates')
        if event in ('MAP_END','PLUGIN_UNLOAD') and self.candidate_raw:
            self.fail('cleanup without raw archive')
        if event == 'TANK_OWNER_TRANSFER':
            seq = self.integer(f, 'spawn_seq')
            target = self.integer(f, 'userid_new')
            if any(other_seq != seq and other.target == target for other_seq, other in self.active.items()):
                self.fail('transfer consumes another pending reservation')
        obs = self.integer(f, 'obs')
        self.equal(obs, self.obs + 1, 'session obs sequence')
        self.obs = obs
        if self.unloaded:
            raise ValueError('event after PLUGIN_UNLOAD in same session')
        ctx_map = self.integer(f, 'ctx_map')
        ctx_round = self.integer(f, 'ctx_round')
        ctx_uid = f['ctx_uid']
        ambiguous = self.integer(f, 'ctx_boundary_ambiguous')
        if ambiguous not in (0, 1):
            self.fail('ctx_boundary_ambiguous is not boolean')
        if event == 'ROUND_BEGIN':
            expected_ambiguous = int(f['anchor_confirmed_by'] == 'activity' or f['anchor_origin'] == 'post_nav')
            self.equal(self.integer(f, 'ambiguous'), expected_ambiguous, 'ROUND_BEGIN ambiguity predicate')
            self.equal(ambiguous, expected_ambiguous, 'ROUND_BEGIN ambiguity context')
            self.round_ambiguous = bool(expected_ambiguous)
        elif event == 'MAP_START':
            self.equal(ambiguous, 0, 'MAP_START resets ambiguity')
            self.round_ambiguous = False
        else:
            if self.round_ambiguous and not ambiguous:
                self.fail('round ambiguity context cleared before new round/map')
            self.round_ambiguous = self.round_ambiguous or bool(ambiguous)
        expected_map = self.map + 1 if event == 'MAP_START' else self.map
        expected_round = 0 if event == 'MAP_START' else self.round + 1 if event == 'ROUND_BEGIN' else self.round
        self.equal(ctx_map, expected_map, 'ctx_map')
        self.equal(ctx_round, expected_round, 'ctx_round')
        self.equal(ctx_uid, f'm{expected_map}-r{expected_round}' if expected_round else 'none', 'ctx_uid')
        if event == 'PLUGIN_LOAD':
            if self.loaded:
                raise ValueError('duplicate PLUGIN_LOAD/session')
            self.loaded = True
            self.equal(f['version'], '0.2.3', 'plugin version')
            self.equal(f['confirmed_semantics'], 'client_state_sample', 'sample semantics')
        elif not self.loaded and event not in ('HOOK_OK', 'HOOK_FAIL', 'TIMER_FAIL'):
            raise ValueError('event before PLUGIN_LOAD')

        # Ordinary round= fields are attributed, raw events use round_context.
        if 'round' in f and event != 'ROUND_BEGIN' and not (event == 'ROUND_END' and state != 'active'):
            self.equal(self.integer(f, 'round'), expected_round, 'round attribution')
        if 'round_uid' in f and not (event == 'ROUND_END' and state != 'active'):
            self.equal(f['round_uid'], ctx_uid, 'round_uid')
        now = self.number(f, 'gametime') if 'gametime' in f else None
        for key in ('round_dt', 'anchor_age'):
            if key in f:
                actual = self.number(f, key, True)
                expected = None if self.anchor is None or not comparable else max(0., now - self.anchor)
                self.equal(actual, expected, key)
        for key, base in [('safe_dt', self.safe_first), ('confirmed_safe_dt', self.safe_confirmed)]:
            if key in f and event != 'SAFE_EXIT':
                self.equal(self.number(f, key, True), None if base is None or not comparable else max(0., now - base), key)

        if event == 'MAP_START':
            if self.active:
                self.fail('MAP_START without prior record cleanup')
            self.map = ctx_map
            self.round = 0
            self.anchor = None
            self.ended = False
            self.map_ended = False
            self.reset_count = 0
            self.candidate_raw.clear()
            self.spawn_raw.clear()
            self.safe_raw = None
            self.boundary = None
            self.safe_first = self.safe_confirmed = self.raw_first = self.raw_last = None
            self.first_post = self.last_post = None
            self.safe_uid = self.safe_confirmed_uid = self.raw_count = self.post_count = 0
            self.spawns = self.safe_events = 0
            self.last_summary = self.end_time = self.end_order = None
        elif event == 'ROUND_START_RAW':
            self.equal(self.integer(f, 'stats_reset'), 0, 'raw must not reset')
            # Staged until its decision, allowing an intervening old-candidate archive.
            pass
        elif event == 'ROUND_RAW_ARCHIVE':
            self.equal(self.integer(f, 'count'), len(self.candidate_raw), 'archive raw count')
            if not self.candidate_raw:
                raise ValueError('archive without raw evidence')
            self.equal(self.number(f, 'first_raw_gametime'), self.candidate_raw[0][0], 'archive first raw')
            self.equal(self.number(f, 'last_raw_gametime'), self.candidate_raw[-1][0], 'archive last raw')
            if f.get('reason') == 'expired_before_new_raw' and now - self.candidate_raw[0][0] <= 30.:
                self.fail('raw archive before expiry')
            self.equal(self.integer(f, 'assigned'), 0, 'archive never attributed')
            self.candidate_raw.clear()
        elif event == 'ROUND_START_DECISION' and state == 'active':
            self.equal(self.integer(f, 'stats_reset'), 0, 'round_start reset')
            self.equal(self.integer(f, 'candidate_count'), len(self.candidate_raw), 'candidate raw count')
            self.equal(self.number(f, 'first_raw_gametime'), self.candidate_raw[0][0], 'candidate first raw')
            self.equal(self.number(f, 'last_raw_gametime'), self.candidate_raw[-1][0], 'candidate last raw')
        elif event == 'ROUND_MARKER' and f.get('marker') == 'round_start_post_nav' and state == 'active':
            self.last_post_raw = now
        elif event == 'ROUND_BOUNDARY_DECISION':
            if self.boundary is not None:
                self.fail('second boundary decision without begin')
            evidence = f['evidence']
            if evidence == 'activity_fallback':
                safe = self.safe_raw is not None and self.safe_raw[0] > 0 and self.safe_raw[1] == 1 and self.safe_raw[2] == now
                spawn = any(uid > 0 and stamp == now for uid, stamp in self.spawn_raw.values())
                if not safe and not spawn:
                    self.fail('activity boundary without eligible raw activity')
            if self.round > 0 and not self.ended:
                self.fail('split of active round without round_end')
            if self.round > 0:
                if not self.candidate_raw or self.candidate_raw[0][1] <= self.end_order:
                    self.fail('new round without ordered post-end raw')
                elif not 0 <= now - self.candidate_raw[0][0] <= 30.003:
                    self.fail('new round with stale raw evidence')
            if evidence == 'end_raw_post_nav' and self.last_post_raw != now:
                self.fail('post_nav boundary without raw marker')
            self.boundary = (now, evidence)
        elif event == 'ROUND_BEGIN':
            if self.active:
                self.fail('ROUND_BEGIN with active records')
            self.equal(self.integer(f, 'round'), self.round + 1, 'round number progression')
            self.equal(self.integer(f, 'previous_round'), self.round, 'previous round')
            self.equal(self.integer(f, 'stats_reset'), 1, 'one reset per begin')
            if self.boundary is None:
                self.fail('ROUND_BEGIN without decision')
            if self.round > 0 and self.last_summary != self.round:
                self.fail('missing old round summary')
            self.round += 1
            self.reset_count += 1
            self.equal(self.reset_count, self.round, 'stats reset count')
            self.ended = False
            self.end_time = self.end_order = None
            self.anchor = self.number(f, 'anchor_gametime')
            self.origin = f['anchor_origin']
            if self.anchor > now + .003:
                self.fail('anchor is in the future')
            if self.origin == 'round_start':
                if not self.candidate_raw:
                    self.fail('raw anchor without raw evidence')
                else:
                    self.equal(self.anchor, self.candidate_raw[0][0], 'first raw anchor')
            else:
                self.equal(self.anchor, now, 'implicit/post_nav anchor')
            self.first_post = self.last_post = self.raw_first = self.raw_last = None
            self.raw_count = self.post_count = 0
            self.safe_first = self.safe_confirmed = None
            self.safe_uid = self.safe_confirmed_uid = 0
            self.spawns = self.safe_events = 0
            self.last_summary = None
            self.boundary = None
        elif event == 'ROUND_RAW_ATTRIBUTION':
            self.equal(self.integer(f, 'count'), len(self.candidate_raw), 'attributed raw count')
            if not self.candidate_raw:
                raise ValueError('raw attribution without raw')
            self.equal(self.number(f, 'first_raw_gametime'), self.candidate_raw[0][0], 'raw first evidence')
            self.equal(self.number(f, 'last_raw_gametime'), self.candidate_raw[-1][0], 'raw last evidence')
            if self.integer(f, 'assigned'):
                if self.raw_first is None:
                    self.raw_first = self.candidate_raw[0][0]
                self.raw_last = self.candidate_raw[-1][0]
                self.raw_count += len(self.candidate_raw)
            self.candidate_raw.clear()
        elif event == 'ROUND_TIMES':
            self.equal(self.number(f, 'anchor_gametime'), self.anchor, 'immutable anchor')
            self.equal(f['anchor_origin'], self.origin, 'immutable anchor source')
            self.equal(self.integer(f, 'raw_count'), self.raw_count, 'raw count')
            self.equal(self.number(f, 'first_raw_gametime', True), self.raw_first, 'first raw')
            self.equal(self.number(f, 'last_raw_gametime', True), self.raw_last, 'last raw')
            first = self.number(f, 'post_nav_gametime', True)
            last = self.number(f, 'last_post_nav_gametime', True)
            post_count = self.integer(f, 'post_nav_count')
            if f.get('reason') == 'post_nav':
                self.post_count += 1
                if self.first_post is None:
                    self.first_post = self.last_post_raw
                self.last_post = self.last_post_raw
            self.equal(post_count, self.post_count, 'post_nav count')
            self.equal(first, self.first_post, 'immutable first post_nav')
            self.equal(last, self.last_post, 'last post_nav')
            self.equal(self.number(f, 'post_nav_age', True), None if first is None or not comparable else max(0., now - first), 'post_nav age')
        elif event == 'ROUND_ANCHOR_CONFIRMED':
            self.equal(self.number(f, 'anchor_gametime'), self.anchor, 'confirmation kept anchor')
            self.equal(self.integer(f, 'stats_reset'), 0, 'confirmation reset')
        elif event in ('ROUND_REANCHOR', 'ROUND_REANCHOR_REJECT', 'LOG_TRUNCATED', 'TIMER_FAIL'):
            self.fail(f'{event} requires investigation')
        elif event == 'ROUND_POST_NAV_DECISION':
            self.equal(self.integer(f, 'stats_reset'), 0, 'post_nav decision reset')
        elif event == 'SAFE_EXIT_RAW':
            if self.safe_raw is not None:
                self.fail('SAFE_EXIT_RAW overwritten before processing')
            self.safe_raw = (self.integer(f, 'userid'), self.integer(f, 'is_survivor'), now)
        elif event == 'SAFE_EXIT_REJECT':
            if self.safe_raw is None:
                self.fail('safe rejection without raw evidence')
            self.safe_raw = None
        elif event == 'SAFE_EXIT':
            uid = self.integer(f, 'userid')
            if self.round == 0 or self.ended:
                self.fail('SAFE_EXIT attributed to inactive/ended round')
            if self.safe_raw is None or self.safe_raw[0] != uid:
                self.fail('SAFE_EXIT without matching raw')
            self.safe_raw = None
            self.safe_events += 1
            self.equal(self.integer(f, 'events'), self.safe_events, 'safe event count')
            first = int(uid > 0 and self.safe_first is None)
            confirmed = int(self.integer(f, 'is_survivor') == 1 and self.safe_confirmed is None)
            self.equal(self.integer(f, 'first_event'), first, 'first_event')
            self.equal(self.integer(f, 'first_confirmed'), confirmed, 'first_confirmed')
            if first:
                self.safe_first, self.safe_uid = now, uid
            if confirmed:
                self.safe_confirmed, self.safe_confirmed_uid = now, uid
            self.equal(self.integer(f, 'first_event_userid'), self.safe_uid, 'first safe userid')
            self.equal(self.integer(f, 'first_confirmed_userid'), self.safe_confirmed_uid, 'first confirmed safe userid')
            for key, base in [('safe_dt', self.safe_first), ('confirmed_safe_dt', self.safe_confirmed)]:
                self.equal(self.number(f, key, True), None if base is None else now - base, key)
        elif event == 'TANK_SPAWN_RAW':
            seq = self.integer(f, 'evseq')
            if seq in self.spawn_raw:
                self.fail('duplicate spawn raw evseq')
            self.spawn_raw[seq] = (self.integer(f, 'userid'), now)
        elif event == 'TANK_SPAWN':
            evseq = self.integer(f, 'evseq')
            raw = self.spawn_raw.pop(evseq, None)
            uid = self.integer(f, 'userid')
            if raw is None or raw[0] != uid:
                self.fail('spawn without matching raw evidence')
            accepted = self.integer(f, 'accepted')
            if accepted not in (0, 1):
                self.fail('accepted is not boolean')
            if accepted:
                if self.round == 0 or self.ended or uid <= 0:
                    self.fail('accepted spawn in invalid round/userid')
                seq = self.integer(f, 'seq')
                if seq in self.sequences or seq != self.last_spawn + 1:
                    self.fail('spawn_seq reused/non-monotonic (across rounds/maps)')
                self.sequences.add(seq)
                self.last_spawn = seq
                state = f['spawn_state']
                if state not in ('pending', 'confirmed'):
                    self.fail('invalid initial state')
                client, tankid = self.integer(f, 'client'), self.integer(f, 'tankid')
                for t in self.active.values():
                    if t.userid == uid or client > 0 and t.client == client or tankid > 0 and t.tankid == tankid:
                        self.fail('accepted spawn identity conflicts with active lifecycle')
                    if t.target == uid:
                        self.fail('accepted spawn consumes transfer reservation')
                self.pre_counts(f)
                self.active[seq] = Tank(uid, client, tankid, state, now, self.round)
                self.spawns += 1
                self.equal(self.integer(f, 'round_seq'), self.spawns, 'round spawn sequence')
            else:
                reason = f['reason']
                if uid <= 0 and reason not in ('userid_missing','map_not_active'):
                    self.fail('invalid userid rejection reason')
                if reason == 'duplicate_userid_tankid':
                    _, t = self.need_tank(f)
                    self.equal(uid, t.userid, 'duplicate userid')
                    self.equal(f['spawn_state'], t.state, 'duplicate state')
                    tankid = self.integer(f, 'tankid')
                    if self.integer(f, 'enriched'):
                        if t.tankid > 0 or tankid <= 0:
                            self.fail('invalid tankid enrichment')
                        t.tankid = tankid
                    if t.client <= 0 and self.integer(f, 'client') > 0 and t.disconnect is None:
                        t.client = self.integer(f, 'client')
                for key in ('userid_seq', 'tankid_seq', 'client_seq', 'reserved_seq'):
                    if key in f and self.integer(f, key) > 0 and self.integer(f, key) not in self.active:
                        self.fail(f'{key} references inactive conflict')
            for key in ('tracked_alive', 'confirmed_alive', 'pending', 'unconfirmed'):
                self.integer(f, key)
        elif event in ('TANK_CONFIRM', 'TANK_RECONFIRM', 'TANK_UNCONFIRMED', 'TANK_UNCONFIRM_TRANSIENT'):
            _, t = self.need_tank(f)
            if 'userid' in f:
                self.equal(self.integer(f, 'userid'), t.userid, 'state userid')
            if 'previous_state' in f:
                self.equal(f['previous_state'], t.state, 'state predecessor')
            if event == 'TANK_CONFIRM':
                if t.state not in ('pending', 'unconfirmed'):
                    self.fail('invalid TANK_CONFIRM transition')
                t.state = 'confirmed'
                t.client = self.integer(f, 'client')
            elif event == 'TANK_RECONFIRM':
                self.equal(t.state, 'transient', 'reconfirm predecessor')
                t.state, t.transient = 'confirmed', None
            elif event == 'TANK_UNCONFIRMED':
                self.equal(t.state, 'pending', 'unconfirmed predecessor')
                if now - t.spawned < 4.997:
                    self.fail('pending grace shortened')
                t.state = 'unconfirmed'
            else:
                self.equal(t.state, 'confirmed', 'transient predecessor')
                t.state, t.transient = 'transient', now
        elif event == 'TANK_DISCONNECT_PENDING':
            _, t = self.need_tank(f)
            self.equal(self.integer(f, 'userid'), t.userid, 'disconnect owner')
            if self.integer(f, 'duplicate') == 0:
                if t.disconnect is not None:
                    self.fail('disconnect deadline restarted')
                t.disconnect = now
            elif t.disconnect is None:
                self.fail('duplicate disconnect without pending')
        elif event == 'TANK_OWNER_TRANSFER_CANDIDATE':
            _, t = self.need_tank(f)
            self.equal(self.integer(f, 'old_userid'), t.userid, 'candidate old owner')
            if f['reason'] == 'created':
                if t.target is not None:
                    self.fail('candidate replaced without resolution')
                t.target, t.candidate = self.integer(f, 'new_userid'), now
            elif f['reason'] == 'same_candidate':
                self.equal(self.integer(f, 'new_userid'), t.target, 'duplicate candidate')
        elif event == 'TANK_OWNER_TRANSFER_WAIT':
            _, t = self.need_tank(f)
            self.equal(self.integer(f, 'new_userid'), t.target, 'wait candidate')
        elif event == 'TANK_OWNER_TRANSFER_DEATH_OBS':
            _, t = self.need_tank(f)
            if t.target is None or t.candidate is None:
                self.fail('transfer death observation without pending candidate')
            self.equal(self.integer(f, 'owner_userid'), t.userid, 'death observation owner')
            self.equal(self.integer(f, 'candidate_userid'), t.target, 'death observation target')
            self.equal(self.number(f, 'candidate_since'), t.candidate, 'death observation deadline origin')
            self.equal(self.number(f, 'candidate_age'), None if t.candidate is None else now - t.candidate, 'death observation candidate age')
            role = f['death_role']
            if role not in ('owner', 'candidate'):
                self.fail('invalid transfer death role')
            else:
                self.equal(self.integer(f, 'death_userid'), t.userid if role == 'owner' else t.target, 'observed death userid')
            self.equal(self.integer(f, 'disconnect_pending'), int(t.disconnect is not None), 'observed disconnect state')
            self.equal(f['action'], 'observe_only', 'transfer death action')
            if self.integer(f, 'kill_evseq') <= 0:
                self.fail('invalid observed kill sequence')
        elif event == 'TANK_OWNER_TRANSFER_CHAIN':
            _, t = self.need_tank(f)
            self.equal(self.integer(f, 'previous_target'), t.target, 'chain previous target')
            self.equal(self.integer(f, 'owner_userid'), t.userid, 'chain actual owner')
            t.target = self.integer(f, 'new_userid')
        elif event == 'TANK_OWNER_TRANSFER':
            seq, t = self.need_tank(f)
            newuid, client = self.integer(f, 'userid_new'), self.integer(f, 'client_new')
            self.equal(self.integer(f, 'userid_old'), t.userid, 'transfer old owner')
            self.equal(self.integer(f, 'client_old'), t.client, 'transfer old client')
            self.equal(newuid, t.target, 'transfer candidate')
            self.equal(self.number(f, 'spawn_gametime'), t.spawned, 'transfer lifetime origin')
            self.equal(self.integer(f, 'spawn_round'), t.round, 'transfer spawn round')
            for other_seq, other in self.active.items():
                if seq != other_seq and (newuid == other.userid or client == other.client):
                    self.fail('transfer merged/conflicted with another lifecycle')
            if newuid <= 0 or client <= 0:
                self.fail('transfer target invalid')
            for key, expected in [('team', 3), ('class', 8), ('alive', 1), ('ghost', 0)]:
                self.equal(self.integer(f, key), expected, f'transfer verified {key}')
            self.equal(self.integer(f, 'resolved_disconnect_pending'), int(t.disconnect is not None), 'disconnect resolved')
            t.userid, t.client, t.disconnect, t.target, t.candidate = newuid, client, None, None, None
        elif event == 'TANK_OWNER_TRANSFER_TIMEOUT':
            _, t = self.need_tank(f)
            self.equal(self.integer(f, 'new_userid'), t.target, 'timeout target')
            if t.candidate is None or now - t.candidate < 9.997:
                self.fail('transfer timeout before grace')
            t.target = t.candidate = None
        elif event in ('TANK_STALE', 'TANK_DISCONNECT', 'TANK_KILLED'):
            self.pre_counts(f)
            matched = event != 'TANK_KILLED' or self.integer(f, 'matched') == 1
            if matched:
                seq, t = self.need_tank(f)
                self.equal(self.integer(f, 'userid'), t.userid, 'closing owner')
                self.equal(self.integer(f, 'spawn_round'), t.round, 'closing spawn round')
                self.equal(self.number(f, 'lifetime', True), max(0., now - t.spawned) if comparable else None, 'lifetime')
                if event == 'TANK_DISCONNECT' and (t.disconnect is None or now - t.disconnect < 9.997 or t.target is not None):
                    self.fail('disconnect closed before grace/candidate resolution')
                if f.get('reason') == 'unconfirmed_timeout' and now - t.spawned < 14.997:
                    self.fail('unconfirmed closed before retention')
                if f.get('reason') == 'confirmed_lost_timeout' and (t.transient is None or now - t.transient < 9.997):
                    self.fail('transient closed before grace')
                self.active.pop(seq)
                if event == 'TANK_KILLED':
                    self.equal(self.integer(f, 'tracked_delta'), -1, 'kill delta')
            elif 'delta' in f:
                self.equal(self.integer(f, 'delta'), 0, 'unmatched death delta')
        elif event == 'TANK_CLEAR':
            if self.active:
                self.fail('TANK_CLEAR without individual closures')
        elif event == 'TANK_STATE':
            self.equal(f['confirmed_semantics'], 'client_state_sample', 'TANK_STATE semantics')
        elif event == 'ROUND_END':
            if state == 'active' and self.integer(f, 'duplicate') == 0 and self.round > 0:
                if self.ended:
                    self.fail('second nonduplicate round end')
                self.ended, self.end_time = True, now
                # event_order is monotonic on boundary raw/post/end; source
                # emits end evidence separately before summary/attribution.
                self.end_order = self.integer(f, 'event_order')
        elif event == 'ROUND_SUMMARY':
            self.equal(self.integer(f, 'spawns'), self.spawns, 'summary spawn count')
            self.equal(self.integer(f, 'safe_events'), self.safe_events, 'summary safe count')
            self.equal(self.integer(f, 'post_nav'), self.post_count, 'summary post_nav count')
            self.equal(self.integer(f, 'raw_dup'), max(0, self.raw_count - 1), 'summary raw duplicates')
            self.last_summary = self.round
        elif event == 'MAP_END':
            if self.active:
                self.fail('MAP_END with unclosed records')
            self.map_ended = True
        elif event == 'PLUGIN_UNLOAD':
            if self.active:
                self.fail('unload with active records')
            self.unloaded = True
        self.snapshots(f)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logfile', type=Path)
    args = parser.parse_args()
    validator = Validator()
    with args.logfile.open(encoding='utf-8-sig', errors='strict') as stream:
        validator.validate(stream)
    print(f'parsed={validator.parsed} sessions={len(validator.sessions)} active_at_eof={len(validator.active)}')
    print('events: ' + ', '.join(f'{e}={c}' for e, c in sorted(validator.counts.items())))
    for error in validator.errors:
        print(error, file=sys.stderr)
    print('FAIL' if validator.errors else 'PASS: internal log consistency only; game dynamic validation NOT TESTED')
    return int(bool(validator.errors))


if __name__ == '__main__':
    raise SystemExit(main())
