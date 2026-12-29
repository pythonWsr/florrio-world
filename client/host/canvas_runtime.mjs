const callbackNames = ['flushPending', 'contextLost', 'contextRestored', 'imageLoaded'];

export function createCanvasRuntime(runtime, createConsumer, callbacks) {
  for (const name of callbackNames) {
    if (typeof callbacks?.[name] !== 'function') {
      throw new TypeError(`Missing original canvas callback: ${name}`);
    }
  }
  for (const name of ['_canvas_command_data', '_canvas_command_size', '_canvas_clear']) {
    if (typeof runtime?.[name] !== 'function') {
      throw new TypeError(`Missing canvas stream API: ${name}`);
    }
  }
  if (typeof createConsumer !== 'function') {
    throw new TypeError('Missing original canvas command consumer');
  }
  const consume = createConsumer(callbacks);

  const flush = (pointer, length) => {
    const heap = runtime.HEAPU8;
    if (!(heap instanceof Uint8Array) || heap.byteOffset !== 0) {
      throw new TypeError('Canvas commands require the complete Emscripten heap view');
    }
    if (!Number.isSafeInteger(pointer) || !Number.isSafeInteger(length) ||
        pointer < 0 || length < 0 || pointer > heap.byteLength - length) {
      throw new RangeError('Canvas command span is outside Emscripten memory');
    }
    // Hd's raw-data readers use P.buffer and absolute linear-memory pointers.
    consume(heap, pointer, length);
    return length;
  };

  return Object.freeze({
    flush,
    flushCommands() {
      const length = flush(runtime._canvas_command_data(), runtime._canvas_command_size());
      runtime._canvas_clear();
      return length;
    },
  });
}
