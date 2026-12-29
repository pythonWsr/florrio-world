import assert from 'node:assert/strict';
import test from 'node:test';
import { createHomeCanvasRuntime } from '../../client/host/home_canvas_runtime.mjs';

class Commands {
  bytes = [];
  opcodes = [];
  word = new Uint32Array(1);
  scalar = new Float32Array(this.word.buffer);

  command(opcode, format, ...fields) {
    this.bytes.push(opcode);
    this.opcodes.push(opcode);
    let index = 0;
    for (const kind of format) {
      const value = fields[index++];
      if (kind === 'b') this.bytes.push(value);
      else if (kind === 'u') this.unsigned(value);
      else if (kind === 'f') {
        this.scalar[0] = value;
        this.unsigned(this.word[0]);
      } else if (kind === 't') {
        this.bytes.push(...new TextEncoder().encode(value), 0);
      } else {
        this.unsigned(value.length);
        this.bytes.push(...value);
      }
    }
    assert.equal(index, fields.length);
    return this;
  }

  unsigned(value) {
    this.bytes.push(value & 255, (value >>> 8) & 255,
      (value >>> 16) & 255, (value >>> 24) & 255);
  }

  view() {
    return Uint8Array.from(this.bytes);
  }
}

function fixture(options = {}) {
  const events = [];
  const elements = new Map();
  const allocated = [];
  const imageObjects = [];
  const pathObjects = [];
  const blobs = [];
  const revoked = [];
  const methods = [
    'save', 'restore', 'setTransform', 'fill', 'stroke', 'clip', 'beginPath',
    'closePath', 'rect', 'clearRect', 'fillRect', 'strokeRect', 'moveTo', 'lineTo',
    'quadraticCurveTo', 'bezierCurveTo', 'roundRect', 'arc', 'ellipse',
    'drawImage', 'fillText', 'strokeText', 'setLineDash',
  ];
  if (options.layers !== false) methods.push('beginLayer', 'endLayer');
  const makeCanvas = name => {
    const canvas = { width: 160, height: 90, name };
    const target = { canvas };
    for (const method of methods) {
      target[method] = (...args) => events.push([name, method, ...args]);
    }
    for (const method of ['createLinearGradient', 'createRadialGradient', 'createConicGradient']) {
      target[method] = (...args) => {
        const gradient = {
          method,
          args,
          addColorStop(...stop) { events.push([name, 'addColorStop', gradient, ...stop]); },
        };
        events.push([name, method, gradient, ...args]);
        return gradient;
      };
    }
    const context = new Proxy(target, {
      set(object, key, value) {
        events.push([name, key, value]);
        object[key] = value;
        return true;
      },
    });
    canvas.getContext = (kind, settings) => {
      events.push([name, 'getContext', kind, settings]);
      return context;
    };
    canvas.context = context;
    elements.set(name, canvas);
    return canvas;
  };
  const canvas = makeCanvas('root');
  const browserOptions = {
    canvas: options.root === false ? undefined : canvas,
    document: {
      getElementById: id => elements.get(id),
      createElement: type => {
        assert.equal(type, 'canvas');
        return makeCanvas(`document-${allocated.length}`);
      },
    },
    createCanvas(settings) {
      const value = makeCanvas(`surface-${allocated.length}`);
      allocated.push({ canvas: value, settings });
      return value;
    },
    createPath() {
      const path = {};
      const index = pathObjects.length;
      for (const method of ['moveTo', 'lineTo', 'rect', 'arc', 'ellipse',
        'quadraticCurveTo', 'bezierCurveTo', 'closePath']) {
        path[method] = (...args) => events.push([`path-${index}`, method, ...args]);
      }
      pathObjects.push(path);
      return path;
    },
    loadImage() {
      const image = { src: '', width: 23, height: 17 };
      imageObjects.push(image);
      return image;
    },
    url: {
      createObjectURL(blob) {
        blobs.push(blob);
        return `blob:test-${blobs.length}`;
      },
      revokeObjectURL: value => revoked.push(value),
    },
    logger: { error: message => events.push(['error', message]) },
    ...options.runtime,
  };
  const runtime = createHomeCanvasRuntime(browserOptions);
  events.length = 0;
  return { runtime, canvas, events, elements, allocated, imageObjects, pathObjects, blobs, revoked, makeCanvas };
}

