const commandFormats = new Map([
  [0, 'uuub'], [1, 'u'], [2, 'ub'], [3, 'u'], [4, 'u'], [5, 'u'],
  [6, `u${'f'.repeat(6)}`], [7, 'uuu'], [8, 'u'], [9, 'u'],
  [10, 'uub'], [11, 'uu'], [12, 'u'], [14, 'u'], [15, 'u'],
  [16, 'uffff'], [17, 'u'], [18, 'uffff'], [19, 'uffff'], [20, 'uffff'],
  [21, 'ubbb'], [22, 'ubbb'], [23, 'uu'], [24, 'uu'], [25, 'uf'],
  [26, 'uff'], [27, 'uff'], [28, 'uffff'], [29, `u${'f'.repeat(6)}`],
  [30, `u${'f'.repeat(8)}`], [31, 'ufffffb'], [32, `u${'f'.repeat(7)}b`],
  [33, 'uf'], [34, 'uuff'], [35, 'uuffff'], [36, `uu${'f'.repeat(8)}`],
  [37, 'uuff'], [38, 'uuffff'], [39, `uu${'f'.repeat(8)}`],
  [40, 'ufft'], [41, 'ufft'], [42, 'uf'], [43, 'ub'], [44, 'ub'],
  [45, 'ub'], [46, 'uf'], [47, 'uff'], [48, 'u'], [49, 'uf'],
  [50, 'ub'], [52, 'ub'], [53, 'utb'], [56, 'uuffff'],
  [57, `uu${'f'.repeat(6)}`], [58, 'uufff'], [59, 'ufbbbb'],
  [60, 'u'], [61, 'u'], [62, 'u'], [63, 'uff'], [64, 'uff'],
  [65, 'uffff'], [66, 'ufffffb'], [67, `u${'f'.repeat(7)}b`],
  [68, 'uffff'], [69, `u${'f'.repeat(6)}`], [70, 'u'], [71, 'utp'],
  [72, 'u'], [73, 'u'], [74, 'u'],
]);

const textAlignments = ['left', 'center', 'right'];
const lineCaps = ['butt', 'round', 'square'];
const lineJoins = ['miter', 'round', 'bevel'];
const compositeOperations = [
  'source-over', 'source-in', 'source-atop', 'destination-over',
  'destination-in', 'destination-out', 'screen', 'copy', 'difference',
  'lighter', 'multiply', 'saturation', 'hue', 'overlay', 'darken',
  'hard-light', 'soft-light',
];
const fillRules = ['evenodd', 'nonzero'];
const commandCapacity = 1 << 20;
const utf8 = new TextDecoder('utf-8', { fatal: true });

class CommandReader {
  constructor(bytes) {
    this.bytes = bytes;
    this.position = 0;
    this.word = new Uint32Array(1);
    this.scalar = new Float32Array(this.word.buffer);
  }

  require(length) {
    if (length > this.bytes.length - this.position) {
      throw new RangeError(`Truncated canvas command at byte ${this.position}`);
    }
  }

  byte() {
    this.require(1);
    return this.bytes[this.position++];
  }

  unsigned() {
    this.require(4);
    const index = this.position;
    this.position += 4;
    return (this.bytes[index] | (this.bytes[index + 1] << 8) |
      (this.bytes[index + 2] << 16) | (this.bytes[index + 3] << 24)) >>> 0;
  }

  float() {
    this.word[0] = this.unsigned();
    return this.scalar[0];
  }

  text() {
    const end = this.bytes.indexOf(0, this.position);
    if (end === -1) {
      throw new RangeError(`Unterminated canvas string at byte ${this.position}`);
    }
    const text = utf8.decode(this.bytes.subarray(this.position, end));
    this.position = end + 1;
    return text;
  }

  payload() {
    const length = this.unsigned();
    this.require(length);
    const payload = this.bytes.subarray(this.position, this.position + length);
    this.position += length;
    return payload;
  }
}

class BatchImageState {
  latestImage;
}

function decodeCommands(input) {
  const bytes = input instanceof Uint8Array ? input :
    input instanceof ArrayBuffer ? new Uint8Array(input) : undefined;
  if (!bytes) throw new TypeError('Canvas commands must be Uint8Array or ArrayBuffer');
  if (bytes.length > commandCapacity) throw new RangeError('Canvas command capacity exceeded');
  const reader = new CommandReader(bytes);
  const commands = [];
  while (reader.position < bytes.length) {
    const start = reader.position;
    const opcode = reader.byte();
    const format = commandFormats.get(opcode);
    if (!format) throw new RangeError(`Unsupported canvas opcode ${opcode} at byte ${start}`);
    const command = [opcode];
    for (const field of format) {
      if (field === 'u') command.push(reader.unsigned());
      else if (field === 'f') command.push(reader.float());
      else if (field === 'b') command.push(reader.byte());
      else if (field === 't') command.push(reader.text());
      else command.push(reader.payload());
    }
    commands.push(command);
  }
  return { commands, byteLength: bytes.length };
}

