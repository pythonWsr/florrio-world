import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';

export const webBuild = '52618caec8c835bda88ce34c17aa6214ef3f7f84';
export const webSchedules = Object.freeze([
  { name: 'fixed-16ms', steps: Array(120).fill(16) },
  { name: '30hz', steps: Array(120).fill(1000 / 30) },
  { name: '60hz', steps: Array(120).fill(1000 / 60) },
  { name: '120hz', steps: Array(120).fill(1000 / 120) },
  { name: 'nonuniform', steps: Array.from({ length: 120 }, (_, index) =>
    [0, 1, 7, 33, 120, 16, 1000, 16][index % 8]) },
  { name: 'pause-resume', steps: [16, 16, 0, 10000, ...Array(116).fill(16)] },
].map(schedule => Object.freeze({ ...schedule, steps: Object.freeze(schedule.steps) })));

export function webRenderInputs(rootTranslation = [0, 0]) {
  assert(Array.isArray(rootTranslation) && rootTranslation.length === 2 &&
    rootTranslation.every(Number.isFinite), 'Invalid root translation');
  return {
    schema: 'florr.web-render-inputs/1', build: webBuild,
    radius: 25.5, parentAlpha: 1, styleVisible: true,
    rootTranslation: [...rootTranslation],
    scenarios: [false, true].flatMap(arriving => [0, 1, 3].flatMap(value =>
      webSchedules.map(({ name: scheduleName, steps }) => ({
        id: `${Number(arriving)}-${value}-${scheduleName}`, arriving, value,
        scheduleName, schedule: [...steps],
      })))),
  };
}

export function webInputHash(fixture) {
  return createHash('sha256').update(JSON.stringify(fixture)).digest('hex');
}

export function parseRootTranslation(text) {
  assert(typeof text === 'string' && text.split(',').length === 2, 'Expected root translation X,Y');
  const parts = text.split(',');
  assert(parts.every(part => part.trim() !== ''), 'Empty root translation coordinate');
  const values = parts.map(Number);
  assert(values.every(Number.isFinite), 'Invalid root translation');
  return values;
}
