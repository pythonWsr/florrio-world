/**
 * Adapt browser text metrics to typed values. Font registration belongs to the
 * linked asset host; ready waits for the Game face before the application starts.
 */
export function createHomeTextRuntime({
  document = globalThis.document,
  createCanvas,
  fontFamily = 'Game, Microsoft YaHei, sans-serif',
  fontLoad = '700 48px Game',
  TextMetrics = globalThis.TextMetrics,
  OffscreenCanvas = globalThis.OffscreenCanvas,
} = {}) {
  if (createCanvas !== undefined && typeof createCanvas !== 'function') {
    throw new TypeError('Invalid text createCanvas callback');
  }
  if (typeof fontFamily !== 'string') throw new TypeError('Invalid text font family');
  if (typeof fontLoad !== 'string') throw new TypeError('Invalid text font load request');

  const offscreen = typeof OffscreenCanvas === 'function';
  const canvas = createCanvas ? createCanvas({ width: 1, height: 1, offscreen }) :
    offscreen ? new OffscreenCanvas(1, 1) : document?.createElement('canvas');
  if (typeof canvas?.getContext !== 'function') {
    throw new Error('Text measurement canvas is unavailable');
  }
  canvas.width = canvas.height = 1;
  const context = canvas.getContext('2d');
  if (typeof context?.measureText !== 'function') {
    throw new Error('Canvas text measurement is unavailable');
  }

  const nativeFontBounds = Boolean(TextMetrics?.prototype &&
    'fontBoundingBoxDescent' in TextMetrics.prototype);
  const measure = (text, size) => {
    if (typeof size !== 'number') throw new TypeError('Invalid text font size');
    context.font = `700 ${((2048 * size) | 0) / 2048}px ${fontFamily}`;
    return context.measureText(text);
  };
  let readiness;

  return {
    nativeFontBounds,
    width(text, size) {
      if (typeof text !== 'string') throw new TypeError('Invalid measurement text');
      return measure(text, size).width;
    },
    fontBounds(size) {
      if (!nativeFontBounds) return undefined;
      const metrics = measure('0aA-_', size);
      return {
        top: -metrics.fontBoundingBoxAscent,
        bottom: metrics.fontBoundingBoxDescent,
      };
    },
    ready() {
      readiness ??= Promise.resolve().then(async () => {
        if (typeof document?.fonts?.load !== 'function') {
          throw new Error('Font loading is unavailable');
        }
        const faces = await document.fonts.load(fontLoad);
        if (!faces?.length) throw new Error(`No registered font face matched ${fontLoad}`);
      });
      return readiness;
    },
  };
}