test('packed drawing and text commands call Canvas APIs in order', () => {
  const { runtime, canvas, events } = fixture();
  const commands = new Commands()
    .command(2, 'ub', 0, 1)
    .command(3, 'u', 0)
    .command(4, 'u', 0)
    .command(5, 'u', 0)
    .command(6, 'uffffff', 0, 1, 2, 3, 4, 5, 6)
    .command(7, 'uuu', 0, 321, 123)
    .command(8, 'u', 0)
    .command(9, 'u', 0)
    .command(12, 'u', 0)
    .command(14, 'u', 0)
    .command(15, 'u', 0)
    .command(16, 'uffff', 0, 1, 2, 3, 4)
    .command(17, 'u', 0)
    .command(18, 'uffff', 0, 5, 6, 7, 8)
    .command(19, 'uffff', 0, 9, 10, 11, 12)
    .command(20, 'uffff', 0, 13, 14, 15, 16)
    .command(21, 'ubbb', 0, 11, 22, 33)
    .command(22, 'ubbb', 0, 44, 55, 66)
    .command(25, 'uf', 0, 0.5)
    .command(26, 'uff', 0, 1, 2)
    .command(27, 'uff', 0, 3, 4)
    .command(28, 'uffff', 0, 1, 2, 3, 4)
    .command(29, 'uffffff', 0, 1, 2, 3, 4, 5, 6)
    .command(30, 'uffffffff', 0, 10, 20, 30, 40, 1, 2, 3, 4)
    .command(31, 'ufffffb', 0, 1, 2, 3, 4, 5, 1)
    .command(32, 'ufffffffb', 0, 1, 2, 3, 4, 5, 6, 7, 0)
    .command(33, 'uf', 0, 2.5)
    .command(40, 'ufft', 0, 7, 8, 'Home \u9996\u9875')
    .command(41, 'ufft', 0, -1, -2, '')
    .command(42, 'uf', 0, 17.123456)
    .command(43, 'ub', 0, 1)
    .command(44, 'ub', 0, 1)
    .command(45, 'ub', 0, 2)
    .command(46, 'uf', 0, 10)
    .command(47, 'uff', 0, 3, 5)
    .command(48, 'u', 0)
    .command(49, 'uf', 0, 2)
    .command(50, 'ub', 0, 16)
    .command(52, 'ub', 0, 0);
  assert.equal(runtime.consume(commands.view()), commands.bytes.length);
  assert.equal(canvas.width, 321);
  assert.equal(canvas.height, 123);
  const expected = [
    ['direction', 'ltr'], ['save'], ['restore'], ['setTransform', 1, 0, 0, 1, 0, 0],
    ['setTransform', 1, 2, 3, 4, 5, 6], ['fill'], ['stroke'], ['clip'],
    ['beginPath'], ['closePath'], ['rect', 1, 2, 3, 4],
    ['clearRect', 0, 0, 321, 123], ['clearRect', 5, 6, 7, 8],
    ['fillRect', 9, 10, 11, 12], ['strokeRect', 13, 14, 15, 16],
    ['fillStyle', '#0B1621'], ['strokeStyle', '#2C3742'],
    ['globalAlpha', 0.5], ['moveTo', 1, 2], ['lineTo', 3, 4],
    ['quadraticCurveTo', 1, 2, 3, 4], ['bezierCurveTo', 1, 2, 3, 4, 5, 6],
    ['roundRect', 10, 20, 30, 40, [1, 2, 3, 4]], ['arc', 1, 2, 3, 4, 5, true],
    ['ellipse', 1, 2, 3, 4, 5, 6, 7, false], ['lineWidth', 2.5],
    ['fillText', 'Home \u9996\u9875', 7, 8], ['strokeText', '', -1, -2],
    ['font', `700 ${((2048 * Math.fround(17.123456)) | 0) / 2048}px Game, Microsoft YaHei, sans-serif`],
    ['textAlign', 'center'], ['lineCap', 'round'], ['lineJoin', 'bevel'],
    ['miterLimit', 10], ['setLineDash', [3, 5]], ['setLineDash', []],
    ['lineDashOffset', 2], ['globalCompositeOperation', 'soft-light'],
    ['imageSmoothingEnabled', false],
  ];
  assert.deepEqual(events, expected.map(event => ['root', ...event]));
  runtime.dispose();
});

