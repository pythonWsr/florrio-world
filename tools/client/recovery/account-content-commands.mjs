import assert from 'node:assert/strict';

// Resource handles vary independently; compare the final sampled/drawn region.
export function accountContentImageDraws(commands, surface = 77) {
  const contexts = new Map(), draws = [];
  const context = id => {
    if (!contexts.has(id)) contexts.set(id, {
      transform: [1, 0, 0, 1, 0, 0], alpha: 1, saved: [],
    });
    return contexts.get(id);
  };
  for (const { opcode, operands: [id, ...values] } of commands) {
    const state = context(id);
    if (opcode === 3)
      state.saved.push({ transform: [...state.transform], alpha: state.alpha });
    else if (opcode === 4) {
      assert(state.saved.length);
      Object.assign(state, state.saved.pop());
    } else if (opcode === 5) state.transform = [1, 0, 0, 1, 0, 0];
    else if (opcode === 6) state.transform = values;
    else if (opcode === 25) state.alpha = values[0];
    else if (opcode === 36 && id === surface)
      draws.push({ transform: [...state.transform], alpha: state.alpha,
        regions: values.slice(1) });
  }
  for (const state of contexts.values()) assert.equal(state.saved.length, 0);
  return draws;
}
