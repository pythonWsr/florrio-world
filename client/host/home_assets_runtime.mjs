import { getHomeAssets } from './home_embedded_assets.mjs';

const documents = new WeakMap();

// Fonts and document icons have document lifetime, including across app restarts.
export function prepareHomeAssets(environment = globalThis) {
  const document = environment.document;
  if (!document || typeof document.fonts?.add !== 'function' ||
      typeof environment.FontFace !== 'function') {
    return Promise.reject(new Error('Embedded font registration is unavailable'));
  }
  let readiness = documents.get(document);
  if (!readiness) {
    readiness = Promise.resolve().then(async () => {
      const assets = getHomeAssets();
      const font = new environment.FontFace('Game',
        `url("${assets.font}") format("truetype")`,
        { style: 'normal', weight: '700' });
      await font.load();
      document.fonts.add(font);
      for (const icon of assets.icons) {
        const link = document.createElement('link');
        link.rel = icon.rel;
        link.type = 'image/png';
        if (icon.sizes) link.sizes = icon.sizes;
        link.href = icon.source;
        document.head.append(link);
      }
    });
    documents.set(document, readiness);
  }
  return readiness;
}
