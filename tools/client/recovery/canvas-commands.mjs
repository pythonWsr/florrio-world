import assert from 'node:assert/strict';

// Operand order is the frozen Hd switch order, not a browser Canvas API schema.
export const commandOperands = Object.freeze([
  'uuub', 'u', 'ub', 'u', 'u', 'u', 'uffffff', 'uuu', 'u', 'u', 'uub', 'uu',
  'u', 'uu', 'u', 'u', 'uffff', 'u', 'uffff', 'uffff', 'uffff', 'ubbb', 'ubbb',
  'uu', 'uu', 'uf', 'uff', 'uff', 'uffff', 'uffffff', 'uffffffff', 'ufffffb',
  'ufffffffb', 'uf', 'uuff', 'uuffff', 'uuffffffff', 'uuff', 'uuffff',
  'uuffffffff', 'uffs', 'uffs', 'uf', 'ub', 'ub', 'ub', 'uf', 'uff', 'u', 'uf',
  'ub', 'uuuiip', 'ub', 'usb', 'uuu', 'u', 'uuffff', 'uuffffff', 'uufff', 'ufbbbb',
  'u', 'u', 'u', 'uff', 'uff', 'uffff', 'ufffffb', 'ufffffffb', 'uffff', 'uffffff',
  'u', 'usuz', 'u', 'u', 'u', 'uiiuu', 'u',
]);

export function decodeCanvasCommands(bytes) {
  assert(bytes instanceof Uint8Array, 'Canvas commands must be bytes');
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  let at = 0;
  const requireBytes = count => {
    assert(Number.isSafeInteger(count) && count >= 0 && at + count <= bytes.length,
      `Truncated canvas command at byte ${at}`);
  };
  const commands = [];
  while (at < bytes.length) {
    const offset = at, opcode = bytes[at++], format = commandOperands[opcode];
    assert(format !== undefined, `Unknown canvas command ${opcode} at byte ${offset}`);
    const operands = [];
    for (const type of format) {
      const start = at;
      let value;
      if (type === 's') {
        while (at < bytes.length && bytes[at]) ++at;
        assert(at < bytes.length, `Unterminated canvas text at byte ${start}`);
        value = Buffer.from(bytes.subarray(start, at)).toString('utf8');
        ++at;
      } else if (type === 'p' || type === 'z') {
        const count = type === 'z' ? operands.at(-1).value
          : operands[1].value * operands[2].value * 4;
        requireBytes(count);
        at += count;
        value = count;
      } else if (type === 'b') {
        requireBytes(1);
        value = bytes[at++];
      } else {
        requireBytes(4);
        value = type === 'f' ? view.getFloat32(at, true)
          : type === 'i' ? view.getInt32(at, true) : view.getUint32(at, true);
        at += 4;
      }
      operands.push({ type, offset: start, bytes: at - start, value });
    }
    commands.push({ ordinal: commands.length, opcode, offset, bytes: at - offset, operands });
  }
  return commands;
}
