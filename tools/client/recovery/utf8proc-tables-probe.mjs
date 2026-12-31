import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { openOriginal } from './original-runner.mjs';
import { sha256 } from './fixture.mjs';
import { verifyUtf8procSources } from './text-normalization-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));

export async function probeUtf8procTables() {
  const vendor = await verifyUtf8procSources();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-utf8proc-tables-'));
  try {
    const program = path.join(temporary, 'tables');
    const compiler = process.env.CC ?? 'cc';
    const compile = spawnSync(compiler, ['-std=c99', '-O2', '-Wall', '-Wextra',
      '-Werror', '-DUTF8PROC_STATIC', 'tools/client/recovery/utf8proc-table-dump.c',
      '-o', program], { cwd: root, encoding: 'utf8' });
    assert.equal(compile.status, 0, compile.stderr);
    const run = args => {
      const result = spawnSync(program, args, { maxBuffer: 64 * 1024 * 1024 });
      assert.equal(result.status, 0, result.stderr.toString());
      assert.equal(result.stderr.length, 0);
      return result.stdout;
    };
    const info = JSON.parse(run([]));
    assert.equal(info.propertyBytes, 24);
    const original = await openOriginal({});
    const heap = Buffer.from(original.instance.exports.Nf.buffer);
    const view = new DataView(heap.buffer);
    const addresses = {
      sequences: 284048, stage1: 275344, stage2: 192912,
      properties: 25008, combinations: 14112,
    };
    const arrays = Object.entries(info.arrays).map(([name, bytes]) => {
      const compiled = run([name]);
      assert.equal(compiled.length, bytes);
      const frozen = heap.subarray(addresses[name], addresses[name] + bytes);
      let mismatches = 0;
      for (let index = 0; index < bytes; ++index)
        if (compiled[index] !== frozen[index]) ++mismatches;
      return { name, bytes, originalAddress: addresses[name],
        sourceSha256: sha256(compiled), originalSha256: sha256(frozen),
        byteMismatches: mismatches };
    });
    const properties = run(['codepoints']);
    const codepoints = 0x110000;
    assert.equal(properties.length, codepoints * info.propertyBytes);
    const frozenProperties = Buffer.alloc(properties.length);
    let codepointMismatches = 0;
    for (let point = 0; point < codepoints; ++point) {
      const first = view.getUint16(addresses.stage1 + (point >> 8) * 2, true);
      const index = view.getUint16(addresses.stage2 + (first + (point & 255)) * 2, true);
      const start = addresses.properties + index * info.propertyBytes;
      const offset = point * info.propertyBytes;
      heap.copy(frozenProperties, offset, start, start + info.propertyBytes);
      if (!properties.subarray(offset, offset + info.propertyBytes).equals(
        frozenProperties.subarray(offset, offset + info.propertyBytes)))
        ++codepointMismatches;
    }
    assert.deepEqual(original.hostCalls, []);
    return {
      schema: 'client.utf8proc-tables-comparison/1',
      evidenceKind: 'local-static-data-comparison-not-REA-Evidence',
      originalSha256: original.originalSha256,
      originalExecution: 'none; instantiated module static data only',
      vendor, arrays,
      properties: { codepoints, bytesPerRecord: info.propertyBytes,
        sourceSha256: sha256(properties), originalSha256: sha256(frozenProperties),
        codepointMismatches },
      hostCalls: original.hostCalls,
      toolSources: await Promise.all([
        'tools/client/recovery/utf8proc-table-dump.c',
        'tools/client/recovery/utf8proc-tables-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      limitations: [
        'Data identity is not proof of the original library release label or whole function identity.',
        'Native property record comparison requires the observed little-endian 24-byte structure.',
        'Normalization execution is checked independently by text-normalization-probe.mjs.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeUtf8procTables();
  await fs.writeFile(path.resolve(process.argv[3]), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared five tables and ${report.properties.codepoints} codepoint properties.`);
}