test('surface, path, gradient and image handles are independent native resources', async () => {
  const state = fixture();
  const { runtime, events, allocated, imageObjects, pathObjects, makeCanvas } = state;
  const element = makeCanvas('bound');
  events.length = 0;
  const commands = new Commands()
    .command(0, 'uuub', 1, 64, 32, 7)
    .command(53, 'utb', 2, 'bound', 0)
    .command(56, 'uuffff', 1, 0, 1, 2, 3, 4)
    .command(57, 'uuffffff', 2, 0, 1, 2, 3, 4, 5, 6)
    .command(58, 'uufff', 3, 0, 1, 2, 3)
    .command(59, 'ufbbbb', 1, 0.5, 10, 20, 30, 128)
    .command(23, 'uu', 0, 1)
    .command(24, 'uu', 0, 2)
    .command(61, 'u', 0)
    .command(61, 'u', 1)
    .command(63, 'uff', 0, 1, 2)
    .command(64, 'uff', 0, 3, 4)
    .command(65, 'uffff', 0, 1, 2, 3, 4)
    .command(66, 'ufffffb', 0, 1, 2, 3, 4, 5, 0)
    .command(67, 'ufffffffb', 0, 1, 2, 3, 4, 5, 6, 7, 1)
    .command(68, 'uffff', 0, 1, 2, 3, 4)
    .command(69, 'uffffff', 0, 1, 2, 3, 4, 5, 6)
    .command(70, 'u', 0)
    .command(10, 'uub', 0, 0, 0)
    .command(10, 'uub', 0, 1, 1)
    .command(11, 'uu', 0, 0)
    .command(34, 'uuff', 0, 1, 1, 2)
    .command(35, 'uuffff', 0, 1, 1, 2, 3, 4)
    .command(36, 'uuffffffff', 0, 1, 1, 2, 3, 4, 5, 6, 7, 8)
    .command(71, 'utp', 1, 'remote.png', new Uint8Array())
    .command(37, 'uuff', 0, 1, 1, 2)
    .command(38, 'uuffff', 0, 1, 1, 2, 3, 4)
    .command(39, 'uuffffffff', 0, 1, 1, 2, 3, 4, 5, 6, 7, 8)
    .command(60, 'u', 1)
    .command(60, 'u', 2)
    .command(60, 'u', 3)
    .command(62, 'u', 0);
  runtime.consume(commands.view());
  assert.equal(runtime.surface(1), allocated[0].canvas);
  assert.equal(runtime.surface(2), element);
  assert.deepEqual(allocated[0].settings, { width: 64, height: 32, offscreen: true });
  assert.deepEqual(events[0], ['surface-0', 'getContext', '2d', {
    storage: 'discardable', alpha: true, willReadFrequently: false,
  }]);
  assert.deepEqual(events[1], ['bound', 'getContext', '2d', {
    alpha: false, willReadFrequently: false,
  }]);
  assert.equal(element.oncontextlost, undefined);
  const gradients = events.filter(event => event[1].startsWith('create')).map(event => event[2]);
  assert.deepEqual(gradients.map(gradient => [gradient.method, gradient.args]), [
    ['createLinearGradient', [1, 2, 3, 4]],
    ['createRadialGradient', [1, 2, 3, 4, 5, 6]],
    ['createConicGradient', [1, 2, 3]],
  ]);
  assert(events.some(event => event[1] === 'addColorStop' &&
    event[2] === gradients[0] && event[3] === 0.5 &&
    event[4] === `rgba(10,20,30,${128 / 255})`));
  assert(events.some(event => event[1] === 'fillStyle' && event[2] === gradients[0]));
  assert(events.some(event => event[1] === 'strokeStyle' && event[2] === gradients[1]));
  assert.deepEqual(events.filter(event => event[0] === 'path-0'), [
    ['path-0', 'moveTo', 1, 2], ['path-0', 'lineTo', 3, 4],
    ['path-0', 'rect', 1, 2, 3, 4], ['path-0', 'arc', 1, 2, 3, 4, 5, false],
    ['path-0', 'ellipse', 1, 2, 3, 4, 5, 6, 7, true],
    ['path-0', 'quadraticCurveTo', 1, 2, 3, 4],
    ['path-0', 'bezierCurveTo', 1, 2, 3, 4, 5, 6], ['path-0', 'closePath'],
  ]);
  assert(events.some(event => event[1] === 'fill' && event[2] === pathObjects[0] && event[3] === 'evenodd'));
  assert(events.some(event => event[1] === 'fill' && event[2] === pathObjects[1] && event[3] === 'nonzero'));
  assert(events.some(event => event[1] === 'stroke' && event[2] === pathObjects[0]));
  const draws = events.filter(event => event[1] === 'drawImage');
  assert.deepEqual(draws.map(event => [event[2], event.slice(3)]), [
    [allocated[0].canvas, [1, 2]], [allocated[0].canvas, [1, 2, 3, 4]],
    [allocated[0].canvas, [1, 2, 3, 4, 5, 6, 7, 8]],
    [imageObjects[0], [1, 2]], [imageObjects[0], [1, 2, 3, 4]],
    [imageObjects[0], [1, 2, 3, 4, 5, 6, 7, 8]],
  ]);
  imageObjects[0].onload();
  await runtime.idle();
  runtime.consume(new Commands().command(72, 'u', 1).command(63, 'uff', 1, 4, 5)
    .command(62, 'u', 1).command(1, 'u', 1).command(1, 'u', 2).view());
  assert.equal(allocated[0].canvas.width, 0);
  assert.equal(element.height, 0);
  assert.equal(runtime.surface(1), undefined);
  runtime.dispose();
});

