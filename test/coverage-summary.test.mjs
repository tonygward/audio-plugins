// audio-plugins#397: the line coverage summary counts each plugin's own Source lines and shared/Source once.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { execFileSync } from 'node:child_process';

test('a Cobertura report and an LCOV report give each plugin its own lines, and shared lines are merged', () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'coverage-'));
  fs.writeFileSync(path.join(dir, 'eq.cobertura.xml'), String.raw`<coverage><packages><package><classes>
    <class filename="C:\dev\audio-plugins\eq\Source\Filter.h"><lines><line number="1" hits="3"/><line number="2" hits="0"/></lines></class>
    <class filename="C:\dev\audio-plugins\shared\Source\Meter.h"><lines><line number="10" hits="1"/><line number="11" hits="0"/></lines></class>
    <class filename="C:\dev\JUCE\modules\juce_core\x.cpp"><lines><line number="1" hits="0"/></lines></class>
  </classes></package></packages></coverage>`);
  fs.writeFileSync(path.join(dir, 'maximiser.lcov'),
    'SF:/Users/runner/work/audio-plugins/maximiser/Source/Limiter.h\nDA:5,1\nDA:6,1\nDA:7,0\nend_of_record\n' +
    'SF:/Users/runner/work/audio-plugins/shared/Source/Meter.h\nDA:11,2\nend_of_record\n' +
    'SF:/Users/runner/work/audio-plugins/maximiser/Tests/MaximiserTests.cpp\nDA:1,1\nend_of_record\n');
  const json = path.join(dir, 'summary.json');
  execFileSync(process.execPath, ['scripts/coverage/summarise.mjs', path.join(dir, 'eq.cobertura.xml'), path.join(dir, 'maximiser.lcov'), '--json', json]);
  const rows = Object.fromEntries(JSON.parse(fs.readFileSync(json, 'utf8')).map(r => [r.name, r]));
  assert.equal(rows.eq.total, 2);
  assert.equal(rows.eq.run, 1);
  assert.equal(rows.maximiser.total, 3, 'tests and JUCE are not counted');
  assert.equal(rows.maximiser.run, 2);
  const shared = rows['shared (all plugins together)'];
  assert.equal(shared.total, 2);
  assert.equal(shared.run, 2, 'a shared line run by any plugin counts as run');
});
