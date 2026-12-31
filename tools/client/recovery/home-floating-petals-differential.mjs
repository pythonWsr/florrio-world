import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { decodeCanvasCommands } from './canvas-commands.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { openHomeFloatingPetalsOriginal } from './home-floating-petals-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const candidateSources = [
  'tests/client/home-floating-petals-probe-driver.cpp',
  'client/browser/home_floating_petals.cpp', 'client/core/random.cpp',
  'client/render/canvas_commands.cpp',
];
const identity = [1, 0, 0, 1, 0, 0];
const defaults = { width: 1280, height: 720, transform: identity };

function execute(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 128 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function frames(deltas, overrides = {}) {
  let now = 1000;
  return deltas.map(delta => ({ ...defaults, ...overrides, now: now += delta, delta }));
}

export function homeFloatingPetalCases() {
  const cases = [];
  const deltas = [0, 16, 484, 0, 1, 999, 16, 3000, 16, 10000, 16, 100000];
  const seeds = [1, 42, 123456, 2147483646];
  let nextSeed = 735711;
  for (let index = 0; index < 32; ++index) {
    nextSeed = Number(BigInt(nextSeed) * 48271n % 2147483647n);
    seeds.push(nextSeed);
  }
  for (const seed of seeds) {
    cases.push({ name: `default-${seed}`, seed, frames: frames(deltas), drawing: true });
    cases.push({
      name: `basic-inventory-${seed}`, seed, profilePresent: true, drawing: true,
      inventory: Array.from({ length: 10 }, (_, rarity) =>
        ({ type: 1, rarity, count: rarity * 1234567 + 1 })),
      frames: frames(deltas, { transform: [0.75, 0.125, -0.25, 1.25, 12, -18] }),
    });
    cases.push({
      name: `rose-inventory-${seed}`, seed, profilePresent: true, drawing: true,
      inventory: Array.from({ length: 10 }, (_, rarity) =>
        ({ type: 5, rarity, count: rarity * 1234567 + 1 })),
      frames: frames(deltas, { transform: [1.5, -0.25, 0.125, 0.5, -28, 33] }),
    });
    cases.push({
      name: `native-guest-starter-${seed}`, seed, profilePresent: true, drawing: true,
      inventory: [{ type: 1, rarity: 0, count: 5 }, { type: 5, rarity: 0, count: 1 }],
      frames: frames(deltas),
    });
    cases.push({
      name: `mixed-recovered-circles-${seed}`, seed, profilePresent: true, drawing: true,
      inventory: [1, 2, 5, 7, 10, 12].flatMap(type =>
        Array.from({ length: 10 }, (_, rarity) =>
          ({ type, rarity, count: 10000000 + rarity * 1234567 }))),
      frames: frames(deltas, { transform: [0.75, 0.125, -0.25, 1.25, 12, -18] }),
    });
  }
  for (const type of [2, 7, 10, 12]) {
    for (let rarity = 0; rarity < 10; ++rarity) {
      for (const seed of seeds.slice(0, 4)) {
        cases.push({
          name: `circle-${type}-${rarity}-${seed}`, seed,
          profilePresent: true, drawing: true,
          inventory: [{ type, rarity, count: 0xffffffff }],
          frames: frames([1, 499, 1, 9000, 16, 10000, 16, 100000],
            { transform: [1.5, -0.25, 0.125, 0.5, -28, 33] }),
        });
      }
    }
  }
  cases.push({
    name: 'excluded-and-ignored-without-profile', seed: 42, profilePresent: false,
    inventory: [{ type: 2, rarity: 9, count: 0xffffffff }],
    drawing: true, frames: frames(deltas),
  });
  cases.push({
    name: 'excluded-and-type-zero', seed: 42, profilePresent: true,
    inventory: [0, 17, 37, 43, 48, 53, 72, 80, 87, 100, 103, 104, 108, 115, 116, 118]
      .map(type => ({ type, rarity: 9, count: 0xffffffff })),
    drawing: true, frames: frames(deltas),
  });
  for (const seed of seeds.slice(0, 8)) {
    cases.push({
      name: `rounded-counters-${seed}`, seed, profilePresent: true, drawing: true,
      inventory: [16777217, 16777219, 0xfffffffe, 0xffffffff].map((count, rarity) =>
        ({ type: 1, rarity, count })),
      frames: frames([1, 1, 498, 1, 499, 1, 7500, 16, 1500]),
    });
  }
  cases.push({
    name: 'capacity-before-removal', seed: 1, drawing: true,
    frames: [
      ...frames([20001, 50000], { width: 10000000 }),
      { ...defaults, now: 71501, delta: 500, width: -50 },
      { ...defaults, now: 72001, delta: 500 },
    ],
  });
  cases.push({
    name: 'resize-and-profile-replacement', seed: 123456, drawing: true,
    frames: frames([1, 1, 999, 1000, 16, 4000, 100]).map((frame, index) => ({
      ...frame,
      width: [2532, 2532, 1280, 840, 640, 300, 1280][index],
      height: [1170, 1170, 720, 390, 360, 300, 720][index],
      ...(index === 1 ? { inventoryUpdate: {
        profilePresent: true, inventory: [{ type: 1, rarity: 9, count: 0xffffffff }],
      } } : {}),
      ...(index === 4 ? { inventoryUpdate: { profilePresent: false } } : {}),
    })),
  });
  return cases;
}

function inventoryFields(source = {}) {
  return [Number(source.profilePresent ?? false), (source.inventory ?? []).length,
    ...(source.inventory ?? []).flatMap(item => [item.type, item.rarity, item.count])];
}

function candidateInput(cases) {
  return `${cases.length}\n${cases.map(scenario => {
    const inventory = inventoryFields(scenario);
    return [
      [scenario.seed, ...inventory.slice(0, 2), scenario.frames.length,
        ...inventory.slice(2)].join(' '),
      ...scenario.frames.map(frame => [
        frame.now, frame.delta, frame.width, frame.height, ...frame.transform,
        Number(Boolean(frame.inventoryUpdate)),
        ...(frame.inventoryUpdate ? inventoryFields(frame.inventoryUpdate) : []),
      ].join(' ')),
    ].join('\n');
  }).join('\n')}\n`;
}

function thresholdCases() {
  const seeds = [1, 2, 42, 123456, 2147483646];
  let seed = 984353;
  for (let index = 0; index < 64; ++index) {
    seed = Number(BigInt(seed) * 48271n % 2147483647n);
    seeds.push(seed);
  }
  const totals = [
    5, 6, 10, 16777217, 16777219, 0xfffffffe, 0xffffffff,
    4294967300, 253403070405, 5068061408105,
  ];
  return seeds.flatMap(seed => totals.map(total => ({ seed, total })));
}

function candidateFrame(line) {
  const fields = line.trim().split(/\s+/);
  const [timerBits, randomState, count] = fields.slice(0, 3).map(Number);
  const end = 3 + count * 6;
  assert(fields.length === end || fields.length === end + 1);
  const petals = Array.from({ length: count }, (_, index) => ({
    descriptor: Number(fields[3 + index * 6]),
    fields: fields.slice(4 + index * 6, 9 + index * 6).map(Number),
  }));
  const bytes = Buffer.from(fields[end] ?? '', 'hex');
  const commands = decodeCanvasCommands(bytes).map(command => ({
    opcode: command.opcode, operands: command.operands.map(operand => operand.value),
  }));
  return { timerBits, randomState, petals, commands, commandsSha256: sha256(bytes) };
}

export async function probeHomeFloatingPetalsDifferential(options = {}) {
  const original = await openHomeFloatingPetalsOriginal();
  const cases = options.cases ?? homeFloatingPetalCases();
  const thresholds = thresholdCases();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-home-petals-'));
  try {
    let executable = options.executable;
    if (!executable) {
      executable = path.join(temporary, 'candidate');
      execute(process.env.CXX ?? 'c++', [
        '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
        '-fno-fast-math', '-ffp-contract=off', '-Iclient',
        ...candidateSources, '-o', executable,
      ]);
    }
    const input = `${thresholds.length}\n${thresholds.map(item =>
      `${item.seed} ${item.total}`).join('\n')}\n${candidateInput(cases)}`;
    const lines = execute(options.command ?? executable,
      options.command ? [executable] : [], input).trimEnd().split('\n');
    const thresholdObservations = thresholds.map((item, index) => {
      const [bits, state] = lines[index].split(' ');
      const candidate = { bits, randomState: Number(state) };
      const expected = original.threshold(item);
      return { ...item, ...candidate, matches: isDeepStrictEqual(candidate, expected),
        expected };
    });
    const candidate = lines.slice(thresholds.length).map(candidateFrame);
    let position = 0;
    const mismatches = [], observations = [];
    for (const scenario of cases) {
      original.reset(scenario);
      const results = [];
      for (const input of scenario.frames) {
        const expected = original.frame(input);
        const actual = candidate[position++];
        const modelMatches = isDeepStrictEqual(
          [actual.timerBits, actual.randomState, actual.petals],
          [expected.timerBits, expected.randomState, expected.petals]);
        const drawingMatches = scenario.drawing
          ? isDeepStrictEqual(actual.commands, expected.commands) : null;
        const result = { input: expected.input,
          timerBits: actual.timerBits, randomState: actual.randomState,
          petals: actual.petals,
          originalCommandsSha256: expected.commandsSha256,
          candidateCommandsSha256: actual.commandsSha256,
          modelMatches, drawingMatches };
        results.push(result);
        if (!modelMatches || drawingMatches === false)
          mismatches.push({ name: scenario.name, ...result,
            expected, candidate: actual });
      }
      observations.push({
        name: scenario.name, seed: scenario.seed,
        profilePresent: scenario.profilePresent ?? false,
        inventory: scenario.inventory ?? [],
        drawingCompared: scenario.drawing, frames: results,
      });
    }
    assert.equal(position, candidate.length);
    return {
      schema: 'client.home-floating-petals-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA,
      transformation: original.transformation,
      originalDriverSha256: sha256(await fs.readFile(path.join(
        root, 'tools/client/recovery/home-floating-petals-probe.mjs'))),
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(candidateSources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      definitions: original.definitions,
      thresholdObservations, observations, mismatches,
      result: mismatches.length || thresholdObservations.some(item => !item.matches)
        ? 'mismatched' : 'bounded-differential-passed',
      limitations: [
        'Original function slice and candidate execute outside natural homepage startup.',
        'Only homepage circle paths for types 1, 2, 5, 7, 10 and 12 have candidate drawing implementations.',
        'Other constructors and renderers remain unresolved; original type6 construction changed the shared random engine in the retained failed v1 experiment.',
        'The test factory rejects unrecovered descriptors instead of substituting a renderer.',
        'No complete homepage, browser pixel, account authorization or server acceptance is established.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] &&
    path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const result = await probeHomeFloatingPetalsDifferential();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(JSON.stringify({
    output, scenarios: result.observations.length,
    frames: result.observations.reduce((sum, item) => sum + item.frames.length, 0),
    thresholds: result.thresholdObservations.length,
    thresholdMismatches: result.thresholdObservations.filter(item => !item.matches).length,
    mismatches: result.mismatches.length,
    firstMismatch: result.mismatches[0],
  }));
  if (result.result === 'mismatched') process.exitCode = 1;
}
