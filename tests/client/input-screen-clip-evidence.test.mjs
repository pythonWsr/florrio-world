import assert from 'node:assert/strict';
import test from 'node:test';
import { probeInputScreenClipEvidence } from '../../tools/client/recovery/input-screen-clip-evidence.mjs';

const report = await probeInputScreenClipEvidence();

test('original Settings axis-aligned intersections retain canonical corner bits', () => {
  assert.equal(report.corners.rows.length, 11);
  for (const row of report.corners.rows) {
    assert.equal(row.orderedCanonicalMatch, true, row.name);
    assert.deepEqual(row.live.pointBits, row.canonicalBits, row.name);
    assert.equal(row.live.pointCount, row.canonical.length, row.name);
  }
  const partial = report.corners.rows.find(row => row.name === 'credits-partial');
  assert.deepEqual(partial.live.points, [
    [15, 481.39996337890625], [305, 481.39996337890625], [305, 500], [15, 500],
  ]);
  for (const name of ['touching-edge', 'touching-corner',
    'zero-width', 'zero-height', 'nan-clip-width']) {
    const row = report.corners.rows.find(item => item.name === name);
    assert.deepEqual(row.live.points, [], name);
    assert(row.hits.every(item => item.hit === 0), name);
  }
  assert.deepEqual(report.corners.hostCalls, []);
  assert.equal(report.corners.transformation.codeAndDataUnchanged, true);
});

test('original retained capture bypasses a changed empty clip', () => {
  assert.deepEqual(report.capture.emptyPath.points, []);
  assert(report.capture.emptyHits.every(item => item.hit === 0));
  assert.deepEqual(report.capture.rows.map(item => item.selected), [true, false, true, false]);
  assert.deepEqual(report.capture.rows[0].after, {
    primaryDown: true, released: false, hovered: true, generation: 37,
  });
  assert.deepEqual(report.capture.rows[2].after, {
    primaryDown: false, released: true, hovered: true, generation: 37,
  });
  assert.deepEqual(report.capture.hostCalls, []);
  assert.equal(report.capture.transformation.originalFunctionBodiesUnchanged, true);
});

test('original Credits distinguishes unregistered targets and registered empty paths', () => {
  const rows = report.creditsLifetime.rows;
  assert.equal(rows.length, 7);
  assert.equal(rows[1].targets[1].registered, false);
  assert.equal(rows[1].targets[1].routedRegion, null);
  assert(rows[1].targets[1].hits.some(item => item.hit === 1));
  for (const row of rows.slice(2, 4)) {
    assert.equal(row.registrations, 3);
    for (const target of row.targets) {
      assert.equal(target.registered, true);
      assert.deepEqual(target.live.points, []);
      assert.deepEqual(target.routedRegion, []);
      assert(target.hits.every(item => item.hit === 0));
      assert(target.inlinePoints.flat().some(value => value !== 0));
    }
  }
  for (const row of [rows[0], ...rows.slice(4)]) {
    for (const target of row.targets) {
      assert.equal(target.registered, true);
      assert.equal(target.live.pointCount, 4);
      assert(target.hits.some(item => item.hit === 1));
    }
  }
  assert.equal(report.creditsLifetime.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.temporaryPathCacheLifetime, 'fresh-cache-released-after-each-observation');
});
