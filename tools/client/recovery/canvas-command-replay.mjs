import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFile, writeFile, mkdir, realpath } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { parse } from 'acorn';
import { chromium } from 'playwright-core';
import { decodeCanvasCommands } from './canvas-commands.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const jsPath = 'reference/52618cae/client.js';
const jsSha256 = 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef';
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const canonical = value => JSON.stringify(value);

export function extractCommandInterpreter(bytes) {
  assert.equal(hash(bytes), jsSha256, 'The command interpreter must come from the frozen original');
  const source = bytes.toString('utf8');
  const tree = parse(source, { ecmaVersion: 'latest' });
  const names = new Set(['Hd', '$b', 'Th', 'aa']);
  const selected = new Map();
  const visit = node => {
    if (!node || typeof node !== 'object') return;
    if (node.type === 'FunctionDeclaration' && names.has(node.id?.name)) {
      assert(!selected.has(node.id.name), `Ambiguous interpreter declaration ${node.id.name}`);
      selected.set(node.id.name, node);
    }
    for (const [key, value] of Object.entries(node)) {
      if (['start', 'end'].includes(key)) continue;
      if (Array.isArray(value)) value.forEach(visit);
      else if (value && typeof value === 'object') visit(value);
    }
  };
  visit(tree);
  assert.equal(selected.size, names.size, 'Incomplete original interpreter dependency closure');
  const functions = [...selected].sort((a, b) => a[1].start - b[1].start).map(([name, node]) => {
    const text = source.slice(node.start, node.end);
    return { name, start: node.start, end: node.end, sha256: hash(text), source: text };
  });
  return {
    schema: 'florr.original-command-interpreter/1', jsPath, jsSha256,
    functions: functions.map(({ source: ignored, ...identity }) => identity),
    source: functions.map(item => item.source).join('\n'),
    limitations: ['Only the original command interpreter and its three text/diagnostic helpers are extracted.',
      'This is a subsystem host, not the original application startup or an alternative renderer.'],
  };
}

function installInterpreter({ source, width, height }) {
  const snapshots = [];
  let frame = -1;
  const surfaces = new Map();
  const byCanvas = new WeakMap();
  const bindings = [];
  const generations = [];
  const history = [];
  let serial = 0;
  const rgba = context => {
    const { canvas } = context;
    if (!canvas.width || !canvas.height) return null;
    return { width: canvas.width, height: canvas.height,
      bytes: context.getImageData(0, 0, canvas.width, canvas.height).data };
  };
  const beforeResize = (canvas, dimension, value) => {
    const entry = byCanvas.get(canvas);
    if (!entry) return;
    const pixels = rgba(entry.context);
    if (pixels) snapshots.push({ id: entry.id, generation: entry.generation, serial: entry.serial, phase: 'before-resize',
      frame, ...pixels });
    history.push({ frame, kind: 'resize', serial: entry.serial, id: entry.id,
      generation: entry.generation, dimension, from: canvas[dimension], to: value });
  };
  for (const Type of [HTMLCanvasElement, globalThis.OffscreenCanvas].filter(Boolean)) {
    for (const key of ['width', 'height']) {
      const descriptor = Object.getOwnPropertyDescriptor(Type.prototype, key);
      if (!descriptor?.set) throw new Error(`Missing canvas dimension descriptor: ${key}`);
      Object.defineProperty(Type.prototype, key, { ...descriptor, set(value) {
        beforeResize(this, key, value);
        const result = descriptor.set.call(this, value);
        const entry = byCanvas.get(this);
        if (entry && !this.width && !this.height && surfaces.delete(entry.serial)) {
          history.push({ frame, kind: 'destroy', serial: entry.serial, id: entry.id,
            generation: entry.generation });
        }
        return result;
      } });
    }
  }
  const x = new Proxy([], { set(target, property, value) {
    const id = Number(property);
    if (Number.isSafeInteger(id) && id >= 0) {
      const previous = bindings[id];
      if (previous) history.push({ frame, kind: 'unbind', id, generation: previous.generation,
        serial: previous.serial });
      if (value) {
        let entry = byCanvas.get(value.canvas);
        if (!entry) {
          const generation = (generations[id] ?? 0) + 1;
          generations[id] = generation;
          entry = { id, generation, serial: serial++, canvas: value.canvas, context: value };
          byCanvas.set(value.canvas, entry);
          history.push({ frame, kind: 'create', id, generation, serial: entry.serial,
            width: value.canvas.width, height: value.canvas.height });
        }
        surfaces.set(entry.serial, entry);
        bindings[id] = entry;
        history.push({ frame, kind: 'bind', id, generation: entry.generation, serial: entry.serial });
      } else {
        bindings[id] = null;
      }
    }
    target[property] = value;
    return true;
  } });
  const rootCanvas = document.getElementById('canvas');
  rootCanvas.width = width;
  rootCanvas.height = height;
  x[0] = rootCanvas.getContext('2d', { alpha: true, willReadFrequently: true });
  const environment = {
    P: new Uint8Array(0), X: new Uint8Array(0), x, ma: [], ta: [], wa: [],
    xg: [], wb: [0, 0], Ia: [0, 0, 0, 0], ac: new TextDecoder('utf8'), rb: 0,
    Ya() { throw new Error('Unexpected original resource callback'); },
    bc() { throw new Error('Unexpected context loss'); },
    cc() { throw new Error('Unexpected context restoration'); },
    uc() { throw new Error('Undeclared asynchronous image resource'); },
  };
  // The function bodies are exact source slices. Only their external bindings are supplied here.
  const factory = new Function('environment', `
    let {P,X,x,ma,ta,wa,xg,wb,Ia,ac,rb,Ya,bc,cc,uc}=environment;
    ${source}
    return bytes => { P=bytes; X=bytes; Hd(0, bytes.length); };
  `);
  const execute = factory(environment);
  const digest = async bytes => Array.from(new Uint8Array(await crypto.subtle.digest(
    'SHA-256', bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength))),
  byte => byte.toString(16).padStart(2, '0')).join('');
  const inspectPixels = async ({ bytes, ...identity }) => {
    let alphaPixels = 0;
    for (let index = 3; index < bytes.length; index += 4) if (bytes[index]) ++alphaPixels;
    return { ...identity, rgbaSha256: await digest(bytes), alphaPixels };
  };
  window.__canvasReplay = {
    async step({ hex, index, retain }) {
      frame = index;
      snapshots.length = 0;
      const historyStart = history.length;
      const primary = x[0];
      primary.setTransform(1, 0, 0, 1, 0, 0);
      primary.clearRect(0, 0, width, height);
      const bytes = Uint8Array.from(hex.match(/../g) ?? [], byte => Number.parseInt(byte, 16));
      execute(bytes);
      const observed = [...snapshots];
      for (const entry of surfaces.values()) {
        const pixels = rgba(entry.context);
        if (pixels) observed.push({ id: entry.id, generation: entry.generation, serial: entry.serial, phase: 'frame',
          frame, ...pixels });
      }
      return {
        frame, commandBytes: bytes.length, surfaces: await Promise.all(observed.map(inspectPixels)),
        lifecycle: history.slice(historyStart),
        png: retain ? rootCanvas.toDataURL('image/png').split(',')[1] : null,
      };
    },
  };
}