test('surface storage flags and guarded context callbacks preserve release order', () => {
  const callbacks = [];
  const state = fixture({ root: false, runtime: {
    flushPending: () => callbacks.push('flush'),
    onContextLost: id => callbacks.push(['lost', id]),
    onContextRestored: id => callbacks.push(['restored', id]),
  } });
  const commands = new Commands();
  for (let id = 1; id <= 8; id++) commands.command(0, 'uuub', id, 10 + id, 20 + id, id - 1);
  state.runtime.consume(commands.view());
  for (let index = 0; index < 8; index++) {
    const { canvas, settings } = state.allocated[index];
    assert.equal(settings.offscreen, Boolean(index & 4));
    assert.equal(canvas.width, 11 + index);
    assert.equal(canvas.height, 21 + index);
    assert.deepEqual(state.events[index][3], {
      storage: index & 1 ? 'discardable' : 'persistent',
      alpha: Boolean(index & 2), willReadFrequently: false,
    });
  }
  const original = state.runtime.surface(1);
  const staleLost = original.oncontextlost;
  original.oncontextlost();
  original.oncontextrestored();
  state.runtime.consume(new Commands().command(1, 'u', 1).command(0, 'uuub', 1, 5, 6, 0).view());
  assert.equal(original.width, 0);
  assert.equal(original.height, 0);
  assert.equal(original.oncontextlost, null);
  assert.equal(original.oncontextrestored, null);
  staleLost();
  state.runtime.surface(1).oncontextlost();
  assert.deepEqual(callbacks, [
    'flush', ['lost', 1], 'flush', ['restored', 1], 'flush', 'flush', ['lost', 1],
  ]);
  state.runtime.dispose();
});

test('all composite, alignment and boolean values reach native properties', () => {
  const { runtime, events } = fixture();
  const commands = new Commands();
  for (let value = 0; value < 17; value++) commands.command(50, 'ub', 0, value);
  for (let value = 0; value < 3; value++) {
    commands.command(43, 'ub', 0, value).command(44, 'ub', 0, value).command(45, 'ub', 0, value);
  }
  commands.command(2, 'ub', 0, 0).command(52, 'ub', 0, 1);
  runtime.consume(commands.view());
  assert.deepEqual(events.slice(0, 17).map(event => event[2]), [
    'source-over', 'source-in', 'source-atop', 'destination-over', 'destination-in',
    'destination-out', 'screen', 'copy', 'difference', 'lighter', 'multiply',
    'saturation', 'hue', 'overlay', 'darken', 'hard-light', 'soft-light',
  ]);
  assert.deepEqual(events.slice(17, 26).map(event => event[2]), [
    'left', 'butt', 'miter', 'center', 'round', 'round', 'right', 'square', 'bevel',
  ]);
  assert.deepEqual(events.slice(-2), [['root', 'direction', 'rtl'], ['root', 'imageSmoothingEnabled', true]]);
  runtime.dispose();
});

