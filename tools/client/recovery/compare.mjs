import assert from 'node:assert/strict';
import { canonical, COMPARISONS_VERSION } from './fixture.mjs';

function difference(expected, observed, location = '$') {
  if (Object.is(expected, observed)) return null;
  if (typeof expected !== typeof observed || expected === null || observed === null) {
    return { path: location, expected, observed };
  }
  if (Array.isArray(expected) || Array.isArray(observed)) {
    if (!Array.isArray(expected) || !Array.isArray(observed)) return { path: location, expected, observed };
    for (let index = 0; index < Math.max(expected.length, observed.length); ++index) {
      if (index >= expected.length) return { path: `${location}[${index}]`, expected: null, observed: observed[index], extra: true };
      if (index >= observed.length) return { path: `${location}[${index}]`, expected: expected[index], observed: null, missing: true };
      const result = difference(expected[index], observed[index], `${location}[${index}]`);
      if (result) return result;
    }
    return null;
  }
  if (typeof expected === 'object') {
    for (const key of [...new Set([...Object.keys(expected), ...Object.keys(observed)])].sort()) {
      if (!Object.hasOwn(expected, key)) return { path: `${location}.${key}`, expected: null, observed: observed[key], extra: true };
      if (!Object.hasOwn(observed, key)) return { path: `${location}.${key}`, expected: expected[key], observed: null, missing: true };
      const result = difference(expected[key], observed[key], `${location}.${key}`);
      if (result) return result;
    }
    return null;
  }
  return { path: location, expected, observed };
}

export function validateObservations(events, { contiguous = true } = {}) {
  assert(Array.isArray(events) && events.length > 0, 'Empty observations are not a pass');
  for (const [index, event] of events.entries()) {
    assert(event && typeof event === 'object', 'Invalid observation');
    assert(Number.isSafeInteger(event.ordinal) && event.ordinal > 0, 'Invalid observation ordinal');
    if (contiguous) assert.equal(event.ordinal, index + 1, 'Observation sequence has a gap or duplicate');
    assert(Number.isSafeInteger(event.seq) && event.seq > 0, 'Invalid source event sequence');
    assert(Number.isSafeInteger(event.timeUs) && event.timeUs >= 0, 'Invalid observation time');
    assert(Number.isSafeInteger(event.frame) && event.frame >= 0, 'Invalid observation frame');
    assert(typeof event.layer === 'string' && event.layer.length > 0, 'Missing observation layer');
    assert(typeof event.obligation === 'string' && event.obligation.length > 0, 'Missing obligation');
    assert(Object.hasOwn(event, 'value'), 'Missing observation value');
    canonical(event);
  }
}

export function compareEvents(expected, observed, context = {}) {
  validateObservations(expected);
  validateObservations(observed, { contiguous: false });
  const layers = {};
  for (const event of [...expected, ...observed]) layers[event.layer] ??= {
    expectedCount: 0, observedCount: 0, comparedCount: 0, mismatches: 0, missing: 0, unexpected: 0,
  };
  for (const event of expected) ++layers[event.layer].expectedCount;
  for (const event of observed) ++layers[event.layer].observedCount;
  const mismatches = [];
  let lastEqual = null;
  for (let index = 0; index < Math.max(expected.length, observed.length); ++index) {
    const left = expected[index];
    const right = observed[index];
    if (!left) {
      ++layers[right.layer].unexpected;
      mismatches.push({ index, path: '$', expected: null, observed: right, extra: true });
    } else if (!right) {
      ++layers[left.layer].missing;
      mismatches.push({ index, path: '$', expected: left, observed: null, missing: true });
    } else {
      ++layers[left.layer].comparedCount;
      const result = difference(left, right);
      if (result) {
        ++layers[left.layer].mismatches;
        mismatches.push({ index, ...result });
      } else if (mismatches.length === 0) {
        lastEqual = { ordinal: left.ordinal, seq: left.seq, timeUs: left.timeUs, frame: left.frame };
      }
    }
  }
  const first = mismatches[0];
  const expectedEvent = first ? expected[first.index] ?? null : null;
  const observedEvent = first ? observed[first.index] ?? null : null;
  return {
    schema: 'florr.client-comparison/1', comparisonsVersion: COMPARISONS_VERSION, ...context,
    passed: mismatches.length === 0, expectedCount: expected.length, observedCount: observed.length,
    comparedCount: Math.min(expected.length, observed.length),
    mismatches: mismatches.filter((item) => !item.missing && !item.extra).length,
    missing: Math.max(0, expected.length - observed.length),
    unexpected: Math.max(0, observed.length - expected.length),
    layers,
    firstDifference: first ? {
      caseId: context.caseId ?? null, obligation: expectedEvent?.obligation ?? observedEvent?.obligation,
      layer: expectedEvent?.layer ?? observedEvent?.layer, lastEqual,
      ordinal: first.index + 1, seq: expectedEvent?.seq ?? observedEvent?.seq,
      timeUs: expectedEvent?.timeUs ?? observedEvent?.timeUs, frame: expectedEvent?.frame ?? observedEvent?.frame,
      ...first, expectedEvent, observedEvent,
    } : null,
  };
}

export function compareRgba(expected, observed, width, height) {
  assert(Number.isSafeInteger(width) && width > 0 && Number.isSafeInteger(height) && height > 0);
  assert.equal(expected.length, width * height * 4, 'Missing expected image bytes');
  assert.equal(observed.length, expected.length, 'Missing candidate image bytes');
  let changedPixels = 0;
  let maximumChannelDifference = 0;
  let sumPixelMaximum = 0;
  let firstDifference = null;
  for (let pixel = 0; pixel < width * height; ++pixel) {
    let maximum = 0;
    for (let channel = 0; channel < 4; ++channel) {
      const index = pixel * 4 + channel;
      const delta = Math.abs(expected[index] - observed[index]);
      maximum = Math.max(maximum, delta);
      if (delta && !firstDifference) firstDifference = {
        x: pixel % width, y: Math.floor(pixel / width), channel,
        expected: expected[index], observed: observed[index],
      };
    }
    if (maximum) ++changedPixels;
    maximumChannelDifference = Math.max(maximumChannelDifference, maximum);
    sumPixelMaximum += maximum;
  }
  return { passed: changedPixels === 0, grade: changedPixels === 0 ? 'E' : 'failed',
    width, height, changedPixels, maximumChannelDifference, sumPixelMaximum, firstDifference };
}