export function validateCommandScenarios(scenarios) {
  assert(Array.isArray(scenarios) && scenarios.length > 0, 'Empty canvas replay');
  const keys = new Set();
  for (const scenario of scenarios) {
    assert(typeof scenario.id === 'string' && scenario.id && !keys.has(scenario.id), 'Duplicate/missing scenario');
    keys.add(scenario.id);
    assert(Array.isArray(scenario.frames) && scenario.frames.length > 0, 'Empty frame sequence');
    scenario.frames.forEach((frame, index) => {
      assert.equal(frame.frame, index, 'Missing or reordered canvas frame');
      assert(typeof frame.commandsHex === 'string' && /^(?:[0-9a-f]{2})*$/.test(frame.commandsHex),
        'Invalid command bytes');
      const bytes = Buffer.from(frame.commandsHex, 'hex');
      assert.equal(frame.commandBytes, bytes.length, 'Missing command bytes');
      assert.equal(frame.commandSha256, hash(bytes), 'Changed command bytes');
      decodeCanvasCommands(bytes);
    });
  }
}

export async function replayCommandScenarios({ scenarios, out, repeat = 3, width = 256, height = 256,
  executablePath = process.env.WORLD_BROWSER ||
    '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome' }) {
  validateCommandScenarios(scenarios);
  assert(Number.isSafeInteger(repeat) && repeat >= 1 && repeat <= 3, 'Replay repeat must be 1..3');
  assert([width, height].every(value => Number.isSafeInteger(value) && value >= 16 && value <= 2048),
    'Invalid canvas size');
  const interpreter = extractCommandInterpreter(await readFile(path.join(root, jsPath)));
  const output = out ? path.resolve(out) : null;
  if (output) {
    await mkdir(path.dirname(output), { recursive: true });
    await mkdir(output, { recursive: false });
  }
  const browser = await chromium.launch({ executablePath, headless: true,
    args: ['--disable-gpu', '--use-angle=swiftshader', '--no-proxy-server',
      '--host-resolver-rules=MAP * ~NOTFOUND, EXCLUDE localhost, EXCLUDE 127.0.0.1'] });
  const runs = [];
  const errors = [], undeclared = [];
  try {
    for (let run = 0; run < repeat; ++run) {
      const results = [];
      for (const scenario of scenarios) {
        const context = await browser.newContext({ viewport: { width, height }, deviceScaleFactor: 1,
          locale: 'en-US', timezoneId: 'UTC', serviceWorkers: 'block' });
        try {
          await context.route('**/*', route => {
            if (route.request().url() === 'http://localhost:52619/') {
              return route.fulfill({ status: 200, contentType: 'text/html',
                body: '<!doctype html><html><body style="margin:0"><canvas id="canvas"></canvas></body></html>' });
            }
            undeclared.push(route.request().url());
            return route.abort('blockedbyclient');
          });
          const page = await context.newPage();
          page.on('pageerror', error => errors.push({ scenario: scenario.id, run, error: error.message }));
          await page.goto('http://localhost:52619/');
          await page.evaluate(installInterpreter, { source: interpreter.source, width, height });
          const frames = [];
          for (const frame of scenario.frames) {
            const retain = run === 0 && [0, 1, 2, 4, scenario.frames.length - 1].includes(frame.frame);
            const observed = await page.evaluate(input => window.__canvasReplay.step(input), {
              hex: frame.commandsHex, index: frame.frame, retain: Boolean(output && retain),
            });
            if (observed.png) {
              const file = `${results.length}-${frame.frame}.png`;
              await writeFile(path.join(output, file), Buffer.from(observed.png, 'base64'), { flag: 'wx' });
              observed.png = file;
            } else delete observed.png;
            frames.push(observed);
          }
          results.push({ id: scenario.id, frames });
        } finally {
          await context.close();
        }
      }
      runs.push(results);
    }
    assert.deepEqual(undeclared, [], 'Undeclared image or network resource in native command replay');
    assert.deepEqual(errors, [], 'Original command interpreter raised a browser error');
    const stable = runs.map(run => run.map(scenario => ({
      ...scenario, frames: scenario.frames.map(({ png: ignored, ...frame }) => frame),
    })));
    for (const run of stable.slice(1)) assert.deepEqual(run, stable[0], 'Original RGBA/layer replay is unstable');
    const report = {
      schema: 'florr.native-command-pixel-replay/1', jsSha256, role: 'frozen-js-command-interpreter',
      interpreter: { ...interpreter, source: undefined },
      driverSha256: hash(await readFile(fileURLToPath(import.meta.url))),
      driverDependencies: [{ path: 'tools/client/recovery/canvas-commands.mjs',
        sha256: hash(await readFile(new URL('./canvas-commands.mjs', import.meta.url))) }],
      parser: { version: (await import('acorn')).version,
        sha256: hash(await readFile(fileURLToPath(import.meta.resolve('acorn')))) },
      browserVersion: browser.version(), browserExecutableSha256: hash(await readFile(executablePath)),
      environment: { width, height, dpr: 1, locale: 'en-US', timezone: 'UTC',
        backend: 'headless-chromium-disable-gpu-angle-swiftshader', alpha: true,
        rootSurface: 0, rootClear: 'identity-clearRect-before-each-frame' },
      fixtureSha256: hash(canonical(scenarios)), repeat, stable: true,
      scenarioCount: scenarios.length, comparedFrames: scenarios.reduce((sum, s) => sum + s.frames.length, 0),
      results: runs[0], result: 'command-pixels-calibrated-not-client-accepted',
      gaps: ['Native command generation is an input to this experiment, not restored candidate behavior.',
        'The declared standalone root surface is not a natural world/browser scene.',
        'Original startup, input routing and complete-renderer equivalence are not established.'],
    };
    if (output) await writeFile(path.join(output, 'report.json'), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
    return report;
  } finally {
    await browser.close();
  }
}

async function main() {
  const values = new Map();
  for (let index = 2; index < process.argv.length; index += 2) {
    assert(['--input', '--out', '--repeat'].includes(process.argv[index]), 'Unknown replay option');
    assert(process.argv[index + 1] && !values.has(process.argv[index]), 'Missing/duplicate replay option');
    values.set(process.argv[index], process.argv[index + 1]);
  }
  assert(values.get('--input') && values.get('--out'), 'Usage: --input <world-observation.json> --out <new-dir> [--repeat 3]');
  const input = JSON.parse(await readFile(values.get('--input'), 'utf8'));
  assert.equal(input.caseId, 'web-arrival');
  assert.equal(input.jsSha256, jsSha256);
  const scenarios = input.observations.map(item => ({
    id: `${item.arriving}/${item.value}/${item.scheduleName}`, frames: item.frames,
  }));
  const report = await replayCommandScenarios({ scenarios, out: values.get('--out'),
    repeat: Number(values.get('--repeat') ?? 3) });
  console.log(JSON.stringify({ result: report.result, scenarios: report.scenarioCount,
    comparedFrames: report.comparedFrames, repeat: report.repeat, stable: report.stable }));
}

if (process.argv[1] && await realpath(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main().catch(error => { console.error(error.stack); process.exitCode = 1; });
}
