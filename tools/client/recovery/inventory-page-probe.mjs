import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = [
  'tests/client/inventory-page-probe-driver.cpp',
  'client/ui/inventory_page.cpp',
  'client/ui/inventory_content.cpp',
  'client/ui/inventory_cell.cpp',
  'client/ui/inventory_owned_types.cpp',
  'client/ui/inventory_rarity_layout.cpp',
  'client/ui/inventory_search.cpp',
  'client/ui/inventory_type_layout.cpp',
  'client/ui/inventory_type_order.cpp',
  'client/ui/button.cpp',
  'client/ui/navigation.cpp',
  'client/ui/viewport.cpp',
  'client/input/registry.cpp',
  'client/input/rectangle.cpp',
  'client/core/content_keys.cpp',
  'client/core/localization.cpp',
  'client/core/localization_data.cpp',
  'client/core/localization_format.cpp',
  'client/core/text_normalization.cpp',
  'client/core/scalar_animation.cpp',
  'client/core/numeric_format.cpp',
  'client/net/localized_arguments.cpp',
  'client/net/packet_reader.cpp',
  'client/render/canvas_commands.cpp',
  'client/third_party/utf8proc/utf8proc.c',
];

function execute(command, args, cwd = root) {
  const result = spawnSync(command, args, {
    cwd, encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

export async function probeInventoryPage() {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-inventory-page-'));
  try {
    const compiler = process.env.CXX ?? 'c++';
    const output = path.join(temporary, 'probe');
    const cObject = path.join(temporary, 'utf8proc.o');
    const cCompiler = process.env.CC ??
      (compiler === 'c++' ? 'cc' :
       compiler.endsWith('++') ? compiler.slice(0, -2) : compiler);
    execute(cCompiler, [
      '-std=c99', '-O1', '-Iclient', '-c', 'client/third_party/utf8proc/utf8proc.c',
      '-o', cObject,
    ]);
    execute(compiler, [
      '-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-Wno-unknown-attributes', '-Wno-deprecated', '-Wno-unused-parameter',
      '-fno-exceptions', '-fno-rtti', '-Iclient',
      ...sources.filter(file => !file.endsWith('.c')), cObject, '-o', output,
    ]);
    const result = JSON.parse(execute(output).trim());
    return {
      schema: 'client.inventory-page-owner/1',
      result,
      supportedBoundary: 'card-renderer-callback',
      frozenOuterOwner: 'f_rve/3969',
    };
  } finally {
    await fs.rm(temporary, {recursive: true, force: true});
  }
}

if (process.argv[1] &&
    path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const report = await probeInventoryPage();
  console.log(JSON.stringify(report));
}
