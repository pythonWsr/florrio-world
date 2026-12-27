import assert from 'node:assert/strict';
import test from 'node:test';
import vm from 'node:vm';
import { installServerGuideDismissal } from '../../tools/client/browser.mjs';

function guideDocument(button) {
  let onLoad;
  vm.runInNewContext(`(${installServerGuideDismissal.toString()})()`, {
    window: {
      addEventListener(event, listener, options) {
        assert.equal(event, 'DOMContentLoaded');
        assert.equal(options.once, true);
        onLoad = listener;
      },
    },
    document: {
      getElementById(id) {
        assert.equal(id, 'server-guide-close');
        return button;
      },
    },
  });
  return () => onLoad();
}

test('browser harness closes the guide through its button on each new document', () => {
  let clicks = 0;
  for (let navigation = 0; navigation < 3; ++navigation) {
    const load = guideDocument({ click() { ++clicks; } });
    assert.equal(clicks, navigation, 'wait for the guide markup before closing it');
    load();
    assert.equal(clicks, navigation + 1);
  }
});

test('browser harness accepts pages without a server guide', () => {
  assert.doesNotThrow(guideDocument(null));
});