test('legacy byte semantics preserve bit flags and unknown enum fallbacks', () => {
  const { runtime, events, pathObjects } = fixture();
  runtime.consume(new Commands()
    .command(2, 'ub', 0, 2)
    .command(52, 'ub', 0, 2)
    .command(43, 'ub', 0, 3)
    .command(44, 'ub', 0, 3)
    .command(45, 'ub', 0, 3)
    .command(50, 'ub', 0, 17)
    .command(61, 'u', 1)
    .command(10, 'uub', 0, 1, 2)
    .command(10, 'uub', 0, 1, 3)
    .command(31, 'ufffffb', 0, 1, 2, 3, 4, 5, 2)
    .command(61, 'u', 2)
    .command(66, 'ufffffb', 2, 1, 2, 3, 4, 5, 2)
    .command(67, 'ufffffffb', 2, 1, 2, 3, 4, 5, 6, 7, 2)
    .command(56, 'uuffff', 1, 0, 0, 0, 1, 1)
    .command(59, 'ufbbbb', 1, 0.5, 10, 20, 30, 255)
    .view());
  assert.deepEqual(events, [
    ['root', 'direction', 'ltr'],
    ['root', 'imageSmoothingEnabled', true],
    ['root', 'textAlign', 'left'],
    ['root', 'fill', pathObjects[0], 'evenodd'],
    ['root', 'fill', pathObjects[0], 'nonzero'],
    ['root', 'arc', 1, 2, 3, 4, 5, false],
    ['path-1', 'arc', 1, 2, 3, 4, 5, false],
    ['path-1', 'ellipse', 1, 2, 3, 4, 5, 6, 7, false],
    ['root', 'createLinearGradient', events[8]?.[2], 0, 0, 1, 1],
    ['root', 'addColorStop', events[8]?.[2], 0.5, '#0A141E'],
  ]);
  assert.equal(events.some(event => event[1] === 'lineCap'), false);
  assert.equal(events.some(event => event[1] === 'lineJoin'), false);
  assert.equal(events.some(event => event[1] === 'globalCompositeOperation'), false);
  runtime.dispose();
});

test('unaligned Uint8Array subviews and ArrayBuffers decode without runtime memory access', () => {
  const { runtime, events } = fixture();
  const commands = new Commands().command(19, 'uffff', 0, 0.25, -1.5, 3, 4)
    .command(40, 'ufft', 0, 1, 2, '\ufeff\u00e9\u4e2d\u6587');
  const encoded = commands.view();
  const storage = new Uint8Array(encoded.length + 9).fill(255);
  storage.set(encoded, 3);
  const original = storage.slice();
  const subview = storage.subarray(3, 3 + encoded.length);
  assert.equal(runtime.consume(subview), encoded.length);
  assert.equal(runtime.consume(encoded.buffer), encoded.length);
  assert.deepEqual(storage, original);
  assert.deepEqual(events, [
    ['root', 'fillRect', 0.25, -1.5, 3, 4], ['root', 'fillText', '\u00e9\u4e2d\u6587', 1, 2],
    ['root', 'fillRect', 0.25, -1.5, 3, 4], ['root', 'fillText', '\u00e9\u4e2d\u6587', 1, 2],
  ]);
  runtime.dispose();
});

test('native Canvas receives nonfinite scalars without adapter normalization', () => {
  const { runtime, events } = fixture({ runtime: { fontFamily: 'Test Font' } });
  runtime.consume(new Commands().command(6, 'uffffff', 0, NaN, Infinity, -Infinity, 1, 2, 3)
    .command(25, 'uf', 0, NaN).command(42, 'uf', 0, Infinity).view());
  assert.deepEqual(events, [
    ['root', 'setTransform', NaN, Infinity, -Infinity, 1, 2, 3],
    ['root', 'globalAlpha', NaN], ['root', 'font', '700 0px Test Font'],
  ]);
  runtime.dispose();
});

test('malformed byte streams are rejected before any drawing or allocation', () => {
  const { runtime, events, allocated, imageObjects, pathObjects } = fixture();
  const prefix = new Commands().command(19, 'uffff', 0, 1, 2, 3, 4).view();
  const rejected = bytes => {
    events.length = 0;
    const combined = Uint8Array.from([...prefix, ...bytes]);
    assert.throws(() => runtime.consume(combined));
    assert.deepEqual(events, []);
    assert.equal(allocated.length, 0);
    assert.equal(imageObjects.length, 0);
    assert.equal(pathObjects.length, 0);
  };
  for (const opcode of [13, 51, 54, 55, 75, 76, 255]) rejected([opcode]);
  for (let length = 1; length < prefix.length; length++) rejected(prefix.subarray(0, length));
  rejected([40, 0, 0, 0, 0, ...new Array(8).fill(0), 65]);
  rejected([40, 0, 0, 0, 0, ...new Array(8).fill(0), 0xc3, 0x28, 0]);
  rejected(new Commands().command(71, 'utp', 1, 'x', Uint8Array.of(1, 2)).view().slice(0, -1));
  rejected(new Commands().command(0, 'uuub', 1, 2, 3, 0).command(61, 'u', 2).command(99, '').view());
  rejected(new Commands().command(0, 'uuub', 1, 2, 3, 0).command(19, 'uffff', 2, 1, 2, 3, 4).view());
  assert.throws(() => runtime.consume(new Uint8Array((1 << 20) + 1)), /capacity/);
  for (const input of [undefined, {}, [], new Int8Array(0), new Uint16Array(0), '']) {
    assert.throws(() => runtime.consume(input), /Uint8Array or ArrayBuffer/);
  }
  runtime.dispose();
});

