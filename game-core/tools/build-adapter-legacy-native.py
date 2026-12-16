#!/usr/bin/env python3
"""Compact table of what upstream's own generator makes for the adapter matrix rows the pinned clean factory used to answer (kind 0) and the wild constructor rows
(kind 1) that it answered: tests/enemy_moveset_test.c compares the weighted generator's adapter with these instead of with the factory.
usage: build-adapter-legacy-native.py <wild-adapter.json> <boss-adapter.json> <legacy-inputs.json> <out.inc>"""
from pathlib import Path
import json, math, sys
assert len(sys.argv) == 5
rd = lambda n: json.loads(Path(sys.argv[n]).read_text())
wild, boss, legacy = rd(1), rd(2), rd(3)
want = [(r['kind'], r['index'], bool(r['input']['boss'])) for r in legacy if r['legacy']]
got = [(r['kind'], r['index'], False) for r in wild['rows']] + [(r['kind'], r['index'], True) for r in boss['rows']]
assert sorted(want) == sorted(got), 'the producers did not replay exactly the factory-answered rows'
def rng(s):
    v = s.split(',')
    assert len(v) == 5 and v[0] == '!rnd'
    n = list(map(float, v[1:]))
    assert all(math.isfinite(x) for x in n) and n[0] >= 0 and all(0 <= x < 1 for x in n[1:])
    return '{' + ','.join(v[1:] + ['0']) + '}'
lines = ['/* What upstream\'s own generator (1.12.3.0) makes for the rows the pinned clean factory answered; never C-derived. */',
         'typedef struct{int kind,index,n;pr_rng before,after;int moves[4][4];} adapter_native_case;',
         'static const adapter_native_case native_adapter_cases[]={']
for r in sorted(wild['rows'] + boss['rows'], key=lambda r: (r['kind'], r['index'])):
    mv = r['moves']
    assert len(mv) <= 4
    rows = [[v['move'], v['used'], v['up'], v['max']] for v in mv] + [[0, 0, 0, 0]] * (4 - len(mv))
    lines.append('{%d,%d,%d,%s,%s,{%s}},' % (r['kind'], r['index'], len(mv), rng(r['before']), rng(r['after']),
                 ','.join('{' + ','.join(map(str, x)) + '}' for x in rows)))
lines.append('};')
Path(sys.argv[4]).write_text('\n'.join(lines) + '\n')