function requireHandle(handles, id, kind) {
  if (!handles.has(id)) throw new RangeError(`Unknown canvas ${kind} handle ${id}`);
}

function addHandle(handles, id, kind) {
  if (handles.has(id)) throw new RangeError(`Duplicate canvas ${kind} handle ${id}`);
  handles.add(id);
}

function removeHandle(handles, id, kind) {
  requireHandle(handles, id, kind);
  handles.delete(id);
}

function hexColor(red, green, blue) {
  return `#${[red, green, blue].map(value =>
    value.toString(16).padStart(2, '0').toUpperCase()).join('')}`;
}

/**
 * Consume the packed, little-endian CanvasCommands format, not runtime memory.
 * loadImage creates an unloaded Image-like object; this adapter owns its handlers
 * and src. createCanvas receives { width, height, offscreen }. surface returns
 * the canvas associated with an opaque surface handle.
 */
export function createHomeCanvasRuntime({
  canvas,
  document = globalThis.document,
  createCanvas,
  createPath = () => new globalThis.Path2D(),
  loadImage = () => new globalThis.Image(),
  fontFamily = 'Game, Microsoft YaHei, sans-serif',
  surfaceOptions = { alpha: true, willReadFrequently: false },
  flushPending = () => {},
  onContextLost = () => {},
  onContextRestored = () => {},
  onImageLoaded = () => {},
  onImageError = () => {},
  logger = globalThis.console,
  url = globalThis.URL,
  Blob = globalThis.Blob,
} = {}) {
  for (const [name, callback] of Object.entries({
    createPath, loadImage, flushPending, onContextLost, onContextRestored,
    onImageLoaded, onImageError,
  })) {
    if (typeof callback !== 'function') throw new TypeError(`Invalid canvas callback ${name}`);
  }
  if (createCanvas !== undefined && typeof createCanvas !== 'function') {
    throw new TypeError('Invalid canvas createCanvas callback');
  }
  if (typeof fontFamily !== 'string') throw new TypeError('Invalid canvas font family');

  const surfaces = new Map();
  const gradients = new Map();
  const paths = new Map();
  const images = new Map();
  const pending = new Set();
  let disposed = false;

  const requireActive = () => {
    if (disposed) throw new Error('Canvas runtime is disposed');
  };
  const contextOf = (element, options) => {
    if (typeof element?.getContext !== 'function') throw new TypeError('Invalid canvas element');
    const context = element.getContext('2d', options);
    if (!context) throw new Error('Canvas 2D context is unavailable');
    return context;
  };
  const bindRoot = () => {
    if (canvas) surfaces.set(0, { canvas, context: contextOf(canvas, surfaceOptions) });
  };
  const releaseSurface = (id, resize = true) => {
    const surface = surfaces.get(id);
    surface.canvas.oncontextlost = null;
    surface.canvas.oncontextrestored = null;
    if (resize) {
      surface.canvas.width = 0;
      surface.canvas.height = 0;
    }
    surfaces.delete(id);
  };
  const releaseImage = id => {
    const resource = images.get(id);
    if (typeof resource.image.src === 'string' && resource.image.src.startsWith('blob:')) {
      url.revokeObjectURL(resource.image.src);
    }
    resource.image.onload = null;
    resource.image.onerror = null;
    images.delete(id);
    resource.finish();
  };
  bindRoot();

  const validate = commands => {
    const surfaceIds = new Set(surfaces.keys());
    const gradientIds = new Set(gradients.keys());
    const pathIds = new Set(paths.keys());
    const imageIds = new Set(images.keys());
    for (const command of commands) {
      const [opcode, id, a, b, c] = command;
      if (opcode === 0 || opcode === 53) {
        addHandle(surfaceIds, id, 'surface');
        if (opcode === 53) {
          const element = document?.getElementById(a);
          if (!element) throw new Error(`CanvasAllocFromElement: bad id ${a}`);
          if (typeof element.getContext !== 'function') throw new TypeError('Invalid canvas element');
          command.push(element);
        }
      } else if (opcode === 1) {
        removeHandle(surfaceIds, id, 'surface');
      } else if (opcode >= 56 && opcode <= 58) {
        addHandle(gradientIds, id, 'gradient');
        requireHandle(surfaceIds, a, 'surface');
      } else if (opcode === 59) {
        requireHandle(gradientIds, id, 'gradient');
      } else if (opcode === 60) {
        removeHandle(gradientIds, id, 'gradient');
      } else if (opcode === 61) {
        addHandle(pathIds, id, 'path');
      } else if (opcode === 62) {
        removeHandle(pathIds, id, 'path');
      } else if (opcode >= 63 && opcode <= 70) {
        requireHandle(pathIds, id, 'path');
      } else if (opcode === 71) {
        addHandle(imageIds, id, 'image');
      } else if (opcode === 72) {
        removeHandle(imageIds, id, 'image');
      } else {
        requireHandle(surfaceIds, id, 'surface');
        if (opcode === 10 || opcode === 11) requireHandle(pathIds, a, 'path');
        if (opcode === 23 || opcode === 24) requireHandle(gradientIds, a, 'gradient');
        if (opcode >= 34 && opcode <= 36) requireHandle(surfaceIds, a, 'surface');
        if (opcode >= 37 && opcode <= 39) requireHandle(imageIds, a, 'image');
      }
      if (opcode === 0 && !createCanvas && (c & 4) &&
          typeof globalThis.OffscreenCanvas !== 'function') {
        throw new Error('OffscreenCanvas is unavailable');
      }
    }
  };

  const allocateSurface = (id, width, height, flags) => {
    const offscreen = Boolean(flags & 4);
    const element = createCanvas ? createCanvas({ width, height, offscreen }) :
      offscreen ? new globalThis.OffscreenCanvas(width, height) :
        document?.createElement('canvas');
    if (!element) throw new Error('Canvas creation is unavailable');
    if (!offscreen || createCanvas) {
      element.width = width;
      element.height = height;
    }
    const context = contextOf(element, {
      storage: flags & 1 ? 'discardable' : 'persistent',
      alpha: Boolean(flags & 2),
      willReadFrequently: false,
    });
    const surface = { canvas: element, context };
    surfaces.set(id, surface);
    element.oncontextlost = () => {
      flushPending();
      if (surfaces.get(id)?.context === context) onContextLost(id);
    };
    element.oncontextrestored = () => {
      flushPending();
      if (surfaces.get(id)?.context === context) onContextRestored(id);
    };
  };

  const allocateImage = (id, source, payload, batch) => {
    const image = loadImage();
    if (!image || typeof image !== 'object') throw new TypeError('Invalid canvas image');
    batch.latestImage = image;
    let objectUrl = null;
    let settle;
    const ready = new Promise(resolve => { settle = resolve; });
    pending.add(ready);
    let settled = false;
    const resource = {
      image,
      finish() {
        if (settled) return;
        settled = true;
        pending.delete(ready);
        settle();
      },
    };
    image.onload = () => {
      try {
        flushPending();
        // All image loads in one command batch share its final image identity.
        if (images.get(id)?.image === batch.latestImage) {
          onImageLoaded(id, batch.latestImage.width, batch.latestImage.height);
        }
      } finally {
        resource.finish();
      }
    };
    image.onerror = error => {
      try {
        logger?.error(`Failed to load image ${source}`);
        onImageError(id, error);
      } finally {
        resource.finish();
      }
    };
    try {
      if (source.startsWith('static/')) {
        const type = payload[0] === 60 ? 'image/svg+xml' : 'application/octet-binary';
        objectUrl = url.createObjectURL(new Blob([payload], { type }));
        image.src = objectUrl;
      } else {
        image.src = source;
      }
      images.set(id, resource);
    } catch (error) {
      image.onload = null;
      image.onerror = null;
      if (objectUrl) url.revokeObjectURL(objectUrl);
      resource.finish();
      throw error;
    }
  };

  const consume = input => {
    requireActive();
    const { commands, byteLength } = decodeCommands(input);
    validate(commands);
    const batch = new BatchImageState();
    for (const command of commands) {
      const [opcode, id, a, b, c, d, e, f, g, h, i] = command;
      const context = surfaces.get(id)?.context;
      const path = paths.get(id);
      switch (opcode) {
        case 0: allocateSurface(id, a, b, c); break;
        case 1: releaseSurface(id); break;
        case 2: context.direction = a ? 'ltr' : 'rtl'; break;
        case 3: context.save(); break;
        case 4: context.restore(); break;
        case 5: context.setTransform(1, 0, 0, 1, 0, 0); break;
        case 6: context.setTransform(a, b, c, d, e, f); break;
        case 7: context.canvas.width = a; context.canvas.height = b; break;
        case 8: context.fill(); break;
        case 9: context.stroke(); break;
        case 10: context.fill(paths.get(a), fillRules[b & 1]); break;
        case 11: context.stroke(paths.get(a)); break;
        case 12: context.clip(); break;
        case 14: context.beginPath(); break;
        case 15: context.closePath(); break;
        case 16: context.rect(a, b, c, d); break;
        case 17: context.clearRect(0, 0, context.canvas.width, context.canvas.height); break;
        case 18: context.clearRect(a, b, c, d); break;
        case 19: context.fillRect(a, b, c, d); break;
        case 20: context.strokeRect(a, b, c, d); break;
        case 21: context.fillStyle = hexColor(a, b, c); break;
        case 22: context.strokeStyle = hexColor(a, b, c); break;
        case 23: context.fillStyle = gradients.get(a); break;
        case 24: context.strokeStyle = gradients.get(a); break;
        case 25: context.globalAlpha = a; break;
        case 26: context.moveTo(a, b); break;
        case 27: context.lineTo(a, b); break;
        case 28: context.quadraticCurveTo(a, b, c, d); break;
        case 29: context.bezierCurveTo(a, b, c, d, e, f); break;
        case 30: context.roundRect(a, b, c, d, [e, f, g, h]); break;
        case 31: context.arc(a, b, c, d, e, Boolean(f & 1)); break;
        case 32: context.ellipse(a, b, c, d, e, f, g, Boolean(h & 1)); break;
        case 33: context.lineWidth = a; break;
        case 34: context.drawImage(surfaces.get(a).canvas, b, c); break;
        case 35: context.drawImage(surfaces.get(a).canvas, b, c, d, e); break;
        case 36: context.drawImage(surfaces.get(a).canvas, b, c, d, e, f, g, h, i); break;
        case 37: context.drawImage(images.get(a).image, b, c); break;
        case 38: context.drawImage(images.get(a).image, b, c, d, e); break;
        case 39: context.drawImage(images.get(a).image, b, c, d, e, f, g, h, i); break;
        case 40: context.fillText(c, a, b); break;
        case 41: context.strokeText(c, a, b); break;
        case 42: context.font = `700 ${((2048 * a) | 0) / 2048}px ${fontFamily}`; break;
        case 43: context.textAlign = textAlignments[a] ?? 'left'; break;
        case 44: if (a < lineCaps.length) context.lineCap = lineCaps[a]; break;
        case 45: if (a < lineJoins.length) context.lineJoin = lineJoins[a]; break;
        case 46: context.miterLimit = a; break;
        case 47: context.setLineDash([a, b]); break;
        case 48: context.setLineDash([]); break;
        case 49: context.lineDashOffset = a; break;
        case 50: if (a < compositeOperations.length) context.globalCompositeOperation = compositeOperations[a]; break;
        case 52: context.imageSmoothingEnabled = Boolean(a); break;
        case 53: surfaces.set(id, { canvas: c, context: contextOf(c, {
          alpha: Boolean(b), willReadFrequently: false,
        }) }); break;
        case 56: gradients.set(id, surfaces.get(a).context.createLinearGradient(b, c, d, e)); break;
        case 57: gradients.set(id, surfaces.get(a).context.createRadialGradient(b, c, d, e, f, g)); break;
        case 58: gradients.set(id, surfaces.get(a).context.createConicGradient(b, c, d)); break;
        case 59:
          gradients.get(id).addColorStop(a, e === 255 ? hexColor(b, c, d) :
            `rgba(${b},${c},${d},${e / 255})`);
          break;
        case 60: gradients.delete(id); break;
        case 61: paths.set(id, createPath()); break;
        case 62: paths.delete(id); break;
        case 63: path.moveTo(a, b); break;
        case 64: path.lineTo(a, b); break;
        case 65: path.rect(a, b, c, d); break;
        case 66: path.arc(a, b, c, d, e, Boolean(f & 1)); break;
        case 67: path.ellipse(a, b, c, d, e, f, g, Boolean(h & 1)); break;
        case 68: path.quadraticCurveTo(a, b, c, d); break;
        case 69: path.bezierCurveTo(a, b, c, d, e, f); break;
        case 70: path.closePath(); break;
        case 71: allocateImage(id, a, b, batch); break;
        case 72: releaseImage(id); break;
        case 73:
          if (typeof context.beginLayer !== 'function') throw new Error('Canvas beginLayer is unavailable');
          context.beginLayer();
          break;
        case 74:
          if (typeof context.endLayer !== 'function') throw new Error('Canvas endLayer is unavailable');
          context.endLayer();
          break;
      }
    }
    return byteLength;
  };

  const clearResources = () => {
    for (const id of images.keys()) releaseImage(id);
    for (const id of surfaces.keys()) releaseSurface(id, id !== 0 || !canvas);
    gradients.clear();
    paths.clear();
  };

  return Object.freeze({
    consume,
    async idle() {
      while (pending.size) await Promise.all(pending);
    },
    reset() {
      requireActive();
      clearResources();
      bindRoot();
    },
    dispose() {
      if (disposed) return;
      clearResources();
      disposed = true;
    },
    surface(id) {
      requireActive();
      return surfaces.get(id)?.canvas;
    },
  });
}