test('resource transitions and enum boundaries are validated as a whole batch', () => {
  const state = fixture();
  const { runtime, events } = state;
  const invalid = [
    new Commands().command(0, 'uuub', 1, 2, 3, 0).command(0, 'uuub', 1, 2, 3, 0),
    new Commands().command(1, 'u', 1),
    new Commands().command(61, 'u', 1).command(61, 'u', 1),
    new Commands().command(62, 'u', 1),
    new Commands().command(61, 'u', 1).command(62, 'u', 1).command(63, 'uff', 1, 2, 3),
    new Commands().command(56, 'uuffff', 1, 0, 1, 2, 3, 4).command(56, 'uuffff', 1, 0, 1, 2, 3, 4),
    new Commands().command(59, 'ufbbbb', 1, 0, 0, 0, 0, 0),
    new Commands().command(60, 'u', 1),
    new Commands().command(71, 'utp', 1, 'x', []).command(71, 'utp', 1, 'y', []),
    new Commands().command(72, 'u', 1),
    new Commands().command(23, 'uu', 0, 1),
    new Commands().command(24, 'uu', 0, 1),
    new Commands().command(34, 'uuff', 0, 1, 2, 3),
    new Commands().command(37, 'uuff', 0, 1, 2, 3),
    new Commands().command(53, 'utb', 1, 'missing', 0),
  ];
  for (const commands of invalid) {
    assert.throws(() => runtime.consume(commands.view()));
    assert.deepEqual(events, []);
  }
  runtime.consume(new Commands().command(0, 'uuub', 0xffffffff, 2, 3, 0)
    .command(19, 'uffff', 0xffffffff, 1, 2, 3, 4).command(1, 'u', 0xffffffff).view());
  assert.equal(state.allocated.length, 1);
  runtime.dispose();
});

test('image completion preserves shared final-image identity within each batch', async () => {
  const callbacks = [];
  const state = fixture({ runtime: {
    flushPending: () => callbacks.push('flush'),
    onImageLoaded: (...args) => callbacks.push(['loaded', ...args]),
  } });
  state.runtime.consume(new Commands().command(71, 'utp', 1, 'first.png', [])
    .command(71, 'utp', 2, 'last.png', []).view());
  state.imageObjects[0].onload();
  state.imageObjects[1].width = 101;
  state.imageObjects[1].height = 202;
  state.imageObjects[1].onload();
  await state.runtime.idle();
  assert.deepEqual(callbacks, ['flush', 'flush', ['loaded', 2, 101, 202]]);
  state.runtime.consume(new Commands().command(71, 'utp', 3, 'separate-a.png', []).view());
  state.runtime.consume(new Commands().command(71, 'utp', 4, 'separate-b.png', []).view());
  state.imageObjects[2].onload();
  state.imageObjects[3].onload();
  await state.runtime.idle();
  assert.deepEqual(callbacks.slice(3), [
    'flush', ['loaded', 3, 23, 17], 'flush', ['loaded', 4, 23, 17],
  ]);
  state.runtime.dispose();
});

test('image guards run after pending commands and reject released or reused identities', async () => {
  const callbacks = [];
  let flushAction = () => {};
  const state = fixture({ runtime: {
    flushPending() { callbacks.push('flush'); flushAction(); },
    onImageLoaded: (...args) => callbacks.push(['loaded', ...args]),
  } });
  const { runtime, imageObjects } = state;
  runtime.consume(new Commands().command(71, 'utp', 1, 'old.png', []).view());
  const stale = imageObjects[0].onload;
  runtime.consume(new Commands().command(72, 'u', 1).command(71, 'utp', 1, 'new.png', []).view());
  assert.equal(imageObjects[0].onload, null);
  stale();
  flushAction = () => runtime.consume(new Commands().command(72, 'u', 1).view());
  imageObjects[1].onload();
  await runtime.idle();
  assert.deepEqual(callbacks, ['flush', 'flush']);
  flushAction = () => {};
  runtime.consume(new Commands().command(71, 'utp', 2, 'kept.png', [])
    .command(71, 'utp', 3, 'released-last.png', []).command(72, 'u', 3).view());
  imageObjects[2].onload();
  await runtime.idle();
  assert.deepEqual(callbacks, ['flush', 'flush', 'flush']);
  runtime.dispose();
});

