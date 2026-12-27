import { createHash } from 'node:crypto';

export const webStateBuild = '52618caec8c835bda88ce34c17aa6214ef3f7f84';

export function floatBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
}

export function webStateInputs() {
  const scenarios = [];
  const add = (id, overrides = {}, frames = [0, 1, 16, 33].map(dt => ({ dt }))) => {
    const input = { arriving: true, styleVisible: true, radius: 25.5, parentAlpha: 1,
      value: 3, progressBits: floatBits(0), phaseBits: floatBits(0),
      rootTranslation: [128, 128], ...overrides };
    const alpha = Buffer.alloc(8);
    alpha.writeDoubleLE(input.parentAlpha);
    scenarios.push({ id, ...input, radiusBits: floatBits(input.radius), parentAlphaHex: alpha.toString('hex'),
      frames: frames.map(frame => ({
      dt: 16, value: input.value, ...frame,
    })) });
  };
  for (const arriving of [false, true]) {
    for (const styleVisible of [false, true]) {
      add(`all-bytes-${Number(arriving)}-${Number(styleVisible)}`, { arriving, styleVisible },
        Array.from({ length: 256 }, (_, value) => ({ dt: [0, 1, 16, 33][value % 4], value })));
      for (const progress of [-1, -0, 0, 0.25, 1, 2]) {
        add(`prior-${Number(arriving)}-${Number(styleVisible)}-${floatBits(progress)}`,
          { arriving, styleVisible, progressBits: floatBits(progress) },
          [0, -16, 1, 16, 1000].map(dt => ({ dt })));
      }
    }
  }
  for (const phase of [-1000, 1000, 65536, 16777216]) {
    add(`phase-${floatBits(phase)}`, { phaseBits: floatBits(phase) });
  }
  for (const radius of [-1, -0, 0, 0.001, 0.003, 1, 25.5, 50, 100]) {
    add(`radius-${floatBits(radius)}`, { radius });
  }
  for (const parentAlpha of [-1, -0, 0, 0.125, 1, 2]) {
    add(`alpha-${floatBits(parentAlpha)}`, { parentAlpha });
    add(`alpha-identity-${floatBits(parentAlpha)}`,
      { parentAlpha, progressBits: floatBits(2) }, [{ dt: 0 }]);
  }
  for (const progressBits of [0x7f800000, 0xff800000, 0x7fc00000]) {
    add(`special-progress-${progressBits}`, { progressBits }, [{ dt: 0 }, { dt: 16 }]);
  }
  for (const phaseBits of [0x7f800000, 0xff800000, 0x7fc00000]) {
    add(`special-phase-${phaseBits}`, { phaseBits }, [{ dt: 16 }]);
  }
  return { schema: 'florr.web-state-inputs/1', build: webStateBuild, clockMilliseconds: 1000,
    context: 'unit-axis-explicit-subsystem-preconditions', scenarios };
}

export const webStateHash = value => createHash('sha256').update(JSON.stringify(value)).digest('hex');
