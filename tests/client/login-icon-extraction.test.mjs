import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import test from 'node:test';

import { generateLoginIcons } from '../../tools/client/recovery/import-login-icons.mjs';
import { probeLoginIcons } from '../../tools/client/recovery/login-icon-probe.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));

test('login icon resources match original geometry and rounded guest outline', async () => {
  const observed = await probeLoginIcons();
  assert(observed.transformation.codeAndDataUnchanged);
  assert.deepEqual(observed.paths.map(entry => entry.commands.length), [5, 29, 47, 44, 16]);
  assert.deepEqual(observed.paths.map(entry => entry.normalizedSha256), [
    '5011e6440615be043bd632d061027ead04b3c02f79ae15367919be6ad8a0311d',
    '2ce6ab7e8d95821f78ce17ca133648c400deac2c542f8615859a697db14622a5',
    'f72e62c836079defcd785dc383a09dd840930d15931f6add24ce08ca688f86d5',
    '905c160bee4f885178f64bae9ec971e39949efeb9def3bc16224fe1c3166830f',
    'b1cdd984fa8d3e9dc5d4882ba4aa8db6ece408e921b79399c7c34d630df32bab',
  ]);
  assert(observed.paths.every(entry => entry.fillRule === 'nonzero'));
  const generated = generateLoginIcons(observed.paths);
  assert.equal(await fs.readFile(path.join(root, 'client/ui/login_icon_paths.hpp'), 'utf8'),
    generated.header);
  assert.equal(await fs.readFile(path.join(root, 'client/ui/login_icon_paths.cpp'), 'utf8'),
    generated.cpp);
  const passkey = observed.paths.find(entry => entry.name === 'passkey');
  const discord = observed.paths.find(entry => entry.name === 'discord');
  const apple = observed.paths.find(entry => entry.name === 'apple');
  assert.deepEqual(passkey.transforms.at(-1),
    [0, 1 / 512, 0, 0, 1 / 512, -0.5, -0.5]);
  assert.deepEqual(discord.transforms.at(-1),
    [0, 0.014084506779909134, 0, 0, 0.014084506779909134, -0.5, -0.38732394576072693]);
  assert.deepEqual(apple.transforms.at(-1),
    [0, Math.fround(0.002), 0, 0, Math.fround(0.002), -0.8420000672340393, -1]);
});