test('embedded images use copied Blob bytes, exact MIME choice and explicit URL cleanup', async () => {
  const errors = [];
  const state = fixture({ runtime: { onImageError: (...args) => errors.push(args) } });
  const { runtime, imageObjects, blobs, revoked, events } = state;
  const commands = new Commands()
    .command(71, 'utp', 1, 'static/icon.svg', Uint8Array.of(60, 0, 62, 255))
    .command(71, 'utp', 2, 'static/icon.bin', Uint8Array.of(0, 60, 255))
    .command(71, 'utp', 3, 'static/empty', [])
    .command(71, 'utp', 4, 'external.png', Uint8Array.of(60, 1, 2))
    .command(71, 'utp', 5, 'blob:external', [])
    .command(19, 'uffff', 0, 1, 2, 3, 4);
  const bytes = commands.view();
  runtime.consume(bytes);
  bytes.fill(0);
  assert.deepEqual(blobs.map(blob => blob.type), [
    'image/svg+xml', 'application/octet-binary', 'application/octet-binary',
  ]);
  assert.deepEqual(new Uint8Array(await blobs[0].arrayBuffer()), Uint8Array.of(60, 0, 62, 255));
  assert.deepEqual(new Uint8Array(await blobs[1].arrayBuffer()), Uint8Array.of(0, 60, 255));
  assert.equal(blobs[2].size, 0);
  assert.deepEqual(imageObjects.map(image => image.src), [
    'blob:test-1', 'blob:test-2', 'blob:test-3', 'external.png', 'blob:external',
  ]);
  assert.deepEqual(events, [['root', 'fillRect', 1, 2, 3, 4]]);
  const failure = new Error('decode failed');
  imageObjects[3].onerror(failure);
  assert.deepEqual(events.slice(-1), [['error', 'Failed to load image external.png']]);
  assert.deepEqual(errors, [[4, failure]]);
  const releases = new Commands();
  for (let id = 1; id <= 5; id++) releases.command(72, 'u', id);
  runtime.consume(releases.view());
  await runtime.idle();
  assert.deepEqual(revoked, ['blob:test-1', 'blob:test-2', 'blob:test-3', 'blob:external']);
  for (const image of imageObjects) {
    assert.equal(image.onload, null);
    assert.equal(image.onerror, null);
  }
  runtime.dispose();
});

test('idle waits for readiness and reset releases pending resources while preserving root binding', async () => {
  const state = fixture();
  const { runtime, canvas, imageObjects, allocated } = state;
  runtime.consume(new Commands().command(0, 'uuub', 1, 20, 30, 0)
    .command(61, 'u', 1).command(56, 'uuffff', 1, 0, 0, 0, 1, 1)
    .command(71, 'utp', 1, 'pending.png', []).view());
  let completed = false;
  const waiting = runtime.idle().then(() => { completed = true; });
  await Promise.resolve();
  assert.equal(completed, false);
  runtime.reset();
  await waiting;
  assert.equal(completed, true);
  assert.equal(allocated[0].canvas.width, 0);
  assert.equal(imageObjects[0].onload, null);
  assert.equal(runtime.surface(0), canvas);
  assert.equal(canvas.width, 160);
  assert.equal(canvas.height, 90);
  runtime.consume(new Commands().command(0, 'uuub', 1, 20, 30, 0)
    .command(61, 'u', 1).command(56, 'uuffff', 1, 0, 0, 0, 1, 1)
    .command(71, 'utp', 1, 'again.png', []).view());
  runtime.dispose();
  runtime.dispose();
  await runtime.idle();
  assert.equal(imageObjects[1].onload, null);
  assert.equal(canvas.width, 160);
  assert.throws(() => runtime.consume(new Uint8Array()), /disposed/);
  assert.throws(() => runtime.reset(), /disposed/);
  assert.throws(() => runtime.surface(0), /disposed/);
});

