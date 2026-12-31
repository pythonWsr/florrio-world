import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { parse } from 'acorn';

export const browserHostModules = [
  ['home_assets_runtime.mjs', 'host/home_assets_runtime.mjs'],
  ['home_canvas_runtime.mjs', 'host/home_canvas_runtime.mjs'],
  ['home_text_runtime.mjs', 'host/home_text_runtime.mjs'],
  ['discovery_runtime.mjs', 'host/discovery_runtime.mjs'],
  ['home_io_runtime.mjs', 'host/home_io_runtime.mjs'],
  ['home_nickname_input_runtime.mjs', 'host/home_nickname_input_runtime.mjs'],
  ['home_passkey_runtime.mjs', 'host/home_passkey_runtime.mjs'],
  ['home_settings_preferences_runtime.mjs', 'host/home_settings_preferences_runtime.mjs'],
  ['oauth2_browser_effects.mjs', 'host/oauth2_browser_effects.mjs'],
  ['home_runner.mjs', 'browser/home_runner.mjs'],
];

export const embeddedBrowserAssetSources = [
  'assets/fonts/Ubuntu-B.ttf', 'assets/fonts/ubuntu-LICENCE.txt',
  'assets/icons/favicon-16x16.png', 'assets/icons/favicon-32x32.png',
  'assets/icons/apple-touch-icon.png',
  'third_party/utf8proc/LICENSE.md',
];

export async function embeddedBrowserAssetModule(clientDirectory) {
  const data = await Promise.all(embeddedBrowserAssetSources.map(file =>
    fs.readFile(path.join(clientDirectory, file))));
  const [font, licence, small, large, touch, unicodeLicence] = data;
  const notice = [licence, unicodeLicence].map(bytes => bytes.toString('utf8')).join('\n');
  assert(!notice.includes('*/'), 'Licence notice cannot terminate its header');
  const png = bytes => `data:image/png;base64,${bytes.toString('base64')}`;
  const assets = {
    font: `data:font/ttf;base64,${font.toString('base64')}`,
    icons: [
      { rel: 'icon', sizes: '32x32', source: png(large) },
      { rel: 'icon', sizes: '16x16', source: png(small) },
      { rel: 'apple-touch-icon', source: png(touch) },
    ],
  };
  return `/*!\n${notice}*/\nexport function getHomeAssets() {\nreturn ${JSON.stringify(assets)};\n}\n`;
}

// The Emscripten factory is supplied by the linker; host modules never import
// their own output file. Module-local closures keep their bindings independent.
export function bundleBrowserHosts(sources, embeddedSource =
  'export function getHomeAssets() { throw new Error("Embedded assets were not linked"); }') {
  const namespaces = new Map([['./client.mjs', '{ default: createFlorrRuntime }']]);
  const output = ['\nconst florrBrowserHost = (() => {'];
  for (const [name, source] of [['home_embedded_assets.mjs', embeddedSource], ...sources]) {
    assert(/^[a-z][a-z0-9_]*\.mjs$/.test(name), `Invalid browser module: ${name}`);
    assert(!namespaces.has(`./${name}`), `Duplicate browser module: ${name}`);
    const ast = parse(source, { ecmaVersion: 'latest', sourceType: 'module' });
    const edits = [];
    const exports = [];
    for (const node of ast.body) {
      if (node.type === 'ImportDeclaration') {
        const dependency = namespaces.get(node.source.value);
        assert(dependency, `Unresolved browser import: ${node.source.value}`);
        const bindings = node.specifiers.map(specifier => {
          if (specifier.type === 'ImportDefaultSpecifier')
            return `default: ${specifier.local.name}`;
          assert.equal(specifier.type, 'ImportSpecifier', 'Unsupported browser import');
          return `${specifier.imported.name}: ${specifier.local.name}`;
        });
        edits.push({ start: node.start, end: node.end,
          text: bindings.length ? `const { ${bindings.join(', ')} } = ${dependency};`
            : `void ${dependency};` });
      } else if (node.type === 'ExportNamedDeclaration') {
        assert(node.declaration?.type === 'FunctionDeclaration' &&
          node.declaration.id, 'Browser hosts must export named functions');
        exports.push(node.declaration.id.name);
        edits.push({ start: node.start, end: node.declaration.start, text: '' });
      } else {
        assert(!node.type.startsWith('Export'), 'Unsupported browser export');
      }
    }
    let body = source;
    for (const edit of edits.toReversed())
      body = body.slice(0, edit.start) + edit.text + body.slice(edit.end);
    const namespace = `host${namespaces.size - 1}`;
    output.push(`const ${namespace} = (() => {\n${body}\nreturn { ${exports.join(', ')} };\n})();`);
    namespaces.set(`./${name}`, namespace);
  }
  const entry = namespaces.get('./home_runner.mjs');
  assert(entry, 'Missing browser entry');
  output.push(`return ${entry};\n})();`,
    'export const startHome = florrBrowserHost.startHome;\n');
  const bundle = output.join('\n');
  const ast = parse(bundle, { ecmaVersion: 'latest', sourceType: 'module' });
  assert(!ast.body.some(node => node.type === 'ImportDeclaration'),
    'Browser bundle must not load additional scripts');
  return bundle;
}

export async function writeBrowserHostBundle(clientDirectory, output) {
  const sources = await Promise.all(browserHostModules.map(async ([name, relative]) =>
    [name, await fs.readFile(path.join(clientDirectory, relative), 'utf8')]));
  await fs.writeFile(output,
    bundleBrowserHosts(sources, await embeddedBrowserAssetModule(clientDirectory)));
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected client source directory and output path');
  await writeBrowserHostBundle(path.resolve(process.argv[2]), path.resolve(process.argv[3]));
}