test('native layers are used directly and unsupported implementations fail explicitly', () => {
  const native = fixture();
  native.runtime.consume(new Commands().command(73, 'u', 0).command(74, 'u', 0).view());
  assert.deepEqual(native.events, [['root', 'beginLayer'], ['root', 'endLayer']]);
  native.runtime.dispose();
  const unavailable = fixture({ layers: false });
  assert.throws(() => unavailable.runtime.consume(new Commands().command(73, 'u', 0).view()), /beginLayer is unavailable/);
  assert.throws(() => unavailable.runtime.consume(new Commands().command(74, 'u', 0).view()), /endLayer is unavailable/);
  assert.deepEqual(unavailable.events, []);
  unavailable.runtime.dispose();
});

test('browser dependencies are validated and no context fallback is manufactured', () => {
  for (const key of ['createPath', 'loadImage', 'flushPending', 'onContextLost',
    'onContextRestored', 'onImageLoaded', 'onImageError', 'createCanvas']) {
    assert.throws(() => createHomeCanvasRuntime({ [key]: 1 }), /Invalid canvas/);
  }
  assert.throws(() => createHomeCanvasRuntime({ fontFamily: 1 }), /font family/);
  assert.throws(() => createHomeCanvasRuntime({ canvas: {} }), /canvas element/);
  assert.throws(() => createHomeCanvasRuntime({ canvas: { getContext: () => null } }), /2D context is unavailable/);
  const runtime = createHomeCanvasRuntime();
  assert.equal(runtime.consume(new ArrayBuffer(0)), 0);
  assert.throws(() => runtime.consume(new Commands().command(53, 'utb', 1, 'missing', 0).view()), /bad id missing/);
  runtime.dispose();
});

test('default DOM canvas allocation and element binding need no custom creation factory', () => {
  const calls = [];
  const elements = new Map();
  const create = name => {
    const canvas = { name, width: 0, height: 0 };
    const context = { canvas, fillRect: (...args) => calls.push(['fillRect', name, ...args]) };
    canvas.getContext = (kind, options) => {
      calls.push(['getContext', name, kind, options]);
      return context;
    };
    elements.set(name, canvas);
    return canvas;
  };
  const bound = create('\u9996\u9875');
  let created;
  const runtime = createHomeCanvasRuntime({ document: {
    createElement(type) {
      assert.equal(type, 'canvas');
      created = create('generated');
      return created;
    },
    getElementById: name => elements.get(name),
  } });
  runtime.consume(new Commands().command(0, 'uuub', 1, 400, 300, 0)
    .command(53, 'utb', 2, '\u9996\u9875', 1)
    .command(19, 'uffff', 2, 1, 2, 3, 4).view());
  assert.equal(runtime.surface(1), created);
  assert.equal(runtime.surface(2), bound);
  assert.equal(created.width, 400);
  assert.equal(created.height, 300);
  assert.deepEqual(calls, [
    ['getContext', 'generated', '2d', { storage: 'persistent', alpha: false, willReadFrequently: false }],
    ['getContext', '\u9996\u9875', '2d', { alpha: true, willReadFrequently: false }],
    ['fillRect', '\u9996\u9875', 1, 2, 3, 4],
  ]);
  runtime.dispose();
  assert.equal(created.width, 0);
  assert.equal(bound.height, 0);
});

test('asynchronous callback failures cannot strand idle resource tracking', async () => {
  const state = fixture({ runtime: {
    onImageLoaded() { throw new Error('loaded callback failed'); },
    onImageError() { throw new Error('error callback failed'); },
  } });
  state.runtime.consume(new Commands().command(71, 'utp', 1, 'x.png', []).view());
  assert.throws(() => state.imageObjects[0].onload(), /loaded callback failed/);
  await state.runtime.idle();
  state.runtime.consume(new Commands().command(71, 'utp', 2, 'y.png', []).view());
  assert.throws(() => state.imageObjects[1].onerror(new Error('decode failed')), /error callback failed/);
  await state.runtime.idle();
  state.runtime.dispose();
});

test('image source assignment failures revoke provisional Blob URLs', () => {
  const revoked = [];
  const image = {};
  Object.defineProperty(image, 'src', {
    get() { return ''; },
    set() { throw new Error('source rejected'); },
  });
  const runtime = createHomeCanvasRuntime({
    loadImage: () => image,
    url: {
      createObjectURL: () => 'blob:provisional',
      revokeObjectURL: value => revoked.push(value),
    },
  });
  const bytes = new Commands()
    .command(71, 'utp', 1, 'static/broken.svg', Uint8Array.of(60, 62)).view();
  assert.throws(() => runtime.consume(bytes), /source rejected/);
  assert.deepEqual(revoked, ['blob:provisional']);
  assert.equal(image.onload, null);
  assert.equal(image.onerror, null);
  runtime.dispose();
});
