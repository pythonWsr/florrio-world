// The derived JS calls these two functions at its existing network bridges.
// These functions never fabricate a response or change a message payload.
(() => {
  'use strict';

  // The frozen client draws its account and social controls on the canvas. Keep
  // the original renderer, but remove the Apple/Discord targets from its output
  // and input path before the client can expose them to the player.
  function installSocialUiFilter() {
    const hidden = [];
    let loginBackground;
    let loginBackgroundContext;
    let copying = false;
    const targetText = (value) =>
      /(?:apple|discord|アップル|ディスコード)/i.test(String(value));
    const point = (matrix, x, y) => ({
      x: matrix.a * x + matrix.c * y + matrix.e,
      y: matrix.b * x + matrix.d * y + matrix.f,
    });
    const rememberLoginBackground = (context) => {
      if (copying || !context.canvas || context.canvas.id !== 'canvas') return;
      if (!loginBackground || loginBackground.width !== context.canvas.width ||
          loginBackground.height !== context.canvas.height) {
        loginBackground = document.createElement('canvas');
        loginBackground.width = context.canvas.width;
        loginBackground.height = context.canvas.height;
        loginBackgroundContext = loginBackground.getContext('2d');
      }
      copying = true;
      loginBackgroundContext.setTransform(1, 0, 0, 1, 0, 0);
      loginBackgroundContext.clearRect(0, 0, loginBackground.width, loginBackground.height);
      loginBackgroundContext.drawImage(context.canvas, 0, 0);
      copying = false;
    };
    const captureRegion = (context, region) => {
      const x = Math.max(0, Math.floor(region.x));
      const y = Math.max(0, Math.floor(region.y));
      const right = Math.min(context.canvas.width, Math.ceil(region.x + region.width));
      const bottom = Math.min(context.canvas.height, Math.ceil(region.y + region.height));
      const width = right - x;
      const height = bottom - y;
      if (width <= 0 || height <= 0) return null;
      const snapshot = document.createElement('canvas');
      snapshot.width = width;
      snapshot.height = height;
      snapshot.getContext('2d').drawImage(
        context.canvas, x, y, width, height, 0, 0, width, height,
      );
      return { x, y, width, height, snapshot };
    };
    const restore = (context, region, source) => {
      if (!region || !source) return;
      copying = true;
      try {
        context.save();
        context.setTransform(1, 0, 0, 1, 0, 0);
        context.drawImage(
          source, region.x, region.y, region.width, region.height,
          region.x, region.y, region.width, region.height,
        );
        context.restore();
      } finally {
        copying = false;
      }
    };
    const hideTarget = function (text, x, y) {
      if (!targetText(text) || this.canvas?.id !== 'canvas') return false;
      const matrix = this.getTransform();
      const metrics = this.measureText(String(text));
      const center = point(matrix,
        x + (metrics.actualBoundingBoxRight - metrics.actualBoundingBoxLeft) / 2,
        y + (metrics.actualBoundingBoxDescent - metrics.actualBoundingBoxAscent) / 2);
      const scaleX = Math.max(0.01, Math.hypot(matrix.a, matrix.b));
      const scaleY = Math.max(0.01, Math.hypot(matrix.c, matrix.d));
      const loginButton = Boolean(loginBackground) && String(text).length <= 64 &&
        Math.abs(center.x - this.canvas.width / 2) < this.canvas.width * .2 &&
        center.y > this.canvas.height * .45 && center.y < this.canvas.height * .7;
      const width = (loginButton ? 220 : metrics.width + 32) * scaleX;
      const height = (loginButton ? 42 : 28) * scaleY;
      const region = {
        x: Math.max(0, (loginButton ? this.canvas.width / 2 : center.x) - width / 2),
        y: Math.max(0, center.y - height / 2),
        width: Math.min(this.canvas.width, width),
        height: Math.min(this.canvas.height, height),
      };
      const captured = loginButton ? null : captureRegion(this, region);
      if (!loginButton && !captured) return true;
      const target = captured ?? {
        x: Math.max(0, Math.floor(region.x)),
        y: Math.max(0, Math.floor(region.y)),
        width: Math.min(this.canvas.width, Math.ceil(region.x + region.width)) -
          Math.max(0, Math.floor(region.x)),
        height: Math.min(this.canvas.height, Math.ceil(region.y + region.height)) -
          Math.max(0, Math.floor(region.y)),
      };
      hidden.push(target);
      while (hidden.length > 64) hidden.shift();
      restore(this, target, loginButton ? loginBackground : captured.snapshot);
      return true;
    };
    const fillText = CanvasRenderingContext2D.prototype.fillText;
    const strokeText = CanvasRenderingContext2D.prototype.strokeText;
    const clearRect = CanvasRenderingContext2D.prototype.clearRect;
    CanvasRenderingContext2D.prototype.clearRect = function (...args) {
      if (this.canvas?.id === 'canvas' && args[2] >= this.canvas.width * .9 &&
          args[3] >= this.canvas.height * .9) {
        hidden.length = 0;
        loginBackground = undefined;
        loginBackgroundContext = undefined;
      }
      return clearRect.apply(this, args);
    };
    CanvasRenderingContext2D.prototype.fillText = function (text, x, y, ...rest) {
      if (hideTarget.call(this, text, x, y)) return;
      if (String(text) === 'florr.io') rememberLoginBackground(this);
      return fillText.call(this, text, x, y, ...rest);
    };
    CanvasRenderingContext2D.prototype.strokeText = function (text, x, y, ...rest) {
      if (hideTarget.call(this, text, x, y)) return;
      if (String(text) === 'florr.io') rememberLoginBackground(this);
      return strokeText.call(this, text, x, y, ...rest);
    };
    const block = (event) => {
      const canvas = event.currentTarget;
      const touch = event.changedTouches?.[0] ?? event.touches?.[0];
      const clientX = event.clientX ?? touch?.clientX;
      const clientY = event.clientY ?? touch?.clientY;
      if (!Number.isFinite(clientX) || !Number.isFinite(clientY)) return;
      const rect = canvas.getBoundingClientRect();
      if (!rect.width || !rect.height) return;
      const x = (clientX - rect.left) * canvas.width / rect.width;
      const y = (clientY - rect.top) * canvas.height / rect.height;
      if (!hidden.some((region) => x >= region.x && x <= region.x + region.width &&
          y >= region.y && y <= region.y + region.height)) return;
      event.preventDefault();
      event.stopImmediatePropagation();
    };
    const canvas = document.getElementById('canvas');
    if (!canvas) return;
    for (const type of [
      'pointerdown', 'pointerup', 'pointercancel', 'mousedown', 'mouseup', 'click',
      'touchstart', 'touchend',
    ]) canvas.addEventListener(type, block, { capture: true, passive: false });
    Object.defineProperty(window, '__worldSocialUiFilter', {
      value: Object.freeze({ hidden }),
      configurable: false,
    });
  }
  // installSocialUiFilter();
  if (window.__worldLocal) throw new Error('World local adapter already installed');
  const local = new URL(window.location.href);
  if (!['http:', 'https:'].includes(local.protocol)) {
    throw new Error('World local adapter requires HTTP or HTTPS');
  }
  // Apply before the frozen runtime reads its tutorial state.
  window.localStorage?.setItem('florrio_tutorial', 'complete');
  const runtime = window.Module;

  // Draw a native-styled "Super Craft" filter checkbox right after the chat
  // channel toggles (Local / Squad / Guild / Whisper), filter Super craft
  // notices live in the client chat buffer (matching Local/Squad/Guild/Whisper
  // behavior), and sync the preference with /world/accounts/chat-preferences.
  let syncSuperCraftChatEntries = () => {};
  function installSuperCraftChatToggle() {
    if (typeof CanvasRenderingContext2D === 'undefined') return;
    const storagePrefix = 'world_chat_super_craft';
    const tokenPattern = /^[0-9a-f]{64}$/;
    const channelRoles = new Map([
      ['Local', 0], ['附近', 0], ['地域', 0], ['Окр.', 0], ['Lân cận', 0],
      ['Squad', 1], ['小队', 1], ['小隊', 1], ['スクワッド', 1], ['Time', 1], ['Команда', 1], ['Đội', 1],
      ['Guild', 2], ['公会', 2], ['公會', 2], ['ギルド', 2], ['Clã', 2], ['Гильдия', 2], ['Hội', 2],
      ['Whisper', 3], ['密语', 3], ['密語', 3], ['囁き', 3], ['Sussurro', 3], ['Шёпот', 3], ['Thì thầm', 3],
    ]);
    const labelByWhisper = new Map([
      ['Whisper', 'Super Craft'],
      ['密语', '超级合成'],
      ['密語', '超級合成'],
      ['囁き', 'スーパークラフト'],
      ['Sussurro', 'Combinar Supremo'],
      ['Шёпот', 'Супер крафт'],
      ['Thì thầm', 'Chế tạo Siêu Đẳng'],
    ]);
    const labelByLang = new Map([
      ['zh-cn', '超级合成'],
      ['zh-tw', '超級合成'],
      ['ja-jp', 'スーパークラフト'],
      ['pt-br', 'Combinar Supremo'],
      ['ru-ru', 'Супер крафт'],
      ['vi-vn', 'Chế tạo Siêu Đẳng'],
    ]);
    const superCraftNoticePattern =
      /(?:has been crafted|合成了|合成出了|クラフトされた|foi combinad[oa]|был[аои]?\s+скрафчен|đã được chế tạo)/i;
    const resolveLabel = (whisperText) => {
      const fromWhisper = labelByWhisper.get(whisperText);
      if (fromWhisper) return fromWhisper;
      const lang = String(document?.documentElement?.lang || '').toLowerCase();
      return labelByLang.get(lang) || 'Super Craft';
    };

    const readStorage = (key) => {
      try {
        return typeof window.localStorage?.getItem === 'function'
          ? window.localStorage.getItem(key)
          : null;
      } catch {
        return null;
      }
    };
    const writeStorage = (key, value) => {
      try {
        window.localStorage?.setItem(key, value);
      } catch {}
    };

    // Lock this tab's account token from the initial URL (?token=...) before
    // bootstrap.js strips it, or from the first cp6_player_id read, so opening
    // two accounts in separate tabs never cross-contaminates preferences.
    const initialUrlToken = local.searchParams.get('token');
    let tabToken = typeof initialUrlToken === 'string' && tokenPattern.test(initialUrlToken)
      ? initialUrlToken
      : '';
    const readToken = () => {
      if (tabToken) return tabToken;
      const value = readStorage('cp6_player_id');
      if (typeof value === 'string' && tokenPattern.test(value)) {
        tabToken = value;
        return tabToken;
      }
      return '';
    };
    const storageKeyFor = (token) => (token ? `${storagePrefix}:${token}` : storagePrefix);

    const initialToken = readToken();
    const initialStored = readStorage(storageKeyFor(initialToken));
    let superCraftEnabled = initialStored !== null
      ? initialStored !== '0'
      : readStorage(storagePrefix) !== '0';
    let syncedToken = '';
    let lastSyncAttempt = 0;
    let syncInFlight = false;
    let postInFlight = false;
    let dirtySync = false;
    let toggleVersion = 0;

    // Native f2224 checkbox transition state (progress in [0, 1]).
    let checkProgress = superCraftEnabled ? 1 : 0;
    let checkAnimInit = false;
    let lastAnimAt = 0;

    const hiddenChatEntries = new Map();
    const utf8Decoder = typeof TextDecoder !== 'undefined' ? new TextDecoder('utf-8') : null;
    const decodeUtf8 = (bytes, ptr, len) => {
      if (len === 0 || ptr <= 0 || ptr + len > bytes.length) return '';
      const slice = bytes.subarray(ptr, ptr + len);
      if (utf8Decoder) return utf8Decoder.decode(slice);
      let out = '';
      for (let i = 0; i < slice.length; ++i) out += String.fromCharCode(slice[i]);
      return out;
    };
    const readSsoString = (bytes, words, addr) => {
      if (addr <= 0 || addr + 12 > bytes.length) return '';
      const tag = bytes[addr + 11];
      if (tag & 0x80) {
        const ptr = words[addr >>> 2];
        const len = words[(addr + 4) >>> 2];
        if (len > 4096) return '';
        return decodeUtf8(bytes, ptr, len);
      }
      return decodeUtf8(bytes, addr, tag);
    };
    const isSuperCraftChatEntry = (bytes, words, entry, lineCount) => {
      // Build 52618cae f521 (opcode 78 localized notice) sets entry+19=1 and channel
      // (entry+44)=6 while leaving entry+17=0; player chat uses channels 0..3.
      if (bytes[entry + 19] !== 1 || words[(entry + 44) >>> 2] !== 6) return false;
      const linesPtr = words[(entry + 12) >>> 2];
      if (!linesPtr || lineCount === 0 || lineCount > 16 || linesPtr + lineCount * 32 > bytes.length) {
        return false;
      }
      let hasSuperGreen = false;
      let rawText = '';
      let spacedText = '';
      for (let lineIdx = 0; lineIdx < lineCount; ++lineIdx) {
        const line = linesPtr + lineIdx * 32;
        const spanCount = words[line >>> 2];
        const spansPtr = words[(line + 8) >>> 2];
        if (!spansPtr || spanCount === 0 || spanCount > 64 || spansPtr + spanCount * 56 > bytes.length) {
          continue;
        }
        if (lineIdx > 0 && spacedText && !spacedText.endsWith(' ')) {
          spacedText += ' ';
        }
        for (let spanIdx = 0; spanIdx < spanCount; ++spanIdx) {
          const span = spansPtr + spanIdx * 56;
          if (bytes[span + 52] !== 0) continue;
          const textSpan = span + 4;
          const r = bytes[textSpan + 32];
          const g = bytes[textSpan + 33];
          const b = bytes[textSpan + 34];
          const chunk = readSsoString(bytes, words, textSpan + 20);
          if (!chunk) continue;
          if (r === 0x2b && g === 0xff && b === 0xa3) {
            hasSuperGreen = true;
          } else if (chunk.trim().length > 0) {
            return false;
          }
          rawText += chunk;
          spacedText += chunk;
        }
      }
      return hasSuperGreen &&
        (superCraftNoticePattern.test(spacedText) || superCraftNoticePattern.test(rawText));
    };

    // Build 52618cae. Chat history lives at 5818040 (stride 1632, count u8 at
    // 5818032). Toggle entry.lines_size (+4) to 0 while Super Craft is off so
    // f1959/f612/f3969 collapse the row to 0px immediately, and restore it when
    // re-enabled (or right before ring-buffer eviction at slot 0 of 100).
    syncSuperCraftChatEntries = () => {
      const bytes = runtime.HEAPU8;
      const words = runtime.HEAPU32;
      if (!bytes || !words || bytes.length < 5818040 + 1632 * 100) return;
      const count = bytes[5818032];
      if (count === 0 || count > 100) {
        hiddenChatEntries.clear();
        return;
      }
      const livePtrs = new Set();
      for (let i = 0; i < count; ++i) {
        const entry = 5818040 + i * 1632;
        const linesPtr = words[(entry + 12) >>> 2];
        if (!linesPtr) continue;
        livePtrs.add(linesPtr);
        const lineCountAddr = (entry + 4) >>> 2;
        const lineCount = words[lineCountAddr];
        if (hiddenChatEntries.has(linesPtr)) {
          if (superCraftEnabled || (count === 100 && i === 0)) {
            words[lineCountAddr] = hiddenChatEntries.get(linesPtr);
            hiddenChatEntries.delete(linesPtr);
          }
          continue;
        }
        if (!superCraftEnabled && lineCount > 0 && !(count === 100 && i === 0) &&
            isSuperCraftChatEntry(bytes, words, entry, lineCount)) {
          hiddenChatEntries.set(linesPtr, lineCount);
          words[lineCountAddr] = 0;
        }
      }
      for (const ptr of hiddenChatEntries.keys()) {
        if (!livePtrs.has(ptr)) hiddenChatEntries.delete(ptr);
      }
    };

    async function flushPost() {
      if (postInFlight || typeof window.fetch !== 'function') return;
      const token = readToken();
      if (!token) return;
      postInFlight = true;
      try {
        while (true) {
          const version = toggleVersion;
          const desired = superCraftEnabled;
          dirtySync = false;
          const response = await window.fetch('/world/accounts/chat-preferences', {
            method: 'POST',
            headers: {
              Authorization: 'Bearer ' + token,
              'Content-Type': 'application/json',
            },
            body: JSON.stringify({ superCraft: desired }),
            cache: 'no-store',
            credentials: 'omit',
            referrerPolicy: 'no-referrer',
          });
          if (response.ok) {
            syncedToken = token;
          } else {
            dirtySync = true;
            break;
          }
          if (toggleVersion === version) break;
        }
      } catch {
        dirtySync = true;
      } finally {
        postInFlight = false;
      }
    }

    async function ensureSynced() {
      if (typeof window.fetch !== 'function') return;
      const token = readToken();
      if (!token) return;
      if (dirtySync) {
        if (!postInFlight) void flushPost();
        return;
      }
      if (token === syncedToken || syncInFlight) return;
      const now = performance.now();
      if (now - lastSyncAttempt < 2000) return;
      lastSyncAttempt = now;
      syncInFlight = true;
      const version = toggleVersion;
      try {
        const response = await window.fetch('/world/accounts/chat-preferences', {
          headers: { Authorization: 'Bearer ' + token },
          cache: 'no-store',
          credentials: 'omit',
          referrerPolicy: 'no-referrer',
        });
        if (!response.ok) return;
        const data = await response.json();
        if (typeof data?.superCraft !== 'boolean') return;
        syncedToken = token;
        if (toggleVersion === version) {
          superCraftEnabled = data.superCraft;
          if (!checkAnimInit) checkProgress = superCraftEnabled ? 1 : 0;
          writeStorage(storageKeyFor(token), superCraftEnabled ? '1' : '0');
          syncSuperCraftChatEntries();
        } else {
          dirtySync = true;
          void flushPost();
        }
      } catch {}
      finally {
        syncInFlight = false;
      }
    }

    function togglePreference() {
      superCraftEnabled = !superCraftEnabled;
      toggleVersion += 1;
      dirtySync = true;
      const token = readToken();
      writeStorage(storageKeyFor(token), superCraftEnabled ? '1' : '0');
      syncSuperCraftChatEntries();
      void flushPost();
    }

    let reentrant = false;
    let activeBoxRect = null;
    let activePillRect = null;
    let pointerX = -1;
    let pointerY = -1;
    let pointerOnCanvas = false;
    let cursorForced = false;
    let lastPointerDownAt = -1e9;
    let lastPointerDownType = '';
    let lastTouchStartAt = -1e9;
    const recentRoundRects = [];
    const offscreenLabels = new WeakMap();
    const offscreenRoundRects = new WeakMap();
    const row = {
      count: 0,
      lastRole: -1,
      firstLeft: 0,
      lastRight: 0,
      centerY: 0,
      lastPill: null,
      gap: 0,
      time: -1e9,
    };

    const parseFontSize = (font) => {
      const match = /(\d+(?:\.\d+)?)px/.exec(String(font || ''));
      const size = match ? Number(match[1]) : 14;
      return Number.isFinite(size) && size > 0 ? size : 14;
    };
    const transformPoint = (m, x, y) => ({
      x: m.a * x + m.c * y + m.e,
      y: m.b * x + m.d * y + m.f,
    });
    const getMatrix = (ctx) => (
      typeof ctx.getTransform === 'function'
        ? ctx.getTransform()
        : { a: 1, b: 0, c: 0, d: 1, e: 0, f: 0 }
    );
    const measureTextBox = (ctx, text, x, y, fontSize) => {
      const m = getMatrix(ctx);
      const scaleX = Math.max(0.01, Math.hypot(m.a, m.b));
      const scaleY = Math.max(0.01, Math.hypot(m.c, m.d));
      const metrics = typeof ctx.measureText === 'function' ? ctx.measureText(text) : null;
      const width = Number.isFinite(metrics?.width) ? metrics.width : text.length * fontSize * 0.6;
      let leftLocal = x;
      if (ctx.textAlign === 'center') leftLocal = x - width / 2;
      else if (ctx.textAlign === 'right' || ctx.textAlign === 'end') leftLocal = x - width;
      const rightLocal = leftLocal + width;
      const ascent = Number.isFinite(metrics?.actualBoundingBoxAscent) && metrics.actualBoundingBoxAscent > 0
        ? metrics.actualBoundingBoxAscent
        : fontSize * 0.75;
      const descent = Number.isFinite(metrics?.actualBoundingBoxDescent) && metrics.actualBoundingBoxDescent >= 0
        ? metrics.actualBoundingBoxDescent
        : fontSize * 0.25;
      let topLocal = y - ascent;
      let bottomLocal = y + descent;
      if (ctx.textBaseline === 'top' || ctx.textBaseline === 'hanging') {
        topLocal = y;
        bottomLocal = y + ascent + descent;
      } else if (ctx.textBaseline === 'middle') {
        const half = (ascent + descent) / 2;
        topLocal = y - half;
        bottomLocal = y + half;
      } else if (ctx.textBaseline === 'bottom') {
        topLocal = y - ascent - descent;
        bottomLocal = y;
      }
      const p0 = transformPoint(m, leftLocal, topLocal);
      const p1 = transformPoint(m, rightLocal, bottomLocal);
      const left = Math.min(p0.x, p1.x);
      const right = Math.max(p0.x, p1.x);
      const top = Math.min(p0.y, p1.y);
      const bottom = Math.max(p0.y, p1.y);
      return {
        left,
        top,
        right,
        bottom,
        width: right - left,
        height: bottom - top,
        cx: (left + right) / 2,
        cy: (top + bottom) / 2,
        scaleX,
        scaleY,
      };
    };

    const drawRoundedPath = (ctx, x, y, w, h, r) => {
      const radius = Math.max(0, Math.min(r, w / 2, h / 2));
      ctx.beginPath();
      if (typeof ctx.roundRect === 'function') {
        ctx.roundRect(x, y, w, h, radius);
      } else {
        ctx.moveTo(x + radius, y);
        ctx.lineTo(x + w - radius, y);
        ctx.quadraticCurveTo(x + w, y, x + w, y + radius);
        ctx.lineTo(x + w, y + h - radius);
        ctx.quadraticCurveTo(x + w, y + h, x + w - radius, y + h);
        ctx.lineTo(x + radius, y + h);
        ctx.quadraticCurveTo(x, y + h, x, y + h - radius);
        ctx.lineTo(x, y + radius);
        ctx.quadraticCurveTo(x, y, x + radius, y);
        ctx.closePath();
      }
    };

    const isTouchEvent = (event) => (
      event.type === 'touchstart' || event.type === 'touchend' || event.pointerType === 'touch'
    );

    const hitTest = (x, y, touch = false) => {
      const rect = touch ? (activePillRect || activeBoxRect) : activeBoxRect;
      if (!rect) return false;
      if (performance.now() - rect.time > 500) return false;
      const padX = touch ? Math.max(2, (rect.bottom - rect.top) * 0.15) : 0;
      const padY = touch ? Math.max(4, (rect.bottom - rect.top) * 0.25) : 0;
      return x >= rect.left - padX && x <= rect.right + padX &&
        y >= rect.top - padY && y <= rect.bottom + padY;
    };

    const findEnclosingPill = (textBox, scale, now, blitRect) => {
      const minH = Math.max(10, 14 * scale);
      const maxH = Math.max(36, 42 * scale);
      for (let i = recentRoundRects.length - 1; i >= 0; --i) {
        const rect = recentRoundRects[i];
        if (now - rect.time > 35) break;
        if (rect.height < minH || rect.height > maxH) continue;
        if (textBox.cx >= rect.left && textBox.cx <= rect.right &&
            textBox.cy >= rect.top && textBox.cy <= rect.bottom) {
          return rect;
        }
      }
      if (blitRect && blitRect.height >= minH && blitRect.height <= maxH &&
          blitRect.width >= textBox.width + 12 * scale &&
          textBox.cx >= blitRect.left && textBox.cx <= blitRect.right &&
          textBox.cy >= blitRect.top && textBox.cy <= blitRect.bottom) {
        return blitRect;
      }
      return null;
    };

    const drawSuperCraftPill = (ctx, pillRect, textBox, scale, now, whisperText) => {
      const labelText = resolveLabel(whisperText);
      let u;
      let pillTop;
      let pillHeight;
      let pillRadius;
      let pillLeft;
      if (pillRect) {
        pillHeight = pillRect.height;
        u = Math.max(0.25, pillHeight / 24);
        pillTop = pillRect.top;
        pillRadius = pillRect.radius > 0 ? pillRect.radius : 3 * u;
        const gap = row.gap > 0 ? row.gap : 8 * u;
        pillLeft = pillRect.right + gap;
      } else {
        u = Math.max(0.25, scale);
        pillHeight = 24 * u;
        pillTop = textBox.cy - pillHeight / 2;
        pillRadius = 3 * u;
        const gap = 8 * u;
        pillLeft = textBox.right + 6 * u + gap;
      }

      const alpha = Number.isFinite(ctx.globalAlpha) ? Math.max(0, Math.min(1, ctx.globalAlpha)) : 1;
      if (alpha <= 0.01) return;

      reentrant = true;
      try {
        const target = superCraftEnabled ? 1 : 0;
        if (!checkAnimInit) {
          checkProgress = target;
          checkAnimInit = true;
        } else {
          const dt = Math.max(0, Math.min(250, now - lastAnimAt));
          const decay = Math.exp(-0.030649537425959442 * dt);
          checkProgress += (target - checkProgress) * (1 - decay);
          if (Math.abs(target - checkProgress) < 0.0005) checkProgress = target;
        }
        lastAnimAt = now;

        ctx.save();
        ctx.setTransform(1, 0, 0, 1, 0, 0);
        const fontSize = 14 * u;
        ctx.font = `700 ${fontSize}px Game, Microsoft YaHei, sans-serif`;
        const measured = typeof ctx.measureText === 'function' ? ctx.measureText(labelText) : null;
        const labelWidth = Number.isFinite(measured?.width) ? measured.width : labelText.length * fontSize * 0.58;
        const padLeft = 4 * u;
        const boxOuter = 16 * u;
        const textGap = 4.5 * u;
        const padRight = 6 * u;
        const pillWidth = padLeft + boxOuter + textGap + labelWidth + padRight;

        if (pillLeft + pillWidth > ctx.canvas.width - 2 * u) {
          const wrapGap = row.gap > 0 ? row.gap : 6 * u;
          const wrappedLeft = row.firstLeft > 0 ? row.firstLeft : Math.max(2 * u, ctx.canvas.width - pillWidth - 2 * u);
          const wrappedTop = pillTop - pillHeight - wrapGap;
          if (wrappedTop < 2 * u || wrappedLeft + pillWidth > ctx.canvas.width - 2 * u) {
            ctx.restore();
            return;
          }
          pillLeft = wrappedLeft;
          pillTop = wrappedTop;
        }

        // Native f2224 checkbox: 25x25 square with lineWidth=4 (total 29 units),
        // #666666 background, #333333 stroke, and 20*progress #dddddd center square.
        // Only the checkbox square itself is interactive (no pill hover highlight).
        const cbScale = boxOuter / 29;
        const boxCx = pillLeft + padLeft + boxOuter / 2;
        const boxCy = pillTop + pillHeight / 2;
        const halfBox = 12.5 * cbScale;
        activePillRect = {
          left: pillLeft,
          top: pillTop,
          right: pillLeft + pillWidth,
          bottom: pillTop + pillHeight,
          time: now,
        };
        activeBoxRect = {
          left: boxCx - halfBox,
          top: boxCy - halfBox,
          right: boxCx + halfBox,
          bottom: boxCy + halfBox,
          time: now,
        };

        // Keep cursor in sync with checkbox hover (WASM resets cursor on canvas).
        if (ctx.canvas.style) {
          const overBox = pointerOnCanvas &&
            pointerX >= activeBoxRect.left && pointerX <= activeBoxRect.right &&
            pointerY >= activeBoxRect.top && pointerY <= activeBoxRect.bottom;
          if (overBox) {
            ctx.canvas.style.cursor = 'pointer';
            cursorForced = true;
          } else if (cursorForced) {
            if (ctx.canvas.style.cursor === 'pointer') ctx.canvas.style.cursor = 'default';
            cursorForced = false;
          }
        }

        // Static pill background matching native Local / Squad / Guild / Whisper.
        ctx.globalAlpha = alpha;
        drawRoundedPath(ctx, pillLeft, pillTop, pillWidth, pillHeight, pillRadius);
        ctx.fillStyle = 'rgba(0, 0, 0, 0.30)';
        ctx.fill();

        // Native f2224 square checkbox with smooth center-scale transition.
        ctx.beginPath();
        if (typeof ctx.rect === 'function') {
          ctx.rect(boxCx - halfBox, boxCy - halfBox, 25 * cbScale, 25 * cbScale);
        } else {
          drawRoundedPath(ctx, boxCx - halfBox, boxCy - halfBox, 25 * cbScale, 25 * cbScale, 0);
        }
        ctx.fillStyle = '#666666';
        ctx.fill();
        ctx.lineWidth = 4 * cbScale;
        ctx.lineJoin = 'round';
        ctx.strokeStyle = '#333333';
        ctx.stroke();
        const inner = 20 * cbScale * checkProgress;
        if (inner > 0.25) {
          ctx.fillStyle = '#dddddd';
          if (typeof ctx.fillRect === 'function') {
            ctx.fillRect(boxCx - inner / 2, boxCy - inner / 2, inner, inner);
          } else {
            drawRoundedPath(ctx, boxCx - inner / 2, boxCy - inner / 2, inner, inner, 0);
            ctx.fill();
          }
        }

        // Label in Super rarity green with pure black outline (matching f401/f5306).
        const textX = pillLeft + padLeft + boxOuter + textGap;
        const textY = pillTop + pillHeight / 2 + 0.5 * u;
        ctx.textAlign = 'left';
        ctx.textBaseline = 'middle';
        ctx.lineJoin = 'round';
        ctx.miterLimit = 2;
        ctx.lineWidth = Math.max(1.5, Math.trunc(fontSize * 0.24));
        ctx.strokeStyle = '#000000';
        ctx.strokeText(labelText, textX, textY);
        ctx.fillStyle = '#2bffa3';
        ctx.fillText(labelText, textX, textY);
        ctx.restore();
      } finally {
        reentrant = false;
      }
    };

    const onChannelDrawn = (ctx, role, text, textBox, scale, blitRect = null) => {
      const canvas = ctx.canvas;
      if (!canvas || canvas.id !== 'canvas') return;
      if (textBox.cy < 0 || textBox.left > canvas.width * 0.95) return;
      const now = performance.now();
      const pillRect = findEnclosingPill(textBox, scale, now, blitRect);
      const cy = pillRect ? (pillRect.top + pillRect.bottom) / 2 : textBox.cy;
      const left = pillRect ? pillRect.left : textBox.left;
      const right = pillRect ? pillRect.right : textBox.right;

      if (role === 0) {
        row.count = 1;
        row.lastRole = 0;
        row.firstLeft = left;
        row.lastRight = right;
        row.centerY = cy;
        row.lastPill = pillRect;
        row.gap = 0;
        row.time = now;
        return;
      }

      const aligned = row.count > 0 &&
        now - row.time <= 45 &&
        role > row.lastRole &&
        Math.abs(cy - row.centerY) <= Math.max(10, 14 * scale) &&
        left >= row.lastRight - Math.max(8, 10 * scale) &&
        left - row.lastRight <= Math.max(80, 140 * scale);
      if (!aligned) return;

      if (pillRect && row.lastPill) {
        const measuredGap = pillRect.left - row.lastPill.right;
        if (measuredGap > 0 && measuredGap < 36 * scale) row.gap = measuredGap;
      }
      row.count += 1;
      row.lastRole = role;
      row.lastRight = right;
      row.lastPill = pillRect;
      row.time = now;

      if (role === 3 && row.count >= 3) {
        void ensureSynced();
        drawSuperCraftPill(ctx, pillRect, textBox, scale, now, text);
      }
    };

    const patchContextPrototype = (proto) => {
      if (!proto) return;
      const origFillText = proto.fillText;
      if (typeof origFillText === 'function') {
        proto.fillText = function (text, x, y, ...rest) {
          const result = origFillText.call(this, text, x, y, ...rest);
          if (reentrant || !this.canvas) return result;
          const trimmed = String(text ?? '').trim();
          const role = channelRoles.get(trimmed);
          if (this.canvas.id === 'canvas') {
            if (role !== undefined) {
              const fontSize = parseFontSize(this.font);
              const box = measureTextBox(this, trimmed, x, y, fontSize);
              const scale = box.scaleY * (fontSize / 14);
              onChannelDrawn(this, role, trimmed, box, scale);
            }
          } else {
            const fontSize = parseFontSize(this.font);
            const box = measureTextBox(this, trimmed, x, y, fontSize);
            let entries = offscreenLabels.get(this.canvas);
            if (entries) {
              if (this.canvas.width <= 256 && this.canvas.height <= 64) {
                entries.length = 0;
              } else {
                for (let i = entries.length - 1; i >= 0; --i) {
                  const prev = entries[i];
                  if (prev.cx >= box.left - 2 && prev.cx <= box.right + 2 &&
                      prev.cy >= box.top - 2 && prev.cy <= box.bottom + 2) {
                    entries.splice(i, 1);
                  }
                }
              }
            }
            if (role !== undefined) {
              if (!entries) {
                entries = [];
                offscreenLabels.set(this.canvas, entries);
              }
              let attachedPill = null;
              const offRects = offscreenRoundRects.get(this.canvas);
              if (offRects) {
                const minH = Math.max(10, 14 * box.scaleY * (fontSize / 14));
                const maxH = Math.max(36, 42 * box.scaleY * (fontSize / 14));
                for (let i = offRects.length - 1; i >= 0; --i) {
                  const r = offRects[i];
                  if (r.height < minH || r.height > maxH) continue;
                  if (box.cx >= r.left && box.cx <= r.right && box.cy >= r.top && box.cy <= r.bottom) {
                    attachedPill = r;
                    break;
                  }
                }
              }
              entries.push({
                role,
                text: trimmed,
                left: box.left,
                top: box.top,
                right: box.right,
                bottom: box.bottom,
                cx: box.cx,
                cy: box.cy,
                fontSize,
                scaleX: box.scaleX,
                scaleY: box.scaleY,
                pill: attachedPill,
              });
              if (entries.length > 64) entries.shift();
            } else if (entries && entries.length === 0) {
              offscreenLabels.delete(this.canvas);
            }
          }
          return result;
        };
      }

      const origClearRect = proto.clearRect;
      if (typeof origClearRect === 'function') {
        proto.clearRect = function (x, y, w, h) {
          const result = origClearRect.call(this, x, y, w, h);
          if (reentrant || !this.canvas) return result;
          if (this.canvas.id === 'canvas') {
            if (w >= this.canvas.width * 0.9 && h >= this.canvas.height * 0.9) {
              recentRoundRects.length = 0;
              row.count = 0;
            }
          } else {
            const full = w >= this.canvas.width * 0.9 && h >= this.canvas.height * 0.9;
            if (full) {
              offscreenLabels.delete(this.canvas);
              offscreenRoundRects.delete(this.canvas);
            } else {
              const entries = offscreenLabels.get(this.canvas);
              if (entries) {
                const m = getMatrix(this);
                const p0 = transformPoint(m, x, y);
                const p1 = transformPoint(m, x + w, y + h);
                const left = Math.min(p0.x, p1.x);
                const right = Math.max(p0.x, p1.x);
                const top = Math.min(p0.y, p1.y);
                const bottom = Math.max(p0.y, p1.y);
                for (let i = entries.length - 1; i >= 0; --i) {
                  const item = entries[i];
                  if (item.cx >= left && item.cx <= right && item.cy >= top && item.cy <= bottom) {
                    entries.splice(i, 1);
                  }
                }
                if (entries.length === 0) offscreenLabels.delete(this.canvas);
              }
            }
          }
          return result;
        };
      }

      const origRoundRect = proto.roundRect;
      if (typeof origRoundRect === 'function') {
        proto.roundRect = function (x, y, w, h, radii) {
          const result = origRoundRect.call(this, x, y, w, h, radii);
          if (reentrant || !this.canvas) return result;
          const m = getMatrix(this);
          const p0 = transformPoint(m, x, y);
          const p1 = transformPoint(m, x + w, y + h);
          const left = Math.min(p0.x, p1.x);
          const right = Math.max(p0.x, p1.x);
          const top = Math.min(p0.y, p1.y);
          const bottom = Math.max(p0.y, p1.y);
          const width = right - left;
          const height = bottom - top;
          if (height >= 10 && height <= 120 && width >= 20 && width <= 480) {
            const rawRadius = Array.isArray(radii) ? Number(radii[0]) : Number(radii);
            const scaleY = Math.max(0.01, Math.hypot(m.c, m.d));
            const record = {
              left,
              top,
              right,
              bottom,
              width,
              height,
              radius: Number.isFinite(rawRadius) && rawRadius > 0 ? rawRadius * scaleY : 0,
              time: performance.now(),
            };
            if (this.canvas.id === 'canvas') {
              recentRoundRects.push(record);
              if (recentRoundRects.length > 32) recentRoundRects.shift();
            } else {
              let list = offscreenRoundRects.get(this.canvas);
              if (!list) {
                list = [];
                offscreenRoundRects.set(this.canvas, list);
              }
              list.push(record);
              if (list.length > 32) list.shift();
            }
          }
          return result;
        };
      }
    };

    patchContextPrototype(CanvasRenderingContext2D.prototype);
    if (typeof OffscreenCanvasRenderingContext2D !== 'undefined') {
      patchContextPrototype(OffscreenCanvasRenderingContext2D.prototype);
    }

    const origDrawImage = CanvasRenderingContext2D.prototype.drawImage;
    if (typeof origDrawImage === 'function') {
      CanvasRenderingContext2D.prototype.drawImage = function (...args) {
        const result = origDrawImage.apply(this, args);
        if (reentrant || this.canvas?.id !== 'canvas') return result;
        const source = args[0];
        const entries = source ? offscreenLabels.get(source) : undefined;
        if (!entries || entries.length === 0) return result;
        const srcWidth = Number(source.width) || 0;
        const srcHeight = Number(source.height) || 0;
        if (srcWidth <= 0 || srcHeight <= 0) return result;

        let sx = 0;
        let sy = 0;
        let sw = srcWidth;
        let sh = srcHeight;
        let dx;
        let dy;
        let dw;
        let dh;
        if (args.length === 3) {
          dx = args[1];
          dy = args[2];
          dw = srcWidth;
          dh = srcHeight;
        } else if (args.length === 5) {
          dx = args[1];
          dy = args[2];
          dw = args[3];
          dh = args[4];
        } else if (args.length >= 9) {
          sx = args[1];
          sy = args[2];
          sw = args[3];
          sh = args[4];
          dx = args[5];
          dy = args[6];
          dw = args[7];
          dh = args[8];
        } else {
          return result;
        }
        if (!(sw > 0 && sh > 0 && dw > 0 && dh > 0)) return result;

        const matchedList = [];
        for (let i = 0; i < entries.length; ++i) {
          const entry = entries[i];
          if (entry.cx < sx - 4 || entry.cx > sx + sw + 4 ||
              entry.cy < sy - 4 || entry.cy > sy + sh + 4) continue;
          matchedList.push(entry);
        }
        if (matchedList.length === 0) return result;
        if (matchedList.length === 1 && args.length >= 9) {
          const entry = matchedList[0];
          const ew = Math.max(1, entry.right - entry.left);
          const eh = Math.max(1, entry.bottom - entry.top);
          if (sw > ew * 4 + 48 || sh > eh * 4 + 48) return result;
        }

        const m = getMatrix(this);
        const rx = dw / sw;
        const ry = dh / sh;
        const blitP0 = transformPoint(m, dx, dy);
        const blitP1 = transformPoint(m, dx + dw, dy + dh);
        const bLeft = Math.min(blitP0.x, blitP1.x);
        const bRight = Math.max(blitP0.x, blitP1.x);
        const bTop = Math.min(blitP0.y, blitP1.y);
        const bBottom = Math.max(blitP0.y, blitP1.y);
        const blitRect = matchedList.length === 1 ? {
          left: bLeft,
          top: bTop,
          right: bRight,
          bottom: bBottom,
          width: bRight - bLeft,
          height: bBottom - bTop,
          radius: 0,
        } : null;

        for (let i = 0; i < matchedList.length; ++i) {
          const matched = matchedList[i];
          const textP0 = transformPoint(m, dx + (matched.left - sx) * rx, dy + (matched.top - sy) * ry);
          const textP1 = transformPoint(m, dx + (matched.right - sx) * rx, dy + (matched.bottom - sy) * ry);
          const tLeft = Math.min(textP0.x, textP1.x);
          const tRight = Math.max(textP0.x, textP1.x);
          const tTop = Math.min(textP0.y, textP1.y);
          const tBottom = Math.max(textP0.y, textP1.y);
          const textBox = {
            left: tLeft,
            top: tTop,
            right: tRight,
            bottom: tBottom,
            width: tRight - tLeft,
            height: tBottom - tTop,
            cx: (tLeft + tRight) / 2,
            cy: (tTop + tBottom) / 2,
          };
          let mappedPill = blitRect;
          if (matched.pill) {
            const p0 = transformPoint(m, dx + (matched.pill.left - sx) * rx, dy + (matched.pill.top - sy) * ry);
            const p1 = transformPoint(m, dx + (matched.pill.right - sx) * rx, dy + (matched.pill.bottom - sy) * ry);
            const pLeft = Math.min(p0.x, p1.x);
            const pRight = Math.max(p0.x, p1.x);
            const pTop = Math.min(p0.y, p1.y);
            const pBottom = Math.max(p0.y, p1.y);
            mappedPill = {
              left: pLeft,
              top: pTop,
              right: pRight,
              bottom: pBottom,
              width: pRight - pLeft,
              height: pBottom - pTop,
              radius: matched.pill.radius * Math.hypot(m.c, m.d) * ry,
            };
          }
          const scale = Math.max(0.01, Math.hypot(m.c, m.d) * ry * matched.scaleY * (matched.fontSize / 14));
          onChannelDrawn(this, matched.role, matched.text, textBox, scale, mappedPill);
        }
        return result;
      };
    }

    const eventToCanvasPoint = (event) => {
      const canvas = document.getElementById('canvas');
      if (!canvas) return null;
      const touch = event.changedTouches?.[0] ?? event.touches?.[0];
      const clientX = event.clientX ?? touch?.clientX;
      const clientY = event.clientY ?? touch?.clientY;
      if (!Number.isFinite(clientX) || !Number.isFinite(clientY)) return null;
      const rect = typeof canvas.getBoundingClientRect === 'function' ? canvas.getBoundingClientRect() : null;
      if (!rect || !rect.width || !rect.height) return null;
      return {
        canvas,
        x: (clientX - rect.left) * canvas.width / rect.width,
        y: (clientY - rect.top) * canvas.height / rect.height,
      };
    };

    const handleMove = (event) => {
      const pt = eventToCanvasPoint(event);
      if (!pt) {
        pointerOnCanvas = false;
        return;
      }
      pointerOnCanvas = true;
      pointerX = pt.x;
      pointerY = pt.y;
      const over = hitTest(pt.x, pt.y);
      if (over) {
        if (pt.canvas.style) pt.canvas.style.cursor = 'pointer';
        cursorForced = true;
      } else if (cursorForced) {
        if (pt.canvas.style && pt.canvas.style.cursor === 'pointer') pt.canvas.style.cursor = '';
        cursorForced = false;
      }
    };

    const handlePress = (event) => {
      const pt = eventToCanvasPoint(event);
      if (!pt) return;
      const now = performance.now();
      const touch = isTouchEvent(event);
      const recentTouch = now - lastTouchStartAt <= 500 ||
        (lastPointerDownType === 'touch' && now - lastPointerDownAt <= 500);
      const useTouchHitbox = touch ||
        (recentTouch && (event.type === 'mousedown' || event.type === 'mouseup' || event.type === 'click'));
      if (!hitTest(pt.x, pt.y, useTouchHitbox)) return;

      const isPrimary = event.type === 'touchstart' || event.button === undefined || event.button === 0;
      if (isPrimary) {
        if (event.type === 'pointerdown') {
          const duplicateTouch = touch && now - lastTouchStartAt <= 80;
          lastPointerDownAt = now;
          lastPointerDownType = event.pointerType || 'mouse';
          if (!duplicateTouch) togglePreference();
        } else if (event.type === 'touchstart') {
          const duplicatePointer = lastPointerDownType === 'touch' && now - lastPointerDownAt <= 80;
          lastTouchStartAt = now;
          if (!duplicatePointer) togglePreference();
        } else if (event.type === 'mousedown' &&
            now - lastPointerDownAt > 500 && now - lastTouchStartAt > 500) {
          lastPointerDownAt = now;
          lastPointerDownType = 'mouse';
          togglePreference();
        }
      }
      if (typeof event.preventDefault === 'function') event.preventDefault();
      if (typeof event.stopImmediatePropagation === 'function') event.stopImmediatePropagation();
    };

    if (typeof window.addEventListener === 'function') {
      window.addEventListener('pointermove', handleMove, { capture: true, passive: true });
      window.addEventListener('mousemove', handleMove, { capture: true, passive: true });
      window.addEventListener('blur', () => { pointerOnCanvas = false; }, { passive: true });
      for (const type of [
        'pointerdown', 'pointerup', 'pointercancel',
        'mousedown', 'mouseup', 'click',
        'touchstart', 'touchend',
      ]) {
        window.addEventListener(type, handlePress, { capture: true, passive: false });
      }
    }

    void ensureSynced();
    Object.defineProperty(window, '__worldSuperCraftChatToggle', {
      value: Object.freeze({
        isEnabled: () => superCraftEnabled,
        getBoxRect: () => (activeBoxRect ? { ...activeBoxRect } : null),
        getRect: () => (activePillRect ? { ...activePillRect } : null),
      }),
      configurable: false,
    });
  }
  installSuperCraftChatToggle();

  // Guild UI enhancer:
  // 1. Replaces native UI/Guild/Leader text on Officer rows with localized "(Officer)"
  //    across all 7 client languages while preserving exact native layout/outline/scroll.
  // 2. Replaces native UI/Guild/Members count with the real total out of 200 and draws
  //    native-styled "◀ 1/2 ▶" pagination controls when totalMembers > 100.
  function installGuildUiEnhancer() {
    if (typeof CanvasRenderingContext2D === 'undefined') return;
    const tokenPattern = /^[0-9a-f]{64}$/;
    const initialUrlToken = local.searchParams.get('token');
    let tabToken = typeof initialUrlToken === 'string' && tokenPattern.test(initialUrlToken)
      ? initialUrlToken
      : '';
    const readToken = () => {
      if (tabToken) return tabToken;
      try {
        const value = window.localStorage?.getItem('cp6_player_id');
        if (typeof value === 'string' && tokenPattern.test(value)) {
          tabToken = value;
          return tabToken;
        }
      } catch {}
      return '';
    };

    const leaderToOfficer = new Map([
      ['(Leader)', { officer: '(Officer)', lang: 'en_US' }],
      ['（会长）', { officer: '（官员）', lang: 'zh_CN' }],
      ['(公會會長)', { officer: '(公會官員)', lang: 'zh_TW' }],
      ['（リーダー）', { officer: '（オフィサー）', lang: 'ja_JP' }],
      ['(Líder)', { officer: '(Oficial)', lang: 'pt_BR' }],
      ['(Лидер)', { officer: '(Офицер)', lang: 'ru_RU' }],
      ['(Thủ Lĩnh)', { officer: '(Sĩ Quan)', lang: 'vi_VN' }],
    ]);
    const officerButtonLabelByLang = new Map([
      ['en_US', 'Officer'],
      ['zh_CN', '官员'],
      ['zh_TW', '官員'],
      ['ja_JP', '役員'],
      ['pt_BR', 'Oficial'],
      ['ru_RU', 'Офицер'],
      ['vi_VN', 'Sĩ Quan'],
    ]);
    let activeGuildLang = 'en_US';
    const leaderLabels = [...leaderToOfficer.keys()];
    const memberHeaderPatterns = [
      { lang: 'en_US', re: /^Members? \(\d+\)$/, format: (n, max) => `Members (${n}/${max})` },
      { lang: 'zh_CN', re: /^共有\d+个成员$/, format: (n, max) => `共有${n}/${max}个成员` },
      { lang: 'zh_TW', re: /^成員數量 \(\d+\)$/, format: (n, max) => `成員數量 (${n}/${max})` },
      { lang: 'ja_JP', re: /^メンバー（\d+）$/, format: (n, max) => `メンバー（${n}/${max}）` },
      { lang: 'pt_BR', re: /^Membros \(\d+\)$/, format: (n, max) => `Membros (${n}/${max})` },
      { lang: 'ru_RU', re: /^Участник(?:и)? \(\d+\)$/, format: (n, max) => `Участники (${n}/${max})` },
      { lang: 'vi_VN', re: /^Thành viên \(\d+\)$/, format: (n, max) => `Thành viên (${n}/${max})` },
    ];

    const leaveButtonLabels = new Set([
      'Leave',
      '离开',
      '退出',
      '脱退',
      'Sair',
      'Покинуть',
      'Rời',
    ]);
    const guildSlashCommandRe = /^\/(officer|officers|promote|demote|gkick|guild-page)(?:\s|$)/i;

    const matchMembersHeader = (text) => {
      for (let i = 0; i < memberHeaderPatterns.length; ++i) {
        if (memberHeaderPatterns[i].re.test(text)) return memberHeaderPatterns[i];
      }
      return null;
    };

    const matchLeaderSuffix = (text) => {
      for (let i = 0; i < leaderLabels.length; ++i) {
        const label = leaderLabels[i];
        if (text.endsWith(label)) {
          const info = leaderToOfficer.get(label);
          return {
            prefix: text.slice(0, text.length - label.length).trim(),
            leaderLabel: label,
            officerLabel: info.officer,
            lang: info.lang,
          };
        }
      }
      return null;
    };

    let guildState = {
      inGuild: false,
      name: '',
      tag: '',
      leaderName: '',
      totalMembers: 0,
      maxMembers: 200,
      page: 0,
      pageCount: 1,
      pageSize: 100,
      officerCount: 0,
      maxOfficers: 10,
      isLeader: false,
      isOfficer: false,
      officerNames: [],
      memberNames: [],
    };
    let officerNameSet = new Set();
    let memberNameMap = new Map();
    let leaderNameLower = '';
    let lastFetchAt = 0;
    let fetchInFlight = false;
    let pagePostInFlight = false;
    let officerPostInFlight = false;

    const applyGuildState = (data) => {
      if (!data || typeof data !== 'object') return;
      guildState = {
        inGuild: Boolean(data.inGuild),
        name: String(data.name || ''),
        tag: String(data.tag || ''),
        leaderName: String(data.leaderName || ''),
        totalMembers: Number(data.totalMembers) || 0,
        maxMembers: Number(data.maxMembers) || 200,
        page: Number(data.page) || 0,
        pageCount: Math.max(1, Number(data.pageCount) || 1),
        pageSize: Number(data.pageSize) || 100,
        officerCount: Number(data.officerCount) || 0,
        maxOfficers: Number(data.maxOfficers) || 10,
        isLeader: Boolean(data.isLeader),
        isOfficer: Boolean(data.isOfficer),
        officerNames: Array.isArray(data.officerNames) ? data.officerNames.map(String) : [],
        memberNames: Array.isArray(data.memberNames) ? data.memberNames.map(String) : [],
      };
      officerNameSet = new Set(guildState.officerNames.map((n) => n.toLowerCase()));
      memberNameMap = new Map();
      for (const n of guildState.memberNames) {
        if (n) memberNameMap.set(n.toLowerCase(), n);
      }
      if (guildState.leaderName) memberNameMap.set(guildState.leaderName.toLowerCase(), guildState.leaderName);
      for (const n of guildState.officerNames) {
        if (n) memberNameMap.set(n.toLowerCase(), n);
      }
      leaderNameLower = guildState.leaderName.toLowerCase();
    };

    async function refreshGuildState(force = false) {
      if (fetchInFlight || typeof window.fetch !== 'function') return;
      const now = performance.now();
      if (!force && now - lastFetchAt < 1500) return;
      const token = readToken();
      if (!token) return;
      lastFetchAt = now;
      fetchInFlight = true;
      try {
        const resp = await window.fetch('/world/accounts/guild-ui', {
          headers: { Authorization: 'Bearer ' + token },
          cache: 'no-store',
          credentials: 'omit',
          referrerPolicy: 'no-referrer',
        });
        if (resp.ok) applyGuildState(await resp.json());
      } catch {}
      finally {
        fetchInFlight = false;
      }
    }

    let pendingGuildPage = null;
    async function requestGuildPage(targetPage) {
      if (typeof window.fetch !== 'function') return;
      const token = readToken();
      if (!token) return;
      const clamped = Math.max(0, Math.min(guildState.pageCount - 1, targetPage));
      if (clamped === guildState.page && pendingGuildPage === null) return;
      if (pagePostInFlight) {
        pendingGuildPage = clamped;
        return;
      }
      pagePostInFlight = true;
      const prevPage = guildState.page;
      guildState = { ...guildState, page: clamped };
      try {
        const resp = await window.fetch('/world/accounts/guild-ui', {
          method: 'POST',
          headers: {
            Authorization: 'Bearer ' + token,
            'Content-Type': 'application/json',
          },
          body: JSON.stringify({ page: clamped }),
          cache: 'no-store',
          credentials: 'omit',
          referrerPolicy: 'no-referrer',
        });
        if (resp.ok) {
          applyGuildState(await resp.json());
        } else {
          guildState = { ...guildState, page: prevPage };
        }
      } catch {
        guildState = { ...guildState, page: prevPage };
      } finally {
        pagePostInFlight = false;
        lastFetchAt = performance.now();
        if (pendingGuildPage !== null) {
          const nextPage = pendingGuildPage;
          pendingGuildPage = null;
          if (nextPage !== guildState.page) void requestGuildPage(nextPage);
        }
      }
    }

    async function requestSetOfficer(targetName, promote) {
      if (officerPostInFlight || typeof window.fetch !== 'function' || !targetName) return;
      const token = readToken();
      if (!token) return;
      officerPostInFlight = true;
      const lower = targetName.toLowerCase();
      const prevOfficers = [...guildState.officerNames];
      const nextOfficers = promote
        ? (officerNameSet.has(lower) ? prevOfficers : [...prevOfficers, targetName])
        : prevOfficers.filter((n) => n.toLowerCase() !== lower);
      applyGuildState({
        ...guildState,
        officerNames: nextOfficers,
        officerCount: nextOfficers.length,
      });
      try {
        const resp = await window.fetch('/world/accounts/guild-ui', {
          method: 'POST',
          headers: {
            Authorization: 'Bearer ' + token,
            'Content-Type': 'application/json',
          },
          body: JSON.stringify({ action: 'set-officer', name: targetName, officer: Boolean(promote) }),
          cache: 'no-store',
          credentials: 'omit',
          referrerPolicy: 'no-referrer',
        });
        if (resp.ok) {
          applyGuildState(await resp.json());
        } else {
          applyGuildState({
            ...guildState,
            officerNames: prevOfficers,
            officerCount: prevOfficers.length,
          });
        }
      } catch {
        applyGuildState({
          ...guildState,
          officerNames: prevOfficers,
          officerCount: prevOfficers.length,
        });
      } finally {
        officerPostInFlight = false;
        lastFetchAt = performance.now();
      }
    }

    async function requestGuildCommand(command) {
      if (typeof window.fetch !== 'function' || !command) return;
      const token = readToken();
      if (!token) return;
      try {
        const resp = await window.fetch('/world/accounts/guild-ui', {
          method: 'POST',
          headers: {
            Authorization: 'Bearer ' + token,
            'Content-Type': 'application/json',
          },
          body: JSON.stringify({ action: 'command', command }),
          cache: 'no-store',
          credentials: 'omit',
          referrerPolicy: 'no-referrer',
        });
        if (resp.ok) applyGuildState(await resp.json());
      } catch {}
    }

    let reentrant = false;
    let pointerX = -1;
    let pointerY = -1;
    let pointerOnCanvas = false;
    let cursorForced = false;
    let prevBtnRect = null;
    let nextBtnRect = null;
    let officerBtnRects = [];
    let lastGuildHeader = null;
    let lastScrollBox = null;
    let lastScrollClip = null;
    let lastLeaderColOffset = null;
    let lastKickBtn = null;
    let lastKickStroke = null;
    let lastKickFont = null;
    const kickButtonLabels = new Set([
      'Kick', '踢出', '踢', '踢除', '追放', '추방', 'Expulsar', 'Exclure', 'Выгнать', 'Rauswerfen',
    ]);
    let lastFooterHeader = null;
    let lastPointerDownAt = -1e9;
    let lastPressAt = -1e9;
    const recentRowNames = [];
    const frameMemberRows = [];
    const offscreenTexts = new WeakMap();
    const offscreenRowNames = new WeakMap();

    const parseRgb = (color) => {
      const s = String(color || '').trim().toLowerCase();
      if (s.startsWith('#')) {
        let hex = s.slice(1);
        if (hex.length === 3) hex = hex[0] + hex[0] + hex[1] + hex[1] + hex[2] + hex[2];
        if (hex.length >= 6) {
          return [
            parseInt(hex.slice(0, 2), 16),
            parseInt(hex.slice(2, 4), 16),
            parseInt(hex.slice(4, 6), 16),
          ];
        }
      }
      const m = /^rgba?\(\s*([0-9.]+)\s*,\s*([0-9.]+)\s*,\s*([0-9.]+)/.exec(s);
      if (m) return [Number(m[1]), Number(m[2]), Number(m[3])];
      return null;
    };
    const isGuildScrollboxColor = (color) => {
      const rgb = parseRgb(color);
      if (!rgb) return false;
      const [r, g, b] = rgb;
      return r <= 48 && g >= 140 && g <= 195 && b >= 140 && b <= 195 && Math.abs(g - b) <= 18;
    };
    const classifyKickButtonColor = (color) => {
      const rgb = parseRgb(color);
      if (!rgb) return null;
      const [r, g, b] = rgb;
      if (r >= 130 && r <= 230 && r > g * 1.4 && r > b * 1.4 && Math.abs(g - b) <= 22) return 'red';
      if (r >= 80 && r <= 150 && Math.abs(r - g) <= 8 && Math.abs(g - b) <= 8) return 'gray';
      return null;
    };

    const parseFontSize = (font) => {
      const m = /(\d+(?:\.\d+)?)px/.exec(String(font || ''));
      const sz = m ? Number(m[1]) : 14;
      return Number.isFinite(sz) && sz > 0 ? sz : 14;
    };
    const getMatrix = (ctx) => (
      typeof ctx.getTransform === 'function'
        ? ctx.getTransform()
        : { a: 1, b: 0, c: 0, d: 1, e: 0, f: 0 }
    );
    const transformPt = (m, x, y) => ({
      x: m.a * x + m.c * y + m.e,
      y: m.b * x + m.d * y + m.f,
    });
    const measureBox = (ctx, text, x, y, fontSize) => {
      const m = getMatrix(ctx);
      const scaleX = Math.max(0.01, Math.hypot(m.a, m.b));
      const scaleY = Math.max(0.01, Math.hypot(m.c, m.d));
      const metrics = typeof ctx.measureText === 'function' ? ctx.measureText(text) : null;
      const width = Number.isFinite(metrics?.width) ? metrics.width : text.length * fontSize * 0.6;
      let leftLocal = x;
      if (ctx.textAlign === 'center') leftLocal = x - width / 2;
      else if (ctx.textAlign === 'right' || ctx.textAlign === 'end') leftLocal = x - width;
      const rightLocal = leftLocal + width;
      const ascent = Number.isFinite(metrics?.actualBoundingBoxAscent) && metrics.actualBoundingBoxAscent > 0
        ? metrics.actualBoundingBoxAscent
        : fontSize * 0.75;
      const descent = Number.isFinite(metrics?.actualBoundingBoxDescent) && metrics.actualBoundingBoxDescent >= 0
        ? metrics.actualBoundingBoxDescent
        : fontSize * 0.25;
      let topLocal = y - ascent;
      let bottomLocal = y + descent;
      if (ctx.textBaseline === 'top' || ctx.textBaseline === 'hanging') {
        topLocal = y;
        bottomLocal = y + ascent + descent;
      } else if (ctx.textBaseline === 'middle') {
        const half = (ascent + descent) / 2;
        topLocal = y - half;
        bottomLocal = y + half;
      } else if (ctx.textBaseline === 'bottom') {
        topLocal = y - ascent - descent;
        bottomLocal = y;
      }
      const p0 = transformPt(m, leftLocal, topLocal);
      const p1 = transformPt(m, rightLocal, bottomLocal);
      const left = Math.min(p0.x, p1.x);
      const right = Math.max(p0.x, p1.x);
      const top = Math.min(p0.y, p1.y);
      const bottom = Math.max(p0.y, p1.y);
      return {
        left, top, right, bottom,
        width: right - left,
        height: bottom - top,
        cx: (left + right) / 2,
        cy: (top + bottom) / 2,
        scaleX, scaleY,
      };
    };

    const drawRoundedPath = (ctx, x, y, w, h, r) => {
      const radius = Math.max(0, Math.min(r, w / 2, h / 2));
      ctx.beginPath();
      if (typeof ctx.roundRect === 'function') {
        ctx.roundRect(x, y, w, h, radius);
      } else {
        ctx.moveTo(x + radius, y);
        ctx.lineTo(x + w - radius, y);
        ctx.quadraticCurveTo(x + w, y, x + w, y + radius);
        ctx.lineTo(x + w, y + h - radius);
        ctx.quadraticCurveTo(x + w, y + h, x + w - radius, y + h);
        ctx.lineTo(x + radius, y + h);
        ctx.quadraticCurveTo(x, y + h, x, y + h - radius);
        ctx.lineTo(x, y + radius);
        ctx.quadraticCurveTo(x, y, x + radius, y);
        ctx.closePath();
      }
    };

    const recordRowName = (list, text, cy, right, now) => {
      const lower = text.toLowerCase();
      const isLeader = Boolean(leaderNameLower) && lower === leaderNameLower;
      const isOfficer = !isLeader && officerNameSet.has(lower);
      if (!isLeader && !isOfficer && !memberNameMap.has(lower)) return;
      list.push({ isOfficer, isLeader, cy, right, time: now });
      if (list.length > 96) list.shift();
    };

    const recordMainMemberRow = (text, box, now) => {
      if (!guildState.inGuild || !lastGuildHeader || now - lastGuildHeader.time > 80) return;
      const lower = text.toLowerCase();
      const canonical = memberNameMap.get(lower);
      if (!canonical) return;
      if (box.cy <= lastGuildHeader.cy + 4) return;
      if (box.left >= lastGuildHeader.cx - 8) return;
      if (lastScrollBox && now - lastScrollBox.time <= 80) {
        if (box.left < lastScrollBox.left - 4 || box.left > lastScrollBox.left + lastScrollBox.width * 0.55) return;
        if (box.bottom < lastScrollBox.top - 4 || box.top > lastScrollBox.bottom + 4) return;
      }
      const isLeader = Boolean(leaderNameLower) && lower === leaderNameLower;
      const isOfficer = !isLeader && officerNameSet.has(lower);
      recentRowNames.push({ isOfficer, isLeader, cy: box.cy, right: box.right, time: now });
      if (recentRowNames.length > 96) recentRowNames.shift();
      for (let i = frameMemberRows.length - 1; i >= 0; --i) {
        if (frameMemberRows[i].lower === lower && Math.abs(frameMemberRows[i].cy - box.cy) < 10) {
          frameMemberRows[i].cy = box.cy;
          frameMemberRows[i].time = now;
          return;
        }
      }
      frameMemberRows.push({
        name: canonical,
        lower,
        cy: box.cy,
        height: box.height,
        isLeader,
        isOfficer,
        time: now,
      });
    };

    const isRowActualLeader = (list, cy, fontSize, now) => {
      if (!guildState.inGuild) return true;
      if (guildState.page > 0) return false;
      if (!leaderNameLower) return true;
      const tol = Math.max(12, fontSize * 1.35);
      let best = null;
      let bestDist = Infinity;
      for (let i = list.length - 1; i >= 0; --i) {
        const entry = list[i];
        if (now - entry.time > 60) break;
        const dist = Math.abs(entry.cy - cy);
        if (dist <= tol && dist < bestDist) {
          best = entry;
          bestDist = dist;
        }
      }
      return Boolean(best && best.isLeader);
    };

    const isRowOfficer = (list, cy, fontSize, now) => {
      if (!guildState.inGuild) return false;
      if (guildState.page > 0 && officerNameSet.size > 0) return true;
      if (officerNameSet.size === 0) return false;
      const tol = Math.max(12, fontSize * 1.35);
      let best = null;
      let bestDist = Infinity;
      for (let i = list.length - 1; i >= 0; --i) {
        const entry = list[i];
        if (now - entry.time > 60) break;
        const dist = Math.abs(entry.cy - cy);
        if (dist <= tol && dist < bestDist) {
          best = entry;
          bestDist = dist;
        }
      }
      if (best) return best.isOfficer && !best.isLeader;
      return false;
    };

    const drawOfficerToggleButtons = (ctx, leaveBox, now) => {
      officerBtnRects = [];
      if (!guildState.inGuild || !guildState.isLeader || !lastGuildHeader || frameMemberRows.length === 0) {
        return false;
      }
      const alpha = Number.isFinite(ctx.globalAlpha) ? Math.max(0, Math.min(1, ctx.globalAlpha)) : 1;
      if (alpha <= 0.05) return false;

      const u = Math.max(0.45, lastGuildHeader.fontSize / 16);
      const scrollValid = lastScrollBox && now - lastScrollBox.time <= 80 &&
        lastScrollBox.top >= lastGuildHeader.cy && lastScrollBox.bottom <= leaveBox.top + 8 * u;
      const clipValid = scrollValid && lastScrollClip && now - lastScrollClip.time <= 80 &&
        lastScrollClip.top >= lastScrollBox.top - 4 && lastScrollClip.bottom <= lastScrollBox.bottom + 4;
      const clipLeft = clipValid ? lastScrollClip.left : (scrollValid ? lastScrollBox.left : 0);
      const clipTop = clipValid ? lastScrollClip.top : (scrollValid ? lastScrollBox.top : lastGuildHeader.cy + 11 * u);
      const clipRight = clipValid ? lastScrollClip.right : (scrollValid ? lastScrollBox.right : ctx.canvas.width);
      const clipBottom = clipValid ? lastScrollClip.bottom : (scrollValid ? lastScrollBox.bottom : leaveBox.top - 10 * u);
      if (clipBottom <= clipTop + 10) return false;

      const colCx = lastLeaderColOffset !== null
        ? lastGuildHeader.cx + lastLeaderColOffset
        : scrollValid
          ? lastScrollBox.left + lastScrollBox.width * 0.672
          : lastGuildHeader.cx + 60 * u;
      const kickValid = lastKickBtn && now - lastKickBtn.time <= 80;
      const kickFontValid = lastKickFont && now - lastKickFont.time <= 80;
      const label = officerButtonLabelByLang.get(activeGuildLang) || 'Officer';
      const labelSize = kickFontValid
        ? Math.max(10, Math.round(lastKickFont.size))
        : Math.max(10, Math.round(13.5 * u));
      // Native florr.io buttons draw fill(), clip() to the rounded rect, then stroke() inward
      // with lineWidth = 2 * visibleBorder so outer dimensions equal (btnW x btnH) exactly.
      const borderW = kickValid && lastKickBtn.lineWidth > 0
        ? lastKickBtn.lineWidth
        : Math.max(4, 6.5 * u);
      let minRowStep = Infinity;
      for (let i = 0; i < frameMemberRows.length; ++i) {
        for (let j = i + 1; j < frameMemberRows.length; ++j) {
          const dy = Math.abs(frameMemberRows[j].cy - frameMemberRows[i].cy);
          if (dy > 8 * u && dy < minRowStep) minRowStep = dy;
        }
      }
      const maxRowBtnH = Number.isFinite(minRowStep)
        ? Math.max(14, minRowStep - 4 * u)
        : Math.round(26 * u);
      const rawBtnH = kickValid
        ? Math.max(16, lastKickBtn.height)
        : Math.max(18, Math.round(21 * u));
      const btnH = Math.min(rawBtnH, maxRowBtnH);
      const btnR = kickValid && lastKickBtn.radius > 0
        ? Math.min(lastKickBtn.radius, btnH * 0.5)
        : Math.max(4, 5.5 * u);
      const rects = [];
      let anyHovered = false;

      reentrant = true;
      try {
        ctx.save();
        ctx.setTransform(1, 0, 0, 1, 0, 0);
        ctx.globalAlpha = alpha;
        ctx.beginPath();
        ctx.rect(clipLeft, clipTop, clipRight - clipLeft, clipBottom - clipTop);
        ctx.clip();

        ctx.font = `700 ${labelSize}px Game, Ubuntu, Microsoft YaHei, sans-serif`;
        const textW = ctx.measureText(label).width;
        const minKickW = kickValid ? lastKickBtn.width : Math.round(56 * u);
        const btnW = Math.max(minKickW, Math.ceil(textW + borderW + 12 * u));
        const textStrokeW = kickFontValid && lastKickFont.lineWidth > 0
          ? lastKickFont.lineWidth
          : Math.max(1.8, labelSize * 0.22);

        for (let i = 0; i < frameMemberRows.length; ++i) {
          const row = frameMemberRows[i];
          if (row.isLeader || now - row.time > 80) continue;
          const left = colCx - btnW / 2;
          const top = row.cy - btnH / 2;
          const right = left + btnW;
          const bottom = top + btnH;
          if (bottom <= clipTop || top >= clipBottom) continue;

          const hitLeft = left;
          const hitRight = right;
          const hitTop = Math.max(top, clipTop);
          const hitBottom = Math.min(bottom, clipBottom);
          const canToggle = row.isOfficer || guildState.officerCount < guildState.maxOfficers;
          const hovered = pointerOnCanvas && canToggle &&
            pointerX >= hitLeft && pointerX <= hitRight &&
            pointerY >= hitTop && pointerY <= hitBottom;
          if (hovered) anyHovered = true;

          // Match native florr.io Kick button palette ratio (border ~= 0.805x fill).
          const fill = row.isOfficer
            ? (hovered ? '#efc44c' : '#e3b536')
            : canToggle
              ? (hovered ? '#6da9ae' : '#5d979c')
              : '#777777';
          const border = row.isOfficer
            ? '#b7922b'
            : canToggle
              ? '#4b7a7e'
              : '#606060';

          ctx.save();
          drawRoundedPath(ctx, left, top, btnW, btnH, btnR);
          ctx.fillStyle = fill;
          ctx.fill();
          ctx.clip();
          ctx.lineWidth = borderW;
          ctx.lineJoin = 'round';
          ctx.strokeStyle = border;
          ctx.stroke();
          ctx.restore();

          ctx.textAlign = 'center';
          ctx.textBaseline = 'middle';
          ctx.lineJoin = 'round';
          ctx.miterLimit = 2;
          ctx.lineWidth = textStrokeW;
          ctx.strokeStyle = '#000000';
          ctx.fillStyle = row.isOfficer || canToggle ? '#ffffff' : '#d8d8d8';
          ctx.strokeText(label, colCx, row.cy + 0.5 * u);
          ctx.fillText(label, colCx, row.cy + 0.5 * u);

          rects.push({
            name: row.name,
            isOfficer: row.isOfficer,
            enabled: canToggle,
            left: hitLeft,
            top: hitTop,
            right: hitRight,
            bottom: hitBottom,
            time: now,
          });
        }
        ctx.restore();
      } finally {
        reentrant = false;
      }
      officerBtnRects = rects;
      return anyHovered;
    };

    const drawPagerControls = (ctx, centerX, anchorCy, fontSize, now, leaveLeft = Infinity) => {
      if (!guildState.inGuild || guildState.pageCount <= 1) {
        prevBtnRect = null;
        nextBtnRect = null;
        return false;
      }
      const alpha = Number.isFinite(ctx.globalAlpha) ? Math.max(0, Math.min(1, ctx.globalAlpha)) : 1;
      if (alpha <= 0.01) return false;
      const u = Math.max(0.45, fontSize / 16);
      const btnW = 25 * u;
      const btnH = 22 * u;
      const btnR = 4 * u;
      const gap = 6 * u;
      const pageLabel = `${guildState.page + 1}/${guildState.pageCount}`;
      let anyHovered = false;

      reentrant = true;
      try {
        ctx.save();
        ctx.setTransform(1, 0, 0, 1, 0, 0);
        ctx.globalAlpha = alpha;
        const labelSize = Math.max(10, 13 * u);
        ctx.font = `700 ${labelSize}px Game, Ubuntu, Microsoft YaHei, sans-serif`;
        const labelW = ctx.measureText(pageLabel).width;

        const totalW = btnW + gap + labelW + gap + btnW;
        let leftStart = centerX - totalW / 2;
        if (Number.isFinite(leaveLeft)) {
          const maxRight = leaveLeft - 28 * u;
          if (leftStart + totalW > maxRight) {
            leftStart = maxRight - totalW;
          }
        }
        const top = anchorCy - btnH / 2;
        const prevLeft = leftStart;
        const textCx = prevLeft + btnW + gap + labelW / 2;
        const nextLeft = prevLeft + btnW + gap + labelW + gap;

        const canPrev = guildState.page > 0;
        const canNext = guildState.page + 1 < guildState.pageCount;

        prevBtnRect = {
          left: prevLeft,
          top,
          right: prevLeft + btnW,
          bottom: top + btnH,
          enabled: canPrev,
          time: now,
        };
        nextBtnRect = {
          left: nextLeft,
          top,
          right: nextLeft + btnW,
          bottom: top + btnH,
          enabled: canNext,
          time: now,
        };

        const overPrev = pointerOnCanvas && canPrev &&
          pointerX >= prevBtnRect.left && pointerX <= prevBtnRect.right &&
          pointerY >= prevBtnRect.top && pointerY <= prevBtnRect.bottom;
        const overNext = pointerOnCanvas && canNext &&
          pointerX >= nextBtnRect.left && pointerX <= nextBtnRect.right &&
          pointerY >= nextBtnRect.top && pointerY <= nextBtnRect.bottom;
        anyHovered = overPrev || overNext;

        const drawBtn = (rect, glyph, enabled, hovered) => {
          drawRoundedPath(ctx, rect.left, rect.top, btnW, btnH, btnR);
          ctx.lineWidth = Math.max(2, 3 * u);
          ctx.lineJoin = 'round';
          ctx.strokeStyle = !enabled ? '#38585a' : '#3d8f94';
          ctx.stroke();
          ctx.fillStyle = !enabled ? '#4e777a' : hovered ? '#6fd6dc' : '#58c4ca';
          ctx.fill();

          ctx.textAlign = 'center';
          ctx.textBaseline = 'middle';
          ctx.lineJoin = 'round';
          ctx.lineWidth = Math.max(1.5, labelSize * 0.2);
          ctx.strokeStyle = '#000000';
          ctx.fillStyle = enabled ? '#ffffff' : '#b8cccc';
          const cx = rect.left + btnW / 2;
          const cy = rect.top + btnH / 2 + 0.5 * u;
          ctx.strokeText(glyph, cx, cy);
          ctx.fillText(glyph, cx, cy);
        };

        drawBtn(prevBtnRect, '◀', canPrev, overPrev);
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';
        ctx.lineJoin = 'round';
        ctx.lineWidth = Math.max(1.5, labelSize * 0.2);
        ctx.strokeStyle = '#000000';
        ctx.fillStyle = '#ffffff';
        ctx.strokeText(pageLabel, textCx, anchorCy + 0.5 * u);
        ctx.fillText(pageLabel, textCx, anchorCy + 0.5 * u);
        drawBtn(nextBtnRect, '▶', canNext, overNext);
        ctx.restore();
      } finally {
        reentrant = false;
      }
      return anyHovered;
    };

    const maybeDrawGuildOverlays = (ctx, leaveBox, now) => {
      if (!guildState.inGuild || !lastGuildHeader || now - lastGuildHeader.time > 100) return;
      if (lastFooterHeader === lastGuildHeader) return;
      const u = Math.max(0.45, lastGuildHeader.fontSize / 16);
      if (leaveBox.cy <= lastGuildHeader.cy + 80 * u) return;
      if (leaveBox.left <= lastGuildHeader.cx + 20 * u) return;
      if (leaveBox.right > lastGuildHeader.cx + 380 * u) return;
      lastFooterHeader = lastGuildHeader;
      const overOfficer = drawOfficerToggleButtons(ctx, leaveBox, now);
      const overPager = drawPagerControls(ctx, lastGuildHeader.cx, leaveBox.cy, lastGuildHeader.fontSize, now, leaveBox.left);
      if (ctx.canvas?.style) {
        if (overOfficer || overPager) {
          ctx.canvas.style.cursor = 'pointer';
          cursorForced = true;
        } else if (cursorForced) {
          if (ctx.canvas.style.cursor === 'pointer') ctx.canvas.style.cursor = 'default';
          cursorForced = false;
        }
      }
    };

    const drawStyledReplacement = (ctx, text, box, font, fillStyle, strokeStyle, lineWidth, align = 'left') => {
      reentrant = true;
      try {
        ctx.save();
        ctx.setTransform(1, 0, 0, 1, 0, 0);
        const fontSize = Math.max(9, box.height * 0.92);
        const family = font && font.includes('px') ? font.slice(font.indexOf('px') + 2).trim() : 'Game, Ubuntu, Microsoft YaHei, sans-serif';
        ctx.font = `700 ${fontSize}px ${family || 'Game, Ubuntu, Microsoft YaHei, sans-serif'}`;
        ctx.textAlign = align;
        ctx.textBaseline = 'middle';
        ctx.lineJoin = 'round';
        ctx.miterLimit = 2;
        const drawX = align === 'center' ? box.cx : box.left;
        const drawY = box.cy;
        ctx.lineWidth = Number.isFinite(lineWidth) && lineWidth > 0
          ? lineWidth
          : Math.max(1.5, fontSize * 0.22);
        ctx.strokeStyle = strokeStyle || '#000000';
        ctx.strokeText(text, drawX, drawY);
        ctx.fillStyle = fillStyle || '#ffffff';
        ctx.fillText(text, drawX, drawY);
        const newWidth = ctx.measureText(text).width;
        ctx.restore();
        return {
          right: align === 'center' ? box.cx + newWidth / 2 : box.left + newWidth,
          fontSize,
        };
      } finally {
        reentrant = false;
      }
    };

    const resolveMainTextReplacement = (ctx, trimmed, x, y, now) => {
      const fontSize = parseFontSize(ctx.font);
      const box = measureBox(ctx, trimmed, x, y, fontSize);
      const headerMatch = matchMembersHeader(trimmed);
      if (headerMatch) {
        activeGuildLang = headerMatch.lang;
        void refreshGuildState();
        if (guildState.inGuild && guildState.totalMembers > 0) {
          const replacement = headerMatch.format(guildState.totalMembers, guildState.maxMembers);
          const replacedBox = measureBox(ctx, replacement, x, y, fontSize);
          return { text: replacement, headerCx: replacedBox.cx, headerCy: replacedBox.cy, fontSize: fontSize * box.scaleY };
        }
        return null;
      }
      if (leaveButtonLabels.has(trimmed)) {
        return { text: null, leaveBox: box };
      }
      if (guildState.inGuild) {
        recordMainMemberRow(trimmed, box, now);
        if (kickButtonLabels.has(trimmed) && lastScrollBox && now - lastScrollBox.time <= 80 &&
            box.cx > lastScrollBox.left + lastScrollBox.width * 0.52) {
          lastKickFont = {
            size: fontSize * box.scaleY,
            lineWidth: (Number(ctx.lineWidth) || 0) * box.scaleY,
            time: now,
          };
        }
        const suffix = matchLeaderSuffix(trimmed);
        if (suffix) {
          activeGuildLang = suffix.lang;
          const actualLeader = suffix.prefix.length > 0
            ? suffix.prefix.toLowerCase() === leaderNameLower
            : isRowActualLeader(recentRowNames, box.cy, fontSize * box.scaleY, now);
          const isOfficer = suffix.prefix.length > 0
            ? (officerNameSet.has(suffix.prefix.toLowerCase()) && suffix.prefix.toLowerCase() !== leaderNameLower)
            : isRowOfficer(recentRowNames, box.cy, fontSize * box.scaleY, now);
          if (actualLeader && lastGuildHeader && now - lastGuildHeader.time <= 80) {
            lastLeaderColOffset = box.cx - lastGuildHeader.cx;
          }
          if (guildState.isLeader && suffix.prefix.length === 0 && !actualLeader) {
            return { skip: true };
          }
          if (isOfficer) {
            return {
              text: suffix.prefix.length > 0
                ? trimmed.slice(0, trimmed.length - suffix.leaderLabel.length) + suffix.officerLabel
                : suffix.officerLabel,
            };
          }
        }
      }
      return null;
    };

    const patchContext = (proto) => {
      if (!proto) return;
      const origFillText = proto.fillText;
      const origStrokeText = proto.strokeText;
      const origClearRect = proto.clearRect;
      const origBeginPath = proto.beginPath;
      const origMoveTo = proto.moveTo;
      const origLineTo = proto.lineTo;
      const origQuad = proto.quadraticCurveTo;
      const origBezier = proto.bezierCurveTo;
      const origArcTo = proto.arcTo;
      const origRect = proto.rect;
      const origRoundRect = proto.roundRect;
      const origFillRect = proto.fillRect;
      const origFill = proto.fill;
      const origStroke = proto.stroke;
      const origClip = proto.clip;

      let pMinX = Infinity, pMinY = Infinity, pMaxX = -Infinity, pMaxY = -Infinity, pRadius = 0, pCanvas = null;
      const resetPath = (canvas) => {
        pMinX = Infinity; pMinY = Infinity; pMaxX = -Infinity; pMaxY = -Infinity; pRadius = 0; pCanvas = canvas;
      };
      const addPt = (ctx, x, y) => {
        const pt = transformPt(getMatrix(ctx), x, y);
        if (pt.x < pMinX) pMinX = pt.x;
        if (pt.x > pMaxX) pMaxX = pt.x;
        if (pt.y < pMinY) pMinY = pt.y;
        if (pt.y > pMaxY) pMaxY = pt.y;
      };
      const maybeRecordScrollBox = (ctx, left, top, right, bottom) => {
        const w = right - left;
        const h = bottom - top;
        if (w < 180 || h < 100) return;
        const fill = typeof ctx.fillStyle === 'string' ? ctx.fillStyle : '';
        if (isGuildScrollboxColor(fill)) {
          lastScrollBox = { left, top, right, bottom, width: w, height: h, time: performance.now() };
        }
      };
      const maybeRecordKickBtn = (ctx, left, top, right, bottom, isStroke) => {
        const now = performance.now();
        if (!lastScrollBox || now - lastScrollBox.time > 80) return;
        const w = right - left;
        const h = bottom - top;
        const cy = (top + bottom) / 2;
        const uScroll = Math.max(0.5, lastScrollBox.width / 360);
        if (w < 20 * uScroll || w > 110 * uScroll || h < 10 * uScroll || h > 30 * uScroll) return;
        if (left < lastScrollBox.left + lastScrollBox.width * 0.52 || right > lastScrollBox.right + 8) return;
        // Strictly inside the member scrollbox so the taller gray Leave button below the list is never captured.
        if (cy < lastScrollBox.top || cy > lastScrollBox.bottom) return;
        if (top < lastScrollBox.top - 6 || bottom > lastScrollBox.bottom + 6) return;
        const color = isStroke
          ? (typeof ctx.strokeStyle === 'string' ? ctx.strokeStyle : '')
          : (typeof ctx.fillStyle === 'string' ? ctx.fillStyle : '');
        const kind = classifyKickButtonColor(color);
        if (!kind) return;
        const isRed = kind === 'red';
        const m = getMatrix(ctx);
        const scaleY = Math.max(0.01, Math.hypot(m.c, m.d));
        const lw = (Number(ctx.lineWidth) || 0) * scaleY;
        const rad = pRadius * scaleY;
        if (isStroke) {
          if (!isRed && lastKickStroke && now - lastKickStroke.time <= 40 && lastKickStroke.isRed) return;
          lastKickStroke = { left, top, width: w, height: h, lineWidth: lw, radius: rad, isRed, time: now };
          if (lastKickBtn && now - lastKickBtn.time <= 25 &&
              Math.abs(lastKickBtn.left - left) <= 2 && Math.abs(lastKickBtn.top - top) <= 2 &&
              Math.abs(lastKickBtn.width - w) <= 2 && Math.abs(lastKickBtn.height - h) <= 2) {
            lastKickBtn.lineWidth = lw;
            lastKickBtn.strokeBeforeFill = false;
            if (rad > 0 && !(lastKickBtn.radius > 0)) lastKickBtn.radius = rad;
          }
        } else {
          if (!isRed && lastKickBtn && now - lastKickBtn.time <= 40 && lastKickBtn.isRed) return;
          const matchedStroke = lastKickStroke && now - lastKickStroke.time <= 25 &&
            Math.abs(lastKickStroke.left - left) <= 2 && Math.abs(lastKickStroke.top - top) <= 2 &&
            Math.abs(lastKickStroke.width - w) <= 2 && Math.abs(lastKickStroke.height - h) <= 2;
          lastKickBtn = {
            left, top, width: w, height: h,
            radius: rad > 0 ? rad : (matchedStroke ? lastKickStroke.radius : 0),
            lineWidth: matchedStroke ? lastKickStroke.lineWidth : lw,
            strokeBeforeFill: true,
            isRed,
            time: now,
          };
        }
      };

      if (typeof origBeginPath === 'function') {
        proto.beginPath = function () {
          if (!reentrant && this.canvas?.id === 'canvas') resetPath(this.canvas);
          return origBeginPath.call(this);
        };
      }
      if (typeof origMoveTo === 'function') {
        proto.moveTo = function (x, y) {
          if (!reentrant && this.canvas?.id === 'canvas') addPt(this, x, y);
          return origMoveTo.call(this, x, y);
        };
      }
      if (typeof origLineTo === 'function') {
        proto.lineTo = function (x, y) {
          if (!reentrant && this.canvas?.id === 'canvas') addPt(this, x, y);
          return origLineTo.call(this, x, y);
        };
      }
      if (typeof origQuad === 'function') {
        proto.quadraticCurveTo = function (cpx, cpy, x, y) {
          if (!reentrant && this.canvas?.id === 'canvas') {
            addPt(this, cpx, cpy);
            addPt(this, x, y);
            const r = Math.max(Math.abs(x - cpx), Math.abs(y - cpy));
            if (Number.isFinite(r) && r > 0 && pRadius === 0) pRadius = r;
          }
          return origQuad.call(this, cpx, cpy, x, y);
        };
      }
      if (typeof origBezier === 'function') {
        proto.bezierCurveTo = function (cp1x, cp1y, cp2x, cp2y, x, y) {
          if (!reentrant && this.canvas?.id === 'canvas') {
            addPt(this, cp1x, cp1y);
            addPt(this, cp2x, cp2y);
            addPt(this, x, y);
          }
          return origBezier.call(this, cp1x, cp1y, cp2x, cp2y, x, y);
        };
      }
      if (typeof origArcTo === 'function') {
        proto.arcTo = function (x1, y1, x2, y2, r) {
          if (!reentrant && this.canvas?.id === 'canvas') {
            addPt(this, x1, y1);
            addPt(this, x2, y2);
            if (Number.isFinite(r) && r > 0 && pRadius === 0) pRadius = r;
          }
          return origArcTo.call(this, x1, y1, x2, y2, r);
        };
      }
      if (typeof origRect === 'function') {
        proto.rect = function (x, y, w, h) {
          if (!reentrant && this.canvas?.id === 'canvas') {
            pCanvas = this.canvas;
            addPt(this, x, y);
            addPt(this, x + w, y + h);
          }
          return origRect.call(this, x, y, w, h);
        };
      }
      if (typeof origRoundRect === 'function') {
        proto.roundRect = function (x, y, w, h, radii) {
          if (!reentrant && this.canvas?.id === 'canvas') {
            pCanvas = this.canvas;
            addPt(this, x, y);
            addPt(this, x + w, y + h);
            const r = radii && typeof radii === 'object' && 'length' in radii
              ? Number(radii[0])
              : Number(radii);
            if (Number.isFinite(r) && r > 0) pRadius = r;
          }
          return origRoundRect.call(this, x, y, w, h, radii);
        };
      }
      if (typeof origFillRect === 'function') {
        proto.fillRect = function (x, y, w, h) {
          const res = origFillRect.call(this, x, y, w, h);
          if (!reentrant && this.canvas?.id === 'canvas') {
            const m = getMatrix(this);
            const p0 = transformPt(m, x, y);
            const p1 = transformPt(m, x + w, y + h);
            maybeRecordScrollBox(this, Math.min(p0.x, p1.x), Math.min(p0.y, p1.y), Math.max(p0.x, p1.x), Math.max(p0.y, p1.y));
          }
          return res;
        };
      }
      if (typeof origFill === 'function') {
        proto.fill = function (...args) {
          const res = origFill.apply(this, args);
          const usesCurrentPath = args.length === 0 || typeof args[0] === 'string';
          if (!reentrant && usesCurrentPath && this.canvas?.id === 'canvas' &&
              pCanvas === this.canvas && Number.isFinite(pMinX) && pMaxX > pMinX && pMaxY > pMinY) {
            maybeRecordScrollBox(this, pMinX, pMinY, pMaxX, pMaxY);
            maybeRecordKickBtn(this, pMinX, pMinY, pMaxX, pMaxY, false);
          }
          return res;
        };
      }
      if (typeof origStroke === 'function') {
        proto.stroke = function (...args) {
          const res = origStroke.apply(this, args);
          if (!reentrant && args.length === 0 && this.canvas?.id === 'canvas' &&
              pCanvas === this.canvas && Number.isFinite(pMinX) && pMaxX > pMinX && pMaxY > pMinY) {
            maybeRecordKickBtn(this, pMinX, pMinY, pMaxX, pMaxY, true);
          }
          return res;
        };
      }
      if (typeof origClip === 'function') {
        proto.clip = function (...args) {
          const res = origClip.apply(this, args);
          const usesCurrentPath = args.length === 0 || typeof args[0] === 'string';
          if (!reentrant && usesCurrentPath && this.canvas?.id === 'canvas' &&
              pCanvas === this.canvas && Number.isFinite(pMinX) && pMaxX > pMinX && pMaxY > pMinY &&
              lastScrollBox) {
            const now = performance.now();
            if (now - lastScrollBox.time <= 80) {
              const cw = pMaxX - pMinX;
              const ch = pMaxY - pMinY;
              if (cw >= lastScrollBox.width * 0.8 && ch >= lastScrollBox.height * 0.65 &&
                  pMinX >= lastScrollBox.left - 8 && pMaxX <= lastScrollBox.right + 8 &&
                  pMinY >= lastScrollBox.top - 4 && pMaxY <= lastScrollBox.bottom + 4) {
                lastScrollClip = { left: pMinX, top: pMinY, right: pMaxX, bottom: pMaxY, time: now };
              }
            }
          }
          return res;
        };
      }

      const wrapText = (origFn, isFill) => function (rawText, x, y, ...rest) {
        if (reentrant || !this.canvas) return origFn.call(this, rawText, x, y, ...rest);
        const trimmed = String(rawText ?? '').trim();
        if (!trimmed) return origFn.call(this, rawText, x, y, ...rest);
        const now = performance.now();

        if (this.canvas.id === 'canvas') {
          const resolved = resolveMainTextReplacement(this, trimmed, x, y, now);
          if (resolved?.skip) return;
          const textToDraw = resolved && resolved.text !== null && resolved.text !== undefined ? resolved.text : rawText;
          const res = origFn.call(this, textToDraw, x, y, ...rest);
          if (isFill && resolved?.headerCx !== undefined) {
            lastGuildHeader = { cx: resolved.headerCx, cy: resolved.headerCy, fontSize: resolved.fontSize, time: now };
            frameMemberRows.length = 0;
          } else if (isFill && resolved?.leaveBox) {
            maybeDrawGuildOverlays(this, resolved.leaveBox, now);
          }
          return res;
        }

        // Offscreen canvas path (handles both per-string sprite caches and panel offscreens).
        const fontSize = parseFontSize(this.font);
        const box = measureBox(this, trimmed, x, y, fontSize);
        const isSmallCache = this.canvas.width <= 320 && this.canvas.height <= 80;
        const headerMatch = matchMembersHeader(trimmed);
        const suffix = matchLeaderSuffix(trimmed);
        const isLeaveButton = leaveButtonLabels.has(trimmed);

        if (!isSmallCache && guildState.inGuild) {
          let rowList = offscreenRowNames.get(this.canvas);
          if (!rowList) {
            rowList = [];
            offscreenRowNames.set(this.canvas, rowList);
          }
          recordRowName(rowList, trimmed, box.cy, box.right, now);
          if (suffix) {
            if (suffix.prefix.length > 0) {
              const pLower = suffix.prefix.toLowerCase();
              if (officerNameSet.has(pLower) && pLower !== leaderNameLower) {
                return origFn.call(
                  this,
                  trimmed.slice(0, trimmed.length - suffix.leaderLabel.length) + suffix.officerLabel,
                  x, y, ...rest,
                );
              }
            } else if (guildState.isLeader && !isRowActualLeader(rowList, box.cy, fontSize * box.scaleY, now)) {
              return;
            } else if (isRowOfficer(rowList, box.cy, fontSize * box.scaleY, now)) {
              return origFn.call(this, suffix.officerLabel, x, y, ...rest);
            }
          }
        }

        const res = origFn.call(this, rawText, x, y, ...rest);
        if (!isFill) return res;

        const lower = trimmed.toLowerCase();
        const isShortLabel = isSmallCache && trimmed.length >= 1 && trimmed.length <= 32;
        const isRowName = guildState.inGuild && memberNameMap.has(lower);
        if (headerMatch || suffix || isLeaveButton || isRowName || isShortLabel) {
          let list = offscreenTexts.get(this.canvas);
          if (!list) {
            list = [];
            offscreenTexts.set(this.canvas, list);
          }
          if (isSmallCache) list.length = 0;
          list.push({
            kind: headerMatch
              ? 'members-header'
              : suffix
                ? 'leader-badge'
                : isLeaveButton
                  ? 'leave-button'
                  : 'text',
            text: trimmed,
            lower,
            headerMatch,
            suffix,
            font: this.font,
            fillStyle: typeof this.fillStyle === 'string' ? this.fillStyle : '#ffffff',
            strokeStyle: typeof this.strokeStyle === 'string' ? this.strokeStyle : '#000000',
            lineWidth: this.lineWidth,
            left: box.left,
            top: box.top,
            right: box.right,
            bottom: box.bottom,
            cx: box.cx,
            cy: box.cy,
            fontSize,
            scaleX: box.scaleX,
            scaleY: box.scaleY,
          });
          if (list.length > 96) list.shift();
        }
        return res;
      };

      if (typeof origFillText === 'function') proto.fillText = wrapText(origFillText, true);
      if (typeof origStrokeText === 'function') proto.strokeText = wrapText(origStrokeText, false);
      if (typeof origClearRect === 'function') {
        proto.clearRect = function (x, y, w, h) {
          const res = origClearRect.call(this, x, y, w, h);
          if (reentrant || !this.canvas) return res;
          if (this.canvas.id === 'canvas') {
            if (w >= this.canvas.width * 0.9 && h >= this.canvas.height * 0.9) {
              recentRowNames.length = 0;
              frameMemberRows.length = 0;
              lastGuildHeader = null;
            }
          } else if (w >= this.canvas.width * 0.9 && h >= this.canvas.height * 0.9) {
            offscreenTexts.delete(this.canvas);
            offscreenRowNames.delete(this.canvas);
          }
          return res;
        };
      }
    };

    patchContext(CanvasRenderingContext2D.prototype);
    if (typeof OffscreenCanvasRenderingContext2D !== 'undefined') {
      patchContext(OffscreenCanvasRenderingContext2D.prototype);
    }

    const origDrawImage = CanvasRenderingContext2D.prototype.drawImage;
    if (typeof origDrawImage === 'function') {
      CanvasRenderingContext2D.prototype.drawImage = function (...args) {
        if (reentrant || this.canvas?.id !== 'canvas') return origDrawImage.apply(this, args);
        const source = args[0];
        const entries = source ? offscreenTexts.get(source) : undefined;
        if (!entries || entries.length === 0) return origDrawImage.apply(this, args);

        const srcW = Number(source.width) || 0;
        const srcH = Number(source.height) || 0;
        if (srcW <= 0 || srcH <= 0) return origDrawImage.apply(this, args);

        let sx = 0, sy = 0, sw = srcW, sh = srcH, dx, dy, dw, dh;
        if (args.length === 3) {
          dx = args[1]; dy = args[2]; dw = srcW; dh = srcH;
        } else if (args.length === 5) {
          dx = args[1]; dy = args[2]; dw = args[3]; dh = args[4];
        } else if (args.length >= 9) {
          sx = args[1]; sy = args[2]; sw = args[3]; sh = args[4];
          dx = args[5]; dy = args[6]; dw = args[7]; dh = args[8];
        } else {
          return origDrawImage.apply(this, args);
        }
        if (!(sw > 0 && sh > 0 && dw > 0 && dh > 0)) return origDrawImage.apply(this, args);

        const m = getMatrix(this);
        const rx = dw / sw;
        const ry = dh / sh;
        const now = performance.now();
        const mapBox = (entry) => {
          const p0 = transformPt(m, dx + (entry.left - sx) * rx, dy + (entry.top - sy) * ry);
          const p1 = transformPt(m, dx + (entry.right - sx) * rx, dy + (entry.bottom - sy) * ry);
          const left = Math.min(p0.x, p1.x);
          const right = Math.max(p0.x, p1.x);
          const top = Math.min(p0.y, p1.y);
          const bottom = Math.max(p0.y, p1.y);
          return { left, top, right, bottom, width: right - left, height: bottom - top, cx: (left + right) / 2, cy: (top + bottom) / 2 };
        };

        const matched = entries.filter(
          (e) => e.cx >= sx - 4 && e.cx <= sx + sw + 4 && e.cy >= sy - 4 && e.cy <= sy + sh + 4,
        );
        if (matched.length === 1) {
          const entry = matched[0];
          const box = mapBox(entry);
          if (entry.kind === 'text') {
            if (guildState.inGuild && memberNameMap.has(entry.lower)) {
              recordMainMemberRow(entry.text, box, now);
            }
            return origDrawImage.apply(this, args);
          }
          if (entry.kind === 'members-header') {
            activeGuildLang = entry.headerMatch.lang;
            void refreshGuildState();
            if (guildState.inGuild && guildState.totalMembers > 0) {
              const replacement = entry.headerMatch.format(guildState.totalMembers, guildState.maxMembers);
              const drawn = drawStyledReplacement(
                this, replacement, box, entry.font, entry.fillStyle, entry.strokeStyle, 0, 'center',
              );
              lastGuildHeader = { cx: box.cx, cy: box.cy, fontSize: drawn.fontSize, time: now };
              frameMemberRows.length = 0;
              return;
            }
            return origDrawImage.apply(this, args);
          }
          if (entry.kind === 'leave-button') {
            const res = origDrawImage.apply(this, args);
            maybeDrawGuildOverlays(this, box, now);
            return res;
          }
          if (entry.kind === 'leader-badge' && guildState.inGuild) {
            activeGuildLang = entry.suffix.lang;
            const actualLeader = entry.suffix.prefix.length > 0
              ? entry.suffix.prefix.toLowerCase() === leaderNameLower
              : isRowActualLeader(recentRowNames, box.cy, box.height, now);
            const isOfficer = entry.suffix.prefix.length > 0
              ? (officerNameSet.has(entry.suffix.prefix.toLowerCase()) &&
                 entry.suffix.prefix.toLowerCase() !== leaderNameLower)
              : isRowOfficer(recentRowNames, box.cy, box.height, now);
            if (actualLeader && lastGuildHeader && now - lastGuildHeader.time <= 80) {
              lastLeaderColOffset = box.cx - lastGuildHeader.cx;
            }
            if (guildState.isLeader && entry.suffix.prefix.length === 0 && !actualLeader) {
              return;
            }
            if (isOfficer) {
              const replacement = entry.suffix.prefix.length > 0
                ? entry.text.slice(0, entry.text.length - entry.suffix.leaderLabel.length) + entry.suffix.officerLabel
                : entry.suffix.officerLabel;
              drawStyledReplacement(
                this, replacement, box, entry.font, entry.fillStyle, entry.strokeStyle, 0, 'left',
              );
              return;
            }
          }
        } else {
          const res = origDrawImage.apply(this, args);
          for (let i = 0; i < matched.length; ++i) {
            if (matched[i].kind === 'text') {
              if (guildState.inGuild && memberNameMap.has(matched[i].lower)) {
                recordMainMemberRow(matched[i].text, mapBox(matched[i]), now);
              }
            } else if (matched[i].kind === 'leave-button') {
              maybeDrawGuildOverlays(this, mapBox(matched[i]), now);
            }
          }
          return res;
        }
        return origDrawImage.apply(this, args);
      };
    }

    const eventToPoint = (event) => {
      const canvas = document.getElementById('canvas');
      if (!canvas) return null;
      const touch = event.changedTouches?.[0] ?? event.touches?.[0];
      const clientX = event.clientX ?? touch?.clientX;
      const clientY = event.clientY ?? touch?.clientY;
      if (!Number.isFinite(clientX) || !Number.isFinite(clientY)) return null;
      const rect = typeof canvas.getBoundingClientRect === 'function' ? canvas.getBoundingClientRect() : null;
      if (!rect || !rect.width || !rect.height) return null;
      return {
        canvas,
        x: (clientX - rect.left) * canvas.width / rect.width,
        y: (clientY - rect.top) * canvas.height / rect.height,
      };
    };

    const hitBtn = (rect, x, y, touch) => {
      if (!rect || performance.now() - rect.time > 500) return false;
      const pad = touch ? 6 : 2;
      return x >= rect.left - pad && x <= rect.right + pad &&
        y >= rect.top - pad && y <= rect.bottom + pad;
    };

    const handleMove = (event) => {
      const pt = eventToPoint(event);
      if (!pt) {
        pointerOnCanvas = false;
        return;
      }
      pointerOnCanvas = true;
      pointerX = pt.x;
      pointerY = pt.y;
    };

    const handlePress = (event) => {
      const pt = eventToPoint(event);
      if (!pt) return;
      const touch = event.type === 'touchstart' || event.type === 'touchend' || event.pointerType === 'touch';
      const hitPrev = hitBtn(prevBtnRect, pt.x, pt.y, touch);
      const hitNext = !hitPrev && hitBtn(nextBtnRect, pt.x, pt.y, touch);
      let hitOfficer = null;
      if (!hitPrev && !hitNext && officerBtnRects.length > 0) {
        for (let i = 0; i < officerBtnRects.length; ++i) {
          if (hitBtn(officerBtnRects[i], pt.x, pt.y, touch)) {
            hitOfficer = officerBtnRects[i];
            break;
          }
        }
      }
      if (!hitPrev && !hitNext && !hitOfficer) return;
      const now = performance.now();
      let shouldTrigger = false;
      if (event.type === 'pointerdown') {
        lastPointerDownAt = now;
        shouldTrigger = now - lastPressAt > 25;
      } else if (event.type === 'touchstart' || event.type === 'mousedown') {
        shouldTrigger = now - lastPointerDownAt > 80 && now - lastPressAt > 25;
      }
      if (shouldTrigger) {
        lastPressAt = now;
        if (hitPrev && prevBtnRect?.enabled) void requestGuildPage(guildState.page - 1);
        else if (hitNext && nextBtnRect?.enabled) void requestGuildPage(guildState.page + 1);
        else if (hitOfficer && hitOfficer.enabled) void requestSetOfficer(hitOfficer.name, !hitOfficer.isOfficer);
      }
      if (typeof event.preventDefault === 'function') event.preventDefault();
      if (typeof event.stopImmediatePropagation === 'function') event.stopImmediatePropagation();
    };

    const handleSlashKeydown = (event) => {
      if (event.key !== 'Enter' && event.keyCode !== 13) return;
      const target = event.target;
      if (!target || target.className !== 'textInput') return;
      const trimmed = String(target.value || '').trim();
      if (!guildSlashCommandRe.test(trimmed)) return;
      if (typeof event.preventDefault === 'function') event.preventDefault();
      if (typeof event.stopImmediatePropagation === 'function') event.stopImmediatePropagation();
      target.value = '';
      if (typeof target.blur === 'function') target.blur();
      try {
        window.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', code: 'Escape', keyCode: 27, which: 27, bubbles: true }));
      } catch {}
      void requestGuildCommand(trimmed);
    };

    if (typeof window.addEventListener === 'function') {
      window.addEventListener('pointermove', handleMove, { capture: true, passive: true });
      window.addEventListener('mousemove', handleMove, { capture: true, passive: true });
      window.addEventListener('keydown', handleSlashKeydown, { capture: true, passive: false });
      for (const type of [
        'pointerdown', 'pointerup', 'pointercancel',
        'mousedown', 'mouseup', 'click',
        'touchstart', 'touchend',
      ]) {
        window.addEventListener(type, handlePress, { capture: true, passive: false });
      }
    }

    Object.defineProperty(window, '__worldGuildUi', {
      value: Object.freeze({
        getState: () => ({ ...guildState }),
        refresh: () => refreshGuildState(true),
        setPage: (p) => requestGuildPage(Number(p)),
        setOfficer: (name, promote) => requestSetOfficer(String(name || ''), Boolean(promote)),
        runCommand: (cmd) => requestGuildCommand(String(cmd || '')),
        getPrevRect: () => (prevBtnRect ? { ...prevBtnRect } : null),
        getNextRect: () => (nextBtnRect ? { ...nextBtnRect } : null),
        getOfficerButtons: () => officerBtnRects.map((r) => ({ ...r })),
      }),
      configurable: false,
    });
  }
  installGuildUiEnhancer();

  function installExtendedSettingsAndTalentPresets() {
    if (typeof CanvasRenderingContext2D === 'undefined') return;

    const settingsI18n = [
      {
        lang: 'en_US',
        hideOther: 'Hide other petals',
        equipDrops: 'Equip drops',
        autoSwitch: 'Auto-switch talents',
        hideDrops: 'Hide drops below Legendary',
        presetTitle: (n) => `Talent Preset ${n}`,
        savedHint: (c) => `${c} talents · Click: Load · Right-click: Save`,
        emptyHint: 'Empty · Click to save current talents',
        loadedMsg: (n) => `Loaded Talent Preset ${n}`,
        savedMsg: (n) => `Saved Talent Preset ${n}`,
        deletedMsg: (n) => `Cleared Talent Preset ${n}`,
        tpErrMsg: 'Not enough TP for this preset',
      },
      {
        lang: 'zh_CN',
        hideOther: '隐藏其他人的花瓣',
        equipDrops: '自动装备掉落物',
        autoSwitch: '联动切换天赋',
        hideDrops: '隐藏传奇以下花瓣掉落',
        presetTitle: (n) => `天赋预设 ${n}`,
        savedHint: (c) => `已存 ${c} 项 · 左键加载 / 右键覆盖保存`,
        emptyHint: '空槽位 · 点击保存当前天赋',
        loadedMsg: (n) => `已切换天赋预设 ${n}`,
        savedMsg: (n) => `已保存天赋预设 ${n}`,
        deletedMsg: (n) => `已清空天赋预设 ${n}`,
        tpErrMsg: '当前等级天赋点不足，无法应用预设',
      },
      {
        lang: 'zh_TW',
        hideOther: '隱藏其他玩家的花瓣',
        equipDrops: '裝備掉落物',
        autoSwitch: '連動切換天賦',
        hideDrops: '隱藏傳奇以下花瓣掉落',
        presetTitle: (n) => `天賦預設 ${n}`,
        savedHint: (c) => `已存 ${c} 項 · 左鍵載入 / 右鍵覆蓋保存`,
        emptyHint: '空槽位 · 點擊保存目前天賦',
        loadedMsg: (n) => `已切換天賦預設 ${n}`,
        savedMsg: (n) => `已保存天賦預設 ${n}`,
        deletedMsg: (n) => `已清空天賦預設 ${n}`,
        tpErrMsg: '目前等級天賦點不足',
      },
      {
        lang: 'ja_JP',
        hideOther: '他のプレイヤーの花びらを表示しない',
        equipDrops: '拾得物を装備する',
        autoSwitch: '装備切替時にタレント連動',
        hideDrops: 'レジェンダリー未満の花びらドロップを非表示',
        presetTitle: (n) => `能力プリセット ${n}`,
        savedHint: (c) => `${c}件保存 · 左クリック:適用 / 右クリック:保存`,
        emptyHint: '空き · クリックで現在の能力を保存',
        loadedMsg: (n) => `能力プリセット ${n} を適用しました`,
        savedMsg: (n) => `能力プリセット ${n} を保存しました`,
        deletedMsg: (n) => `能力プリセット ${n} を削除しました`,
        tpErrMsg: 'TPが不足しています',
      },
      {
        lang: 'pt_BR',
        hideOther: 'Esconder pétalas dos outros',
        equipDrops: 'Equipar drops',
        autoSwitch: 'Trocar talentos com loadout',
        hideDrops: 'Esconder drops abaixo de Lendário',
        presetTitle: (n) => `Preset de Talentos ${n}`,
        savedHint: (c) => `${c} talentos · Clique: Carregar · Direito: Salvar`,
        emptyHint: 'Vazio · Clique para salvar talentos atuais',
        loadedMsg: (n) => `Preset ${n} carregado`,
        savedMsg: (n) => `Preset ${n} salvo`,
        deletedMsg: (n) => `Preset ${n} limpo`,
        tpErrMsg: 'TP insuficiente para este preset',
      },
      {
        lang: 'ru_RU',
        hideOther: 'Скрыть чужие лепестки',
        equipDrops: 'Надевать подобранные лепестки',
        autoSwitch: 'Авто-смена талантов',
        hideDrops: 'Скрыть дроп ниже Легендарного',
        presetTitle: (n) => `Пресет талантов ${n}`,
        savedHint: (c) => `${c} талантов · ЛКМ: Загрузить / ПКМ: Сохранить`,
        emptyHint: 'Пусто · Нажмите для сохранения',
        loadedMsg: (n) => `Пресет ${n} загружен`,
        savedMsg: (n) => `Пресет ${n} сохранён`,
        deletedMsg: (n) => `Пресет ${n} очищен`,
        tpErrMsg: 'Недостаточно очков талантов',
      },
      {
        lang: 'vi_VN',
        hideOther: 'Ẩn cánh hoa bên ngoài',
        equipDrops: 'Tự động trang bị',
        autoSwitch: 'Tự đổi thiên phú theo bộ',
        hideDrops: 'Ẩn cánh hoa dưới Truyền Thuyết',
        presetTitle: (n) => `Bộ Thiên Phú ${n}`,
        savedHint: (c) => `${c} điểm · Nhấn: Nạp / Chuột phải: Lưu`,
        emptyHint: 'Trống · Nhấn để lưu thiên phú hiện tại',
        loadedMsg: (n) => `Đã nạp bộ thiên phú ${n}`,
        savedMsg: (n) => `Đã lưu bộ thiên phú ${n}`,
        deletedMsg: (n) => `Đã xóa bộ thiên phú ${n}`,
        tpErrMsg: 'Không đủ điểm thiên phú',
      },
    ];

    const talentTitleToLang = new Map([
      ['Talents', 'en_US'],
      ['天赋', 'zh_CN'],
      ['天賦', 'zh_TW'],
      ['能力', 'ja_JP'],
      ['Talentos', 'pt_BR'],
      ['Таланты', 'ru_RU'],
      ['Thiên Phú', 'vi_VN'],
    ]);
    const hideOtherByText = new Map(settingsI18n.map((entry) => [entry.hideOther, entry]));
    const equipDropsByText = new Map(settingsI18n.map((entry) => [entry.equipDrops, entry]));
    const i18nByLang = new Map(settingsI18n.map((entry) => [entry.lang, entry]));
    let activeLang = 'en_US';

    const readToken = () => {
      try {
        const value = window.localStorage?.getItem('cp6_player_id') || '';
        return /^[0-9a-f]{64}$/.test(value) ? value : '';
      } catch {
        return '';
      }
    };

    const prefsState = {
      autoSwitchTalents: false,
      hideLowRarityDrops: false,
    };
    let prefsSyncedToken = '';
    let prefsSyncing = false;
    let prefsLastFetchAt = 0;

    const presetsState = {
      activeSlot: -1,
      slots: [0, 1, 2, 3, 4].map((slot) => ({ slot, saved: false, count: 0, talents: [] })),
    };
    let presetsSyncedToken = '';
    let presetsSyncing = false;
    let presetsLastFetchAt = 0;

    const syncPreferences = async (force = false) => {
      const token = readToken();
      if (!token) return;
      const now = performance.now();
      if (!force && prefsSyncedToken === token && now - prefsLastFetchAt < 5000) return;
      if (prefsSyncing) return;
      prefsSyncing = true;
      prefsLastFetchAt = now;
      try {
        const resp = await fetch('/world/accounts/preferences', {
          headers: { Authorization: 'Bearer ' + token },
          cache: 'no-store',
        });
        if (resp.ok) {
          const data = await resp.json();
          if (typeof data?.autoSwitchTalents === 'boolean') {
            prefsState.autoSwitchTalents = data.autoSwitchTalents;
          }
          if (typeof data?.hideLowRarityDrops === 'boolean') {
            prefsState.hideLowRarityDrops = data.hideLowRarityDrops;
          }
          prefsSyncedToken = token;
        }
      } catch {
        // Ignore transient network errors; next frame retries.
      } finally {
        prefsSyncing = false;
      }
    };

    const updatePreferences = async (patch) => {
      const token = readToken();
      if (!token) return;
      if (typeof patch.autoSwitchTalents === 'boolean') {
        prefsState.autoSwitchTalents = patch.autoSwitchTalents;
      }
      if (typeof patch.hideLowRarityDrops === 'boolean') {
        prefsState.hideLowRarityDrops = patch.hideLowRarityDrops;
      }
      try {
        const resp = await fetch('/world/accounts/preferences', {
          method: 'POST',
          headers: {
            Authorization: 'Bearer ' + token,
            'Content-Type': 'application/json',
          },
          body: JSON.stringify(patch),
          cache: 'no-store',
        });
        if (resp.ok) {
          const data = await resp.json();
          if (typeof data?.autoSwitchTalents === 'boolean') {
            prefsState.autoSwitchTalents = data.autoSwitchTalents;
          }
          if (typeof data?.hideLowRarityDrops === 'boolean') {
            prefsState.hideLowRarityDrops = data.hideLowRarityDrops;
          }
          prefsSyncedToken = token;
        }
      } catch {
        // Keep optimistic state until next sync.
      }
    };

    const applyPresetsResponse = (data) => {
      if (!data || !Array.isArray(data.slots)) return;
      presetsState.activeSlot = Number.isInteger(data.activeSlot) ? data.activeSlot : -1;
      presetsState.slots = [0, 1, 2, 3, 4].map((slot) => {
        const found = data.slots.find((item) => item && item.slot === slot);
        return found
          ? {
              slot,
              saved: Boolean(found.saved),
              count: Number(found.count) || 0,
              talents: Array.isArray(found.talents) ? found.talents : [],
            }
          : { slot, saved: false, count: 0, talents: [] };
      });
    };

    const syncTalentPresets = async (force = false) => {
      const token = readToken();
      if (!token) return;
      const now = performance.now();
      if (!force && presetsSyncedToken === token && now - presetsLastFetchAt < 2500) return;
      if (presetsSyncing) return;
      presetsSyncing = true;
      presetsLastFetchAt = now;
      try {
        const resp = await fetch('/world/accounts/talent-presets', {
          headers: { Authorization: 'Bearer ' + token },
          cache: 'no-store',
        });
        if (resp.ok) {
          applyPresetsResponse(await resp.json());
          presetsSyncedToken = token;
        }
      } catch {
        // Retry on next open.
      } finally {
        presetsSyncing = false;
      }
    };

    const mutateTalentPreset = async (action, slot) => {
      const token = readToken();
      if (!token) return;
      try {
        const resp = await fetch('/world/accounts/talent-presets', {
          method: 'POST',
          headers: {
            Authorization: 'Bearer ' + token,
            'Content-Type': 'application/json',
          },
          body: JSON.stringify({ action, slot }),
          cache: 'no-store',
        });
        const data = await resp.json().catch(() => ({}));
        if (resp.ok) {
          applyPresetsResponse(data);
          presetsSyncedToken = token;
        }
      } catch {
        // Ignore transient failure.
      }
    };

    let reentrant = false;
    let pointerOnCanvas = false;
    let pointerX = -1;
    let pointerY = -1;
    let cursorForced = false;
    let lastClickAt = 0;
    let longPressTimer = null;
    let longPressSlot = -1;
    let longPressTriggered = false;

    const recentPanels = [];
    const recentSmallSquares = [];
    let lastHideOtherBox = null;
    let settingsRows = [];
    let settingsExtRect = null;
    let talentButtons = [];
    let talentColumnRect = null;
    let wasInOverlay = false;
    let pressedInOverlay = false;
    let dispatchingSynthetic = false;
    let lastTalentsTitleAt = 0;
    let lastTalentsPanel = null;
    let lastTalentsCloseBtn = null;
    let talentsButtonsDrawnFrameAt = 0;

    let autoSwitchProgress = 0;
    let hideDropsProgress = 0;
    let cbAnimInit = false;
    let lastCbAnimAt = 0;

    const offscreenTags = new WeakMap();

    const getMatrix = (ctx) => {
      if (typeof ctx.getTransform === 'function') return ctx.getTransform();
      return { a: 1, b: 0, c: 0, d: 1, e: 0, f: 0 };
    };
    const transformPt = (m, x, y) => ({
      x: m.a * x + m.c * y + m.e,
      y: m.b * x + m.d * y + m.f,
    });
    const parseFontSize = (font) => {
      const m = /([0-9]+(?:\.[0-9]+)?)px/.exec(String(font || ''));
      return m ? Number(m[1]) : 14;
    };
    const parseRgb = (color) => {
      const s = String(color || '').trim().toLowerCase();
      if (s.startsWith('#')) {
        let hex = s.slice(1);
        if (hex.length === 3) hex = hex[0] + hex[0] + hex[1] + hex[1] + hex[2] + hex[2];
        if (hex.length >= 6) {
          return [
            parseInt(hex.slice(0, 2), 16),
            parseInt(hex.slice(2, 4), 16),
            parseInt(hex.slice(4, 6), 16),
          ];
        }
      }
      const m = /^rgba?\(\s*([0-9.]+)\s*,\s*([0-9.]+)\s*,\s*([0-9.]+)/.exec(s);
      if (m) return [Number(m[1]), Number(m[2]), Number(m[3])];
      return null;
    };
    const isGrayColor = (color) => {
      const rgb = parseRgb(color);
      if (!rgb) return false;
      const [r, g, b] = rgb;
      return r >= 120 && r <= 205 && Math.abs(r - g) <= 12 && Math.abs(g - b) <= 12;
    };
    const isReddishColor = (color) => {
      const rgb = parseRgb(color);
      if (!rgb) return false;
      const [r, g, b] = rgb;
      return r >= 150 && r > g * 1.35 && r > b * 1.35 && Math.abs(g - b) <= 45;
    };
    const measureBox = (ctx, text, x, y, fontSize) => {
      const m = getMatrix(ctx);
      const scaleX = Math.max(0.01, Math.hypot(m.a, m.b));
      const scaleY = Math.max(0.01, Math.hypot(m.c, m.d));
      const metrics = typeof ctx.measureText === 'function' ? ctx.measureText(text) : null;
      const widthLocal = Number.isFinite(metrics?.width) ? metrics.width : text.length * fontSize * 0.58;
      let leftLocal = x;
      if (ctx.textAlign === 'center') leftLocal = x - widthLocal / 2;
      else if (ctx.textAlign === 'right' || ctx.textAlign === 'end') leftLocal = x - widthLocal;
      const rightLocal = leftLocal + widthLocal;
      const ascent = Number.isFinite(metrics?.actualBoundingBoxAscent) && metrics.actualBoundingBoxAscent > 0
        ? metrics.actualBoundingBoxAscent
        : fontSize * 0.8;
      const descent = Number.isFinite(metrics?.actualBoundingBoxDescent) && metrics.actualBoundingBoxDescent >= 0
        ? metrics.actualBoundingBoxDescent
        : fontSize * 0.25;
      let topLocal = y - ascent;
      let bottomLocal = y + descent;
      if (ctx.textBaseline === 'top' || ctx.textBaseline === 'hanging') {
        topLocal = y;
        bottomLocal = y + ascent + descent;
      } else if (ctx.textBaseline === 'middle') {
        const half = (ascent + descent) / 2;
        topLocal = y - half;
        bottomLocal = y + half;
      } else if (ctx.textBaseline === 'bottom') {
        topLocal = y - ascent - descent;
        bottomLocal = y;
      }
      const p0 = transformPt(m, leftLocal, topLocal);
      const p1 = transformPt(m, rightLocal, bottomLocal);
      const left = Math.min(p0.x, p1.x);
      const right = Math.max(p0.x, p1.x);
      const top = Math.min(p0.y, p1.y);
      const bottom = Math.max(p0.y, p1.y);
      return {
        left,
        top,
        right,
        bottom,
        width: right - left,
        height: bottom - top,
        cx: (left + right) / 2,
        cy: (top + bottom) / 2,
        scaleX,
        scaleY,
      };
    };

    const roundedPath = (ctx, x, y, w, h, r) => {
      const rad = Math.max(0, Math.min(r, w / 2, h / 2));
      ctx.beginPath();
      if (typeof ctx.roundRect === 'function') {
        ctx.roundRect(x, y, w, h, rad);
      } else {
        ctx.moveTo(x + rad, y);
        ctx.lineTo(x + w - rad, y);
        ctx.quadraticCurveTo(x + w, y, x + w, y + rad);
        ctx.lineTo(x + w, y + h - rad);
        ctx.quadraticCurveTo(x + w, y + h, x + w - rad, y + h);
        ctx.lineTo(x + rad, y + h);
        ctx.quadraticCurveTo(x, y + h, x, y + h - rad);
        ctx.lineTo(x, y + rad);
        ctx.quadraticCurveTo(x, y, x + rad, y);
        ctx.closePath();
      }
    };

    const drawNativeCheckbox = (ctx, cx, cy, outerSize, progress) => {
      // Exact native f2224 checkbox: 25x25 body with lineWidth=4 (total 29 units),
      // #666666 fill, #333333 stroke, and 20*progress #dddddd inner square.
      const s = outerSize / 29;
      const half = 12.5 * s;
      ctx.beginPath();
      if (typeof ctx.rect === 'function') {
        ctx.rect(cx - half, cy - half, 25 * s, 25 * s);
      } else {
        roundedPath(ctx, cx - half, cy - half, 25 * s, 25 * s, 0);
      }
      ctx.fillStyle = '#666666';
      ctx.fill();
      ctx.lineWidth = 4 * s;
      ctx.lineJoin = 'round';
      ctx.strokeStyle = '#333333';
      ctx.stroke();
      const inner = 20 * s * progress;
      if (inner > 0.25) {
        ctx.fillStyle = '#dddddd';
        if (typeof ctx.fillRect === 'function') {
          ctx.fillRect(cx - inner / 2, cy - inner / 2, inner, inner);
        } else {
          roundedPath(ctx, cx - inner / 2, cy - inner / 2, inner, inner, 0);
          ctx.fill();
        }
      }
    };

    const drawExtendedSettingsRows = (ctx, spec) => {
      const { equipBox, entry, fontSize, rowStep, cbOuter, cbCx, panel, alpha, now } = spec;
      const u = Math.max(0.4, fontSize / 15);
      const row1Cy = equipBox.cy + rowStep;
      const row2Cy = equipBox.cy + rowStep * 2;
      const bottomPad = Math.max(16 * u, rowStep * 0.52);
      const newBottom = row2Cy + cbOuter / 2 + bottomPad;

      reentrant = true;
      try {
        const dt = cbAnimInit ? Math.max(0, Math.min(250, now - lastCbAnimAt)) : 0;
        const decay = cbAnimInit ? Math.exp(-0.030649537425959442 * dt) : 0;
        const t1 = prefsState.autoSwitchTalents ? 1 : 0;
        const t2 = prefsState.hideLowRarityDrops ? 1 : 0;
        if (!cbAnimInit) {
          autoSwitchProgress = t1;
          hideDropsProgress = t2;
          cbAnimInit = true;
        } else {
          autoSwitchProgress += (t1 - autoSwitchProgress) * (1 - decay);
          hideDropsProgress += (t2 - hideDropsProgress) * (1 - decay);
          if (Math.abs(t1 - autoSwitchProgress) < 0.0005) autoSwitchProgress = t1;
          if (Math.abs(t2 - hideDropsProgress) < 0.0005) hideDropsProgress = t2;
        }
        lastCbAnimAt = now;

        ctx.save();
        ctx.setTransform(1, 0, 0, 1, 0, 0);
        ctx.globalAlpha = alpha;
        const labelFontSize = Math.max(11, fontSize);
        ctx.font = `700 ${labelFontSize}px Game, Ubuntu, Microsoft YaHei, sans-serif`;

        const maxLabelW = Math.max(
          ctx.measureText(entry.autoSwitch).width,
          ctx.measureText(entry.hideDrops).width,
        );
        const panelLeft = panel ? panel.left : Math.max(4, cbCx - cbOuter * 1.45);
        const panelRight = panel
          ? Math.max(panel.right, equipBox.left + maxLabelW + 18 * u)
          : equipBox.left + maxLabelW + 26 * u;
        const oldBottom = panel ? panel.bottom : equipBox.cy + cbOuter * 0.95;
        const strokeW = panel && panel.lineWidth > 0 ? panel.lineWidth : Math.max(4, 5 * u);
        const halfStroke = strokeW / 2;
        const radius = panel && panel.radius > 0 ? panel.radius : 3 * u;
        const panelFill = panel?.fillStyle || '#aaaaaa';
        const panelStroke = panel?.strokeStyle || '#8a8a8a';

        if (newBottom > oldBottom - 4) {
          // Overlap above oldBottom so the original bottom border line is completely covered.
          const joinY = Math.min(oldBottom - strokeW - 3, equipBox.cy + cbOuter * 0.58);
          const extH = newBottom - joinY;
          const r = Math.min(radius, extH / 2, (panelRight - panelLeft) / 2);

          // Fill seamless body extension inside the left/right strokes.
          ctx.beginPath();
          ctx.moveTo(panelLeft + halfStroke - 0.5, joinY);
          ctx.lineTo(panelRight - halfStroke + 0.5, joinY);
          ctx.lineTo(panelRight - halfStroke + 0.5, newBottom - r);
          ctx.quadraticCurveTo(panelRight - halfStroke + 0.5, newBottom, panelRight - r, newBottom);
          ctx.lineTo(panelLeft + r, newBottom);
          ctx.quadraticCurveTo(panelLeft + halfStroke - 0.5, newBottom, panelLeft + halfStroke - 0.5, newBottom - r);
          ctx.closePath();
          ctx.fillStyle = panelFill;
          ctx.fill();

          // Stroke only left, bottom, and right borders matching native outer border.
          ctx.beginPath();
          ctx.moveTo(panelLeft, joinY);
          ctx.lineTo(panelLeft, newBottom - r);
          ctx.quadraticCurveTo(panelLeft, newBottom, panelLeft + r, newBottom);
          ctx.lineTo(panelRight - r, newBottom);
          ctx.quadraticCurveTo(panelRight, newBottom, panelRight, newBottom - r);
          ctx.lineTo(panelRight, joinY);
          ctx.strokeStyle = panelStroke;
          ctx.lineWidth = strokeW;
          ctx.lineJoin = 'round';
          ctx.lineCap = 'butt';
          ctx.stroke();
        }

        settingsExtRect = {
          left: panelLeft - 2,
          top: Math.min(oldBottom - strokeW - 3, equipBox.cy + cbOuter * 0.58),
          right: panelRight + 2,
          bottom: newBottom + 2,
          time: now,
        };

        const drawRow = (key, cy, progress, label) => {
          drawNativeCheckbox(ctx, cbCx, cy, cbOuter, progress);
          ctx.textAlign = 'left';
          ctx.textBaseline = 'middle';
          ctx.lineJoin = 'round';
          ctx.miterLimit = 2;
          ctx.lineWidth = Math.max(1.5, labelFontSize * 0.145);
          ctx.strokeStyle = '#000000';
          ctx.strokeText(label, equipBox.left, cy + 0.5 * u);
          ctx.fillStyle = '#ffffff';
          ctx.fillText(label, equipBox.left, cy + 0.5 * u);
          const textW = ctx.measureText(label).width;
          return {
            key,
            left: cbCx - cbOuter / 2 - 4 * u,
            top: cy - cbOuter / 2 - 4 * u,
            right: Math.max(equipBox.left + textW + 6 * u, cbCx + cbOuter / 2 + 4 * u),
            bottom: cy + cbOuter / 2 + 4 * u,
            cbLeft: cbCx - cbOuter / 2,
            cbTop: cy - cbOuter / 2,
            cbRight: cbCx + cbOuter / 2,
            cbBottom: cy + cbOuter / 2,
            time: now,
          };
        };

        settingsRows = [
          drawRow('autoSwitchTalents', row1Cy, autoSwitchProgress, entry.autoSwitch),
          drawRow('hideLowRarityDrops', row2Cy, hideDropsProgress, entry.hideDrops),
        ];
        ctx.restore();
      } finally {
        reentrant = false;
      }
    };

    const isCloseButtonColor = (color) => {
      const rgb = parseRgb(color);
      if (!rgb) return false;
      const [r, g, b] = rgb;
      return r >= 105 && r > g * 1.25 && r > b * 1.25 && Math.abs(g - b) <= 55;
    };

    const isTopRightCloseBtn = (sq, rp) => (
      Boolean(rp) &&
      sq.width >= 12 && sq.width <= 44 &&
      sq.height >= 12 && sq.height <= 44 &&
      Math.abs(sq.width - sq.height) <= 5 &&
      sq.right <= rp.right + 6 &&
      sq.left >= rp.right - Math.max(80, rp.width * 0.22) &&
      sq.top >= rp.top - 6 &&
      sq.bottom <= rp.top + Math.max(80, rp.height * 0.22)
    );

    const matchesCachedCloseBtn = (cb, rp) => (
      Boolean(cb && rp) &&
      Math.abs((cb.panelRight ?? -1e9) - rp.right) <= 4 &&
      Math.abs((cb.panelTop ?? -1e9) - rp.top) <= 4 &&
      Math.abs((cb.panelWidth ?? -1e9) - rp.width) <= 6
    );

    const drawTalentPresetButtons = (ctx, panel, closeBtn, now) => {
      if (!panel) return;
      void syncTalentPresets();

      const alpha = Number.isFinite(ctx.globalAlpha) ? Math.max(0, Math.min(1, ctx.globalAlpha)) : 1;
      if (alpha <= 0.05) return;

      // Match the native red X close button size, border, radius, and horizontal center,
      // placing buttons 1..5 directly vertically underneath X.
      const u = Math.max(0.55, panel.width / 580);
      const validClose = closeBtn && closeBtn.width >= 12 && closeBtn.width <= 44;
      const borderW = validClose && closeBtn.lineWidth > 0
        ? Math.max(2.5, Math.min(5.5, closeBtn.lineWidth))
        : Math.max(3.6, 4.4 * u);
      const btnSize = validClose
        ? Math.max(14, Math.min(34, (closeBtn.width + closeBtn.height) / 2))
        : Math.round(21.5 * u);
      const closeInset = Math.round(13 * u);
      const rawLeft = validClose
        ? closeBtn.cx - btnSize / 2
        : panel.right - closeInset - btnSize - borderW * 0.5;
      const maxVisibleLeft = ctx.canvas.width - btnSize - borderW * 0.5 - 2;
      const btnLeft = Math.max(
        panel.left + 8,
        Math.min(rawLeft, maxVisibleLeft),
      );
      const visualGapTop = Math.max(4, Math.round(btnSize * 0.22));
      const visualGapBtn = Math.max(3, Math.round(btnSize * 0.16));
      const stepY = btnSize + borderW + visualGapBtn;
      const startTop = validClose
        ? closeBtn.bottom + borderW + visualGapTop
        : panel.top + closeInset + btnSize + borderW * 2 + visualGapTop;
      const radius = validClose && closeBtn.radius > 0
        ? closeBtn.radius
        : Math.max(3, Math.round(btnSize * 0.2));

      reentrant = true;
      try {
        ctx.save();
        ctx.setTransform(1, 0, 0, 1, 0, 0);
        ctx.globalAlpha = alpha;
        const buttons = [];
        let hoveredBtn = null;

        for (let slot = 0; slot < 5; ++slot) {
          const top = startTop + slot * stepY;
          const rect = {
            slot,
            left: btnLeft,
            top,
            right: btnLeft + btnSize,
            bottom: top + btnSize,
            time: now,
          };
          buttons.push(rect);
          const info = presetsState.slots[slot];
          const saved = Boolean(info?.saved);
          const active = presetsState.activeSlot === slot && saved;
          const hover = pointerOnCanvas &&
            pointerX >= rect.left - borderW * 0.5 && pointerX <= rect.right + borderW * 0.5 &&
            pointerY >= rect.top - borderW * 0.5 && pointerY <= rect.bottom + borderW * 0.5;
          if (hover) hoveredBtn = { rect, info, saved, active };

          // Match native florr.io blue button palette (#5a9fdb body, #4981b1 border,
          // #518fc5 active) and native draw order: stroke() BEFORE fill() so only the
          // outer half of borderW is visible (~2px crisp border, full bright body).
          const fill = hover
            ? '#69ace6'
            : active
              ? '#518fc5'
              : '#5a9fdb';
          const border = '#4981b1';

          roundedPath(ctx, rect.left, rect.top, btnSize, btnSize, radius);
          ctx.lineWidth = borderW;
          ctx.lineJoin = 'round';
          ctx.strokeStyle = border;
          ctx.stroke();
          ctx.fillStyle = fill;
          ctx.fill();

          const numSize = Math.max(11, Math.round(btnSize * 0.62));
          ctx.font = `700 ${numSize}px Game, Ubuntu, Microsoft YaHei, sans-serif`;
          ctx.textAlign = 'center';
          ctx.textBaseline = 'middle';
          ctx.lineJoin = 'round';
          ctx.miterLimit = 2;
          ctx.lineWidth = Math.max(1.5, numSize * 0.16);
          ctx.strokeStyle = '#000000';
          const label = String(slot + 1);
          const cx = rect.left + btnSize / 2;
          const cy = rect.top + btnSize / 2 + 0.5;
          ctx.strokeText(label, cx, cy);
          ctx.fillStyle = active ? '#ffdf48' : saved ? '#ffffff' : '#dceeff';
          ctx.fillText(label, cx, cy);
        }

        talentButtons = buttons;
        talentColumnRect = {
          left: btnLeft - borderW - 4,
          top: startTop - borderW - 4,
          right: btnLeft + btnSize + borderW + 4,
          bottom: startTop + 4 * stepY + btnSize + borderW + 4,
          time: now,
        };

        const strings = i18nByLang.get(activeLang) || settingsI18n[0];
        if (hoveredBtn) {
          const { rect, info, saved } = hoveredBtn;
          const title = strings.presetTitle(rect.slot + 1);
          const sub = saved ? strings.savedHint(info.count) : strings.emptyHint;
          const tSize = Math.max(11, Math.round(13 * u));
          const sSize = Math.max(10, Math.round(11 * u));
          ctx.font = `700 ${tSize}px Game, Ubuntu, Microsoft YaHei, sans-serif`;
          const w1 = ctx.measureText(title).width;
          ctx.font = `700 ${sSize}px Game, Ubuntu, Microsoft YaHei, sans-serif`;
          const w2 = ctx.measureText(sub).width;
          const padX = Math.round(9 * u);
          const padY = Math.round(6 * u);
          const tipW = Math.max(w1, w2) + padX * 2;
          const tipH = tSize + sSize + padY * 2 + Math.round(4 * u);
          const tipX = Math.max(panel.left + 8, rect.left - tipW - Math.round(8 * u));
          const tipY = Math.max(panel.top + 8, rect.top + btnSize / 2 - tipH / 2);
          roundedPath(ctx, tipX, tipY, tipW, tipH, 6);
          ctx.fillStyle = 'rgba(0, 0, 0, 0.72)';
          ctx.fill();
          ctx.textAlign = 'left';
          ctx.textBaseline = 'top';
          ctx.font = `700 ${tSize}px Game, Ubuntu, Microsoft YaHei, sans-serif`;
          ctx.fillStyle = '#ffffff';
          ctx.fillText(title, tipX + padX, tipY + padY);
          ctx.font = `700 ${sSize}px Game, Ubuntu, Microsoft YaHei, sans-serif`;
          ctx.fillStyle = saved ? '#9be0ff' : '#cccccc';
          ctx.fillText(sub, tipX + padX, tipY + padY + tSize + Math.round(3 * u));
        }

        ctx.restore();
      } finally {
        reentrant = false;
      }
    };

    let saveDepth = 0;
    const clipDepths = [];
    let pendingSettingsSpec = null;
    let lastSettingsSpec = null;
    let pendingTalentsSpec = null;

    const flushUnclippedOverlays = (ctx, forceTalents = false) => {
      if (pendingSettingsSpec && clipDepths.length <= pendingSettingsSpec.targetClips) {
        const spec = pendingSettingsSpec;
        pendingSettingsSpec = null;
        lastSettingsSpec = spec;
        drawExtendedSettingsRows(ctx, spec);
      }
      if (pendingTalentsSpec && clipDepths.length <= pendingTalentsSpec.targetClips &&
          (pendingTalentsSpec.closeBtnReady || forceTalents || saveDepth === 0)) {
        const spec = pendingTalentsSpec;
        pendingTalentsSpec = null;
        talentsButtonsDrawnFrameAt = spec.now;
        drawTalentPresetButtons(ctx, spec.panel, spec.closeBtn || spec.cachedCloseBtn, spec.now);
      }
    };

    const recordFilledBounds = (ctx, left, top, right, bottom, radius) => {
      const width = right - left;
      const height = bottom - top;
      const now = performance.now();
      const fill = typeof ctx.fillStyle === 'string' ? ctx.fillStyle : '';
      const stroke = typeof ctx.strokeStyle === 'string' ? ctx.strokeStyle : '';
      const m = getMatrix(ctx);
      const scaleY = Math.max(0.01, Math.hypot(m.c, m.d));
      const lw = (Number(ctx.lineWidth) || 0) * scaleY;

      if (width >= 12 && width <= 56 && height >= 12 && height <= 56 && Math.abs(width - height) <= 6) {
        const sq = {
          left, top, right, bottom, width, height,
          cx: (left + right) / 2, cy: (top + bottom) / 2,
          radius: radius * scaleY, lineWidth: lw,
          fillStyle: fill, strokeStyle: stroke, stroked: false, time: now,
        };
        recentSmallSquares.push(sq);
        if (recentSmallSquares.length > 128) recentSmallSquares.shift();
        if (isCloseButtonColor(fill)) {
          if (pendingTalentsSpec && isTopRightCloseBtn(sq, pendingTalentsSpec.panel)) {
            pendingTalentsSpec.closeBtn = sq;
            lastTalentsCloseBtn = {
              ...sq,
              panelRight: pendingTalentsSpec.panel.right,
              panelTop: pendingTalentsSpec.panel.top,
              panelWidth: pendingTalentsSpec.panel.width,
            };
          } else if (lastTalentsPanel && now - lastTalentsTitleAt <= 80 && isTopRightCloseBtn(sq, lastTalentsPanel)) {
            lastTalentsCloseBtn = {
              ...sq,
              panelRight: lastTalentsPanel.right,
              panelTop: lastTalentsPanel.top,
              panelWidth: lastTalentsPanel.width,
            };
          }
        }
      }

      if (width >= 180 && height >= 160) {
        const kind = isGrayColor(fill) ? 'gray' : isReddishColor(fill) ? 'red' : null;
        if (kind) {
          recentPanels.push({
            kind, left, top, right, bottom, width, height,
            radius: radius * scaleY, lineWidth: lw,
            fillStyle: fill, strokeStyle: stroke, time: now,
          });
          if (recentPanels.length > 48) recentPanels.shift();
        }
      }
    };

    const recordStrokedBounds = (ctx, left, top, right, bottom, radius) => {
      const width = right - left;
      const height = bottom - top;
      const now = performance.now();
      const stroke = typeof ctx.strokeStyle === 'string' ? ctx.strokeStyle : '';
      const m = getMatrix(ctx);
      const scaleY = Math.max(0.01, Math.hypot(m.c, m.d));
      const lw = (Number(ctx.lineWidth) || 0) * scaleY;

      for (let i = recentPanels.length - 1; i >= 0; --i) {
        const p = recentPanels[i];
        if (now - p.time > 40) break;
        if (Math.abs(p.left - left) <= 5 && Math.abs(p.top - top) <= 5 &&
            Math.abs(p.width - width) <= 5 && Math.abs(p.height - height) <= 5) {
          p.strokeStyle = stroke;
          p.lineWidth = lw;
          break;
        }
      }
      if (lastSettingsSpec && now - lastSettingsSpec.now <= 35 &&
          clipDepths.length <= lastSettingsSpec.targetClips &&
          width >= 180 && height >= 160 && isGrayColor(stroke)) {
        const sp = lastSettingsSpec.panel;
        if (!sp || (Math.abs(sp.left - left) <= 12 && Math.abs(sp.right - right) <= 12 &&
                    Math.abs(sp.bottom - bottom) <= 16)) {
          const spec = lastSettingsSpec;
          lastSettingsSpec = null;
          spec.panel = {
            ...(spec.panel || { kind: 'gray', fillStyle: '#aaaaaa', radius: 3 }),
            left,
            top,
            right,
            bottom,
            width,
            height,
            strokeStyle: stroke,
            lineWidth: lw,
          };
          drawExtendedSettingsRows(ctx, spec);
        }
      }
      if (width >= 12 && width <= 56 && height >= 12 && height <= 56 && Math.abs(width - height) <= 6) {
        let matchedFill = null;
        for (let i = recentSmallSquares.length - 1; i >= 0; --i) {
          const prev = recentSmallSquares[i];
          if (now - prev.time > 30) break;
          if (Math.abs(prev.left - left) <= 2 && Math.abs(prev.top - top) <= 2 &&
              Math.abs(prev.width - width) <= 2 && Math.abs(prev.height - height) <= 2) {
            matchedFill = prev;
            break;
          }
        }
        const sq = {
          left, top, right, bottom, width, height,
          cx: (left + right) / 2, cy: (top + bottom) / 2,
          radius: radius > 0 ? radius * scaleY : (matchedFill?.radius || 0),
          lineWidth: lw,
          fillStyle: matchedFill?.fillStyle || '',
          strokeStyle: stroke,
          stroked: true,
          time: now,
        };
        recentSmallSquares.push(sq);
        if (recentSmallSquares.length > 128) recentSmallSquares.shift();
        const reddishClose = isCloseButtonColor(stroke) || isCloseButtonColor(sq.fillStyle);
        if (reddishClose && pendingTalentsSpec && isTopRightCloseBtn(sq, pendingTalentsSpec.panel)) {
          pendingTalentsSpec.closeBtn = sq;
          pendingTalentsSpec.closeBtnReady = true;
          lastTalentsCloseBtn = {
            ...sq,
            panelRight: pendingTalentsSpec.panel.right,
            panelTop: pendingTalentsSpec.panel.top,
            panelWidth: pendingTalentsSpec.panel.width,
          };
          if (clipDepths.length <= pendingTalentsSpec.targetClips) {
            flushUnclippedOverlays(ctx);
          }
        } else if (reddishClose && lastTalentsPanel && now - lastTalentsTitleAt <= 80 && isTopRightCloseBtn(sq, lastTalentsPanel)) {
          lastTalentsCloseBtn = {
            ...sq,
            panelRight: lastTalentsPanel.right,
            panelTop: lastTalentsPanel.top,
            panelWidth: lastTalentsPanel.width,
          };
        }
      }
    };

    const queueExtendedSettings = (ctx, equipBox, entry, fontSize, now) => {
      activeLang = entry.lang;
      void syncPreferences();
      const alpha = Number.isFinite(ctx.globalAlpha) ? Math.max(0, Math.min(1, ctx.globalAlpha)) : 1;
      if (alpha <= 0.05) return;

      const u = Math.max(0.4, fontSize / 15);
      const validHide = lastHideOtherBox && now - lastHideOtherBox.time <= 60 &&
        equipBox.cy > lastHideOtherBox.cy + 12 * u && equipBox.cy - lastHideOtherBox.cy < 90 * u;
      const rowStep = validHide ? equipBox.cy - lastHideOtherBox.cy : Math.round(33 * u);

      let nativeCb = null;
      for (let i = recentSmallSquares.length - 1; i >= 0; --i) {
        const sq = recentSmallSquares[i];
        if (now - sq.time > 60) break;
        if (sq.right <= equipBox.left + 6 * u && sq.left >= equipBox.left - 80 * u &&
            Math.abs(sq.cy - equipBox.cy) <= rowStep * 0.5) {
          if (sq.stroked && (!nativeCb || !nativeCb.stroked || sq.width > nativeCb.width)) {
            nativeCb = sq;
          } else if (!nativeCb || (!nativeCb.stroked && sq.width > nativeCb.width)) {
            nativeCb = sq;
          }
        }
      }
      const cbOuter = nativeCb ? Math.max(16 * u, Math.min(48 * u, nativeCb.width + (nativeCb.lineWidth || 3 * u))) : 23 * u;
      const cbCx = nativeCb ? nativeCb.cx : equipBox.left - cbOuter * 0.88;

      let panel = null;
      for (let i = recentPanels.length - 1; i >= 0; --i) {
        const p = recentPanels[i];
        if (now - p.time > 60) break;
        if (p.kind !== 'gray') continue;
        if (equipBox.left >= p.left && equipBox.right <= p.right + 40 * u &&
            equipBox.cy >= p.top && equipBox.cy <= p.bottom + 15 * u) {
          if (!panel || p.height > panel.height) panel = p;
        }
      }

      const targetClips = Math.max(0, clipDepths.length - 1);
      pendingSettingsSpec = {
        equipBox, entry, fontSize, rowStep, cbOuter, cbCx, panel, alpha, now, targetClips,
      };
      if (clipDepths.length <= targetClips) {
        flushUnclippedOverlays(ctx);
      }
    };

    const handleLabelObserved = (ctx, trimmed, box, fontSize, now) => {
      if (hideOtherByText.has(trimmed)) {
        lastHideOtherBox = { ...box, time: now };
        return;
      }
      const equipEntry = equipDropsByText.get(trimmed);
      if (equipEntry) {
        queueExtendedSettings(ctx, box, equipEntry, fontSize, now);
        return;
      }
      const talentLang = talentTitleToLang.get(trimmed);
      if (talentLang) {
        activeLang = talentLang;
        let redPanel = null;
        for (let i = recentPanels.length - 1; i >= 0; --i) {
          const p = recentPanels[i];
          if (now - p.time > 60) break;
          if (p.kind !== 'red') continue;
          if (box.cx >= p.left && box.cx <= p.right && box.cy >= p.top && box.cy <= p.top + Math.max(90, p.height * 0.25)) {
            if (!redPanel || p.width * p.height > redPanel.width * redPanel.height) redPanel = p;
          }
        }
        if (redPanel) {
          lastTalentsTitleAt = now;
          lastTalentsPanel = redPanel;
          let closeBtn = null;
          for (let i = recentSmallSquares.length - 1; i >= 0; --i) {
            const sq = recentSmallSquares[i];
            if (now - sq.time > 60) break;
            if ((isCloseButtonColor(sq.strokeStyle) || isCloseButtonColor(sq.fillStyle)) &&
                isTopRightCloseBtn(sq, redPanel)) {
              closeBtn = sq;
              break;
            }
          }
          if (closeBtn) {
            lastTalentsCloseBtn = {
              ...closeBtn,
              panelRight: redPanel.right,
              panelTop: redPanel.top,
              panelWidth: redPanel.width,
            };
          }
          const cachedCloseBtn = matchesCachedCloseBtn(lastTalentsCloseBtn, redPanel)
            ? lastTalentsCloseBtn
            : null;
          const targetClips = Math.max(0, clipDepths.length - 1);
          pendingTalentsSpec = {
            panel: redPanel,
            closeBtn,
            cachedCloseBtn,
            closeBtnReady: Boolean(closeBtn),
            now,
            targetClips,
          };
          if (clipDepths.length === 0 && closeBtn) {
            flushUnclippedOverlays(ctx);
          }
        }
      }
    };

    const patchProto = (proto) => {
      if (!proto) return;
      let pathMinX = Infinity;
      let pathMinY = Infinity;
      let pathMaxX = -Infinity;
      let pathMaxY = -Infinity;
      let pathRadius = 0;
      let pathCanvas = null;

      const resetPath = (canvas) => {
        pathMinX = Infinity;
        pathMinY = Infinity;
        pathMaxX = -Infinity;
        pathMaxY = -Infinity;
        pathRadius = 0;
        pathCanvas = canvas;
      };
      const addPathPoint = (ctx, x, y) => {
        const m = getMatrix(ctx);
        const pt = transformPt(m, x, y);
        if (pt.x < pathMinX) pathMinX = pt.x;
        if (pt.x > pathMaxX) pathMaxX = pt.x;
        if (pt.y < pathMinY) pathMinY = pt.y;
        if (pt.y > pathMaxY) pathMaxY = pt.y;
      };
      const hasValidPath = (canvas) => (
        pathCanvas === canvas && Number.isFinite(pathMinX) && pathMaxX > pathMinX && pathMaxY > pathMinY
      );

      const origSave = proto.save;
      if (typeof origSave === 'function') {
        proto.save = function () {
          if (!reentrant && this.canvas?.id === 'canvas') ++saveDepth;
          return origSave.call(this);
        };
      }
      const origClip = proto.clip;
      if (typeof origClip === 'function') {
        proto.clip = function (...args) {
          const res = origClip.apply(this, args);
          if (!reentrant && this.canvas?.id === 'canvas') clipDepths.push(saveDepth);
          return res;
        };
      }
      const origRestore = proto.restore;
      if (typeof origRestore === 'function') {
        proto.restore = function () {
          const res = origRestore.call(this);
          if (!reentrant && this.canvas?.id === 'canvas') {
            saveDepth = Math.max(0, saveDepth - 1);
            while (clipDepths.length > 0 && clipDepths[clipDepths.length - 1] > saveDepth) {
              clipDepths.pop();
            }
            if (pendingSettingsSpec || pendingTalentsSpec) {
              flushUnclippedOverlays(this);
            }
          }
          return res;
        };
      }
      const origBeginPath = proto.beginPath;
      if (typeof origBeginPath === 'function') {
        proto.beginPath = function () {
          if (!reentrant && this.canvas?.id === 'canvas') resetPath(this.canvas);
          return origBeginPath.call(this);
        };
      }
      for (const fn of ['moveTo', 'lineTo']) {
        const orig = proto[fn];
        if (typeof orig === 'function') {
          proto[fn] = function (x, y) {
            if (!reentrant && this.canvas?.id === 'canvas') addPathPoint(this, x, y);
            return orig.call(this, x, y);
          };
        }
      }
      const origQuad = proto.quadraticCurveTo;
      if (typeof origQuad === 'function') {
        proto.quadraticCurveTo = function (cpx, cpy, x, y) {
          if (!reentrant && this.canvas?.id === 'canvas') {
            addPathPoint(this, cpx, cpy);
            addPathPoint(this, x, y);
          }
          return origQuad.call(this, cpx, cpy, x, y);
        };
      }
      const origBezier = proto.bezierCurveTo;
      if (typeof origBezier === 'function') {
        proto.bezierCurveTo = function (cp1x, cp1y, cp2x, cp2y, x, y) {
          if (!reentrant && this.canvas?.id === 'canvas') {
            addPathPoint(this, cp1x, cp1y);
            addPathPoint(this, cp2x, cp2y);
            addPathPoint(this, x, y);
          }
          return origBezier.call(this, cp1x, cp1y, cp2x, cp2y, x, y);
        };
      }
      const origArcTo = proto.arcTo;
      if (typeof origArcTo === 'function') {
        proto.arcTo = function (x1, y1, x2, y2, r) {
          if (!reentrant && this.canvas?.id === 'canvas') {
            addPathPoint(this, x1, y1);
            addPathPoint(this, x2, y2);
            if (Number.isFinite(r) && r > 0 && pathRadius === 0) pathRadius = r;
          }
          return origArcTo.call(this, x1, y1, x2, y2, r);
        };
      }
      const origRect = proto.rect;
      if (typeof origRect === 'function') {
        proto.rect = function (x, y, w, h) {
          if (!reentrant && this.canvas?.id === 'canvas') {
            pathCanvas = this.canvas;
            addPathPoint(this, x, y);
            addPathPoint(this, x + w, y + h);
          }
          return origRect.call(this, x, y, w, h);
        };
      }
      const origRoundRect = proto.roundRect;
      if (typeof origRoundRect === 'function') {
        proto.roundRect = function (x, y, w, h, radii) {
          if (!reentrant && this.canvas?.id === 'canvas') {
            pathCanvas = this.canvas;
            addPathPoint(this, x, y);
            addPathPoint(this, x + w, y + h);
            const r = radii && typeof radii === 'object' && 'length' in radii
              ? Number(radii[0])
              : Number(radii);
            if (Number.isFinite(r) && r > 0) pathRadius = r;
          }
          return origRoundRect.call(this, x, y, w, h, radii);
        };
      }
      const origFillRect = proto.fillRect;
      if (typeof origFillRect === 'function') {
        proto.fillRect = function (x, y, w, h) {
          const res = origFillRect.call(this, x, y, w, h);
          if (!reentrant && this.canvas?.id === 'canvas') {
            const m = getMatrix(this);
            const p0 = transformPt(m, x, y);
            const p1 = transformPt(m, x + w, y + h);
            recordFilledBounds(this, Math.min(p0.x, p1.x), Math.min(p0.y, p1.y), Math.max(p0.x, p1.x), Math.max(p0.y, p1.y), 0);
          }
          return res;
        };
      }
      const origStrokeRect = proto.strokeRect;
      if (typeof origStrokeRect === 'function') {
        proto.strokeRect = function (x, y, w, h) {
          const res = origStrokeRect.call(this, x, y, w, h);
          if (!reentrant && this.canvas?.id === 'canvas') {
            const m = getMatrix(this);
            const p0 = transformPt(m, x, y);
            const p1 = transformPt(m, x + w, y + h);
            recordStrokedBounds(this, Math.min(p0.x, p1.x), Math.min(p0.y, p1.y), Math.max(p0.x, p1.x), Math.max(p0.y, p1.y), 0);
          }
          return res;
        };
      }
      const origFill = proto.fill;
      if (typeof origFill === 'function') {
        proto.fill = function (...args) {
          const res = origFill.apply(this, args);
          const usesCurrentPath = args.length === 0 || typeof args[0] === 'string';
          if (!reentrant && usesCurrentPath && this.canvas?.id === 'canvas' && hasValidPath(this.canvas)) {
            recordFilledBounds(this, pathMinX, pathMinY, pathMaxX, pathMaxY, pathRadius);
          }
          return res;
        };
      }
      const origStroke = proto.stroke;
      if (typeof origStroke === 'function') {
        proto.stroke = function (...args) {
          const res = origStroke.apply(this, args);
          const usesCurrentPath = args.length === 0;
          if (!reentrant && usesCurrentPath && this.canvas?.id === 'canvas' && hasValidPath(this.canvas)) {
            recordStrokedBounds(this, pathMinX, pathMinY, pathMaxX, pathMaxY, pathRadius);
          }
          return res;
        };
      }
      const origFillText = proto.fillText;
      if (typeof origFillText === 'function') {
        proto.fillText = function (text, x, y, ...rest) {
          const res = origFillText.call(this, text, x, y, ...rest);
          if (reentrant || !this.canvas) return res;
          const trimmed = String(text ?? '').trim();
          if (!trimmed) return res;
          const interesting = hideOtherByText.has(trimmed) || equipDropsByText.has(trimmed) ||
            talentTitleToLang.has(trimmed);
          if (!interesting) return res;
          const fontSize = parseFontSize(this.font);
          const box = measureBox(this, trimmed, x, y, fontSize);
          if (this.canvas.id === 'canvas') {
            handleLabelObserved(this, trimmed, box, fontSize * box.scaleY, performance.now());
          } else {
            let list = offscreenTags.get(this.canvas);
            if (!list) {
              list = [];
              offscreenTags.set(this.canvas, list);
            }
            if (this.canvas.width <= 320 && this.canvas.height <= 80) list.length = 0;
            list.push({ text: trimmed, left: box.left, top: box.top, right: box.right, bottom: box.bottom, cx: box.cx, cy: box.cy, fontSize: fontSize * box.scaleY });
            if (list.length > 32) list.shift();
          }
          return res;
        };
      }
      const origClearRect = proto.clearRect;
      if (typeof origClearRect === 'function') {
        proto.clearRect = function (x, y, w, h) {
          const res = origClearRect.call(this, x, y, w, h);
          if (reentrant || !this.canvas) return res;
          if (this.canvas.id === 'canvas') {
            if (w >= this.canvas.width * 0.9 && h >= this.canvas.height * 0.9) {
              recentPanels.length = 0;
              recentSmallSquares.length = 0;
              pendingSettingsSpec = null;
              pendingTalentsSpec = null;
              saveDepth = 0;
              clipDepths.length = 0;
            }
          } else if (w >= this.canvas.width * 0.9 && h >= this.canvas.height * 0.9) {
            offscreenTags.delete(this.canvas);
          }
          return res;
        };
      }
    };

    patchProto(CanvasRenderingContext2D.prototype);
    if (typeof OffscreenCanvasRenderingContext2D !== 'undefined') {
      patchProto(OffscreenCanvasRenderingContext2D.prototype);
    }

    const origDrawImage = CanvasRenderingContext2D.prototype.drawImage;
    if (typeof origDrawImage === 'function') {
      CanvasRenderingContext2D.prototype.drawImage = function (...args) {
        const res = origDrawImage.apply(this, args);
        if (reentrant || this.canvas?.id !== 'canvas') return res;
        const source = args[0];
        const list = source ? offscreenTags.get(source) : undefined;
        if (!list || list.length === 0) return res;
        const srcW = Number(source.width) || 0;
        const srcH = Number(source.height) || 0;
        if (srcW <= 0 || srcH <= 0) return res;
        let sx = 0, sy = 0, sw = srcW, sh = srcH, dx, dy, dw, dh;
        if (args.length === 3) {
          dx = args[1]; dy = args[2]; dw = srcW; dh = srcH;
        } else if (args.length === 5) {
          dx = args[1]; dy = args[2]; dw = args[3]; dh = args[4];
        } else if (args.length >= 9) {
          sx = args[1]; sy = args[2]; sw = args[3]; sh = args[4];
          dx = args[5]; dy = args[6]; dw = args[7]; dh = args[8];
        } else {
          return res;
        }
        if (!(sw > 0 && sh > 0 && dw > 0 && dh > 0)) return res;
        const m = getMatrix(this);
        const rx = dw / sw;
        const ry = dh / sh;
        const scaleY = Math.max(0.01, Math.hypot(m.c, m.d));
        const now = performance.now();
        for (let i = 0; i < list.length; ++i) {
          const item = list[i];
          if (item.cx < sx - 4 || item.cx > sx + sw + 4 || item.cy < sy - 4 || item.cy > sy + sh + 4) continue;
          const p0 = transformPt(m, dx + (item.left - sx) * rx, dy + (item.top - sy) * ry);
          const p1 = transformPt(m, dx + (item.right - sx) * rx, dy + (item.bottom - sy) * ry);
          const box = {
            left: Math.min(p0.x, p1.x),
            right: Math.max(p0.x, p1.x),
            top: Math.min(p0.y, p1.y),
            bottom: Math.max(p0.y, p1.y),
          };
          box.width = box.right - box.left;
          box.height = box.bottom - box.top;
          box.cx = (box.left + box.right) / 2;
          box.cy = (box.top + box.bottom) / 2;
          handleLabelObserved(this, item.text, box, item.fontSize * ry * scaleY, now);
        }
        return res;
      };
    }

    // Fallback draw if Talents title was seen and its X close button wasn't caught by stroke().
    const origPre = runtime.preMainLoop;
    runtime.preMainLoop = function (...args) {
      const now = performance.now();
      const canvas = document.getElementById('canvas');
      const ctx = canvas?.getContext?.('2d');
      if (ctx && pendingTalentsSpec && now - pendingTalentsSpec.now <= 80) {
        flushUnclippedOverlays(ctx, true);
      } else if (ctx && lastTalentsPanel && now - lastTalentsTitleAt <= 80 && now - talentsButtonsDrawnFrameAt >= 12) {
        const cb = matchesCachedCloseBtn(lastTalentsCloseBtn, lastTalentsPanel) ? lastTalentsCloseBtn : null;
        drawTalentPresetButtons(ctx, lastTalentsPanel, cb, now);
      }
      return origPre?.apply(this, args);
    };

    const eventPoint = (event) => {
      const canvas = document.getElementById('canvas');
      if (!canvas) return null;
      const touch = event.changedTouches?.[0] ?? event.touches?.[0];
      const cx = event.clientX ?? touch?.clientX;
      const cy = event.clientY ?? touch?.clientY;
      if (!Number.isFinite(cx) || !Number.isFinite(cy)) return null;
      const rect = typeof canvas.getBoundingClientRect === 'function' ? canvas.getBoundingClientRect() : null;
      if (!rect || !rect.width || !rect.height) return null;
      return {
        canvas,
        x: (cx - rect.left) * canvas.width / rect.width,
        y: (cy - rect.top) * canvas.height / rect.height,
      };
    };

    const hitRect = (rect, x, y, pad = 0) => {
      if (!rect || performance.now() - rect.time > 450) return false;
      return x >= rect.left - pad && x <= rect.right + pad &&
        y >= rect.top - pad && y <= rect.bottom + pad;
    };

    const hitSettingsRow = (x, y) => {
      const now = performance.now();
      for (const row of settingsRows) {
        if (now - row.time > 450) continue;
        if (x >= row.left && x <= row.right && y >= row.top && y <= row.bottom) return row;
      }
      return null;
    };

    const hitTalentBtn = (x, y, touch) => {
      const now = performance.now();
      const pad = touch ? 6 : 3;
      for (const btn of talentButtons) {
        if (now - btn.time > 450) continue;
        if (x >= btn.left - pad && x <= btn.right + pad && y >= btn.top - pad && y <= btn.bottom + pad) {
          return btn;
        }
      }
      return null;
    };

    const inAnyOverlay = (x, y, touch = false) => {
      const pad = touch ? 6 : 2;
      return hitRect(talentColumnRect, x, y, pad) || hitRect(settingsExtRect, x, y, pad);
    };

    const clearNativeHover = (canvas) => {
      if (!canvas || dispatchingSynthetic || typeof MouseEvent === 'undefined') return;
      dispatchingSynthetic = true;
      try {
        canvas.dispatchEvent(new MouseEvent('mousemove', {
          bubbles: true,
          cancelable: true,
          clientX: -9999,
          clientY: -9999,
        }));
      } catch {
        // Ignore synthetic event errors in minimal test stubs.
      } finally {
        dispatchingSynthetic = false;
      }
    };

    const stopAll = (event) => {
      event.preventDefault?.();
      event.stopPropagation?.();
      event.stopImmediatePropagation?.();
    };

    const clearLongPress = () => {
      if (longPressTimer !== null) {
        window.clearTimeout(longPressTimer);
        longPressTimer = null;
      }
      longPressSlot = -1;
    };

    const onMove = (event) => {
      if (dispatchingSynthetic) return;
      const pt = eventPoint(event);
      if (!pt) {
        pointerOnCanvas = false;
        wasInOverlay = false;
        return;
      }
      pointerOnCanvas = true;
      pointerX = pt.x;
      pointerY = pt.y;
      const touch = event.type === 'touchmove' || event.pointerType === 'touch';
      const inOverlay = inAnyOverlay(pt.x, pt.y, touch);
      const overInteractive = Boolean(hitSettingsRow(pt.x, pt.y) || hitTalentBtn(pt.x, pt.y, touch));
      if (pt.canvas.style) {
        if (overInteractive) {
          pt.canvas.style.cursor = 'pointer';
          cursorForced = true;
        } else if (cursorForced) {
          if (pt.canvas.style.cursor === 'pointer') pt.canvas.style.cursor = 'default';
          cursorForced = false;
        }
      }
      if (inOverlay || pressedInOverlay) {
        if (!wasInOverlay) {
          wasInOverlay = true;
          clearNativeHover(pt.canvas);
        }
        stopAll(event);
      } else {
        wasInOverlay = false;
      }
    };

    const onPress = (event) => {
      if (dispatchingSynthetic) return;
      const pt = eventPoint(event);
      if (!pt) return;
      const touch = event.type === 'touchstart' || event.type === 'touchend' || event.pointerType === 'touch';
      const row = hitSettingsRow(pt.x, pt.y);
      const btn = !row ? hitTalentBtn(pt.x, pt.y, touch) : null;
      const inOverlay = Boolean(row || btn || inAnyOverlay(pt.x, pt.y, touch));
      const isUp = event.type === 'pointerup' || event.type === 'mouseup' ||
        event.type === 'touchend' || event.type === 'pointercancel' || event.type === 'click';

      if (!inOverlay) {
        if (pressedInOverlay && isUp) {
          pressedInOverlay = false;
          clearLongPress();
          stopAll(event);
        }
        return;
      }

      if (event.type === 'wheel' || event.type === 'dblclick' || event.type === 'contextmenu') {
        stopAll(event);
        return;
      }

      const now = performance.now();
      const isDown = event.type === 'pointerdown' || event.type === 'touchstart' || event.type === 'mousedown';
      if (isDown) {
        pressedInOverlay = true;
        clearNativeHover(pt.canvas);
      } else if (isUp) {
        pressedInOverlay = false;
      }

      if (row) {
        if (isDown && now - lastClickAt > 120) {
          lastClickAt = now;
          if (row.key === 'autoSwitchTalents') {
            void updatePreferences({ autoSwitchTalents: !prefsState.autoSwitchTalents });
          } else if (row.key === 'hideLowRarityDrops') {
            void updatePreferences({ hideLowRarityDrops: !prefsState.hideLowRarityDrops });
          }
        }
        stopAll(event);
        return;
      }

      if (btn) {
        const isRightClick = event.button === 2;
        if (isDown) {
          if (now - lastClickAt <= 120) {
            stopAll(event);
            return;
          }
          lastClickAt = now;
          if (isRightClick) {
            clearLongPress();
            void mutateTalentPreset(event.altKey ? 'delete' : 'save', btn.slot);
          } else if (touch) {
            clearLongPress();
            longPressTriggered = false;
            longPressSlot = btn.slot;
            longPressTimer = window.setTimeout(() => {
              longPressTimer = null;
              longPressTriggered = true;
              void mutateTalentPreset('save', btn.slot);
            }, 500);
          } else {
            const info = presetsState.slots[btn.slot];
            if (event.shiftKey || !info?.saved) {
              void mutateTalentPreset('save', btn.slot);
            } else {
              void mutateTalentPreset('load', btn.slot);
            }
          }
        } else if ((event.type === 'pointerup' || event.type === 'touchend') && touch) {
          const slot = longPressSlot;
          const fired = longPressTriggered;
          clearLongPress();
          if (!fired && slot === btn.slot) {
            const info = presetsState.slots[btn.slot];
            void mutateTalentPreset(info?.saved ? 'load' : 'save', btn.slot);
          }
        } else if (event.type === 'pointercancel') {
          clearLongPress();
        }
      }
      stopAll(event);
    };

    if (typeof window.addEventListener === 'function') {
      for (const type of ['pointermove', 'mousemove', 'touchmove']) {
        window.addEventListener(type, onMove, { capture: true, passive: false });
      }
      for (const type of [
        'pointerdown', 'pointerup', 'pointercancel',
        'mousedown', 'mouseup', 'click', 'dblclick', 'contextmenu', 'wheel',
        'touchstart', 'touchend',
      ]) {
        window.addEventListener(type, onPress, { capture: true, passive: false });
      }
    }

    Object.defineProperty(window, '__worldExtendedUi', {
      value: Object.freeze({
        getPreferences: () => ({ ...prefsState }),
        setPreferences: (patch) => updatePreferences(patch),
        refreshPreferences: () => syncPreferences(true),
        getTalentPresets: () => ({ activeSlot: presetsState.activeSlot, slots: presetsState.slots.map((s) => ({ ...s })) }),
        mutateTalentPreset: (action, slot) => mutateTalentPreset(action, Number(slot)),
        refreshTalentPresets: () => syncTalentPresets(true),
        getSettingsRows: () => settingsRows.map((r) => ({ ...r })),
        getTalentButtons: () => talentButtons.map((b) => ({ ...b })),
      }),
      configurable: false,
    });
  }
  installExtendedSettingsAndTalentPresets();
  const corruptionDescriptions = Object.freeze({
    'i18n/zh_CN/petals.txt': '腐化不再使周围花朵进入腐化状态；Unique 腐化佩戴者仍可互相 PvP。',
    'i18n/zh_TW/petals.txt': '腐化不再使周圍花朵進入腐化狀態；Unique 腐化佩戴者仍可互相 PvP。',
    'i18n/en_US/petals.txt': 'Corruption no longer corrupts nearby flowers. Unique Corruption wearers can still fight each other in mutual PvP.',
    'i18n/ja_JP/petals.txt': '腐化は周囲の花を腐化状態にしません。Unique（ユニーク）腐化の装備者同士は相互PvPを行えます。',
    'i18n/pt_BR/petals.txt': 'Corruption não corrompe mais as flores próximas. Usuários de Corruption Unique ainda podem lutar entre si em PvP mútuo.',
    'i18n/ru_RU/petals.txt': 'Corruption больше не оскверняет ближайшие цветы. Обладатели Unique Corruption по-прежнему могут сражаться друг с другом в PvP.',
    'i18n/vi_VN/petals.txt': 'Corruption không còn làm tha hóa các bông hoa xung quanh. Người chơi trang bị Corruption Unique vẫn có thể PvP lẫn nhau.',
  });
  function encodeUtf8(text) {
    const out = [];
    for (let i = 0; i < text.length; ++i) {
      const code = text.codePointAt(i);
      if (code > 0xffff) ++i;
      if (code < 0x80) {
        out.push(code);
      } else if (code < 0x800) {
        out.push(0xc0 | (code >> 6), 0x80 | (code & 0x3f));
      } else if (code < 0x10000) {
        out.push(0xe0 | (code >> 12), 0x80 | ((code >> 6) & 0x3f), 0x80 | (code & 0x3f));
      } else {
        out.push(
          0xf0 | (code >> 18),
          0x80 | ((code >> 12) & 0x3f),
          0x80 | ((code >> 6) & 0x3f),
          0x80 | (code & 0x3f),
        );
      }
    }
    return new Uint8Array(out);
  }
  function findSubarray(haystack, needle) {
    outer: for (let i = 0; i <= haystack.length - needle.length; ++i) {
      for (let j = 0; j < needle.length; ++j) {
        if (haystack[i + j] !== needle[j]) continue outer;
      }
      return i;
    }
    return -1;
  }
  // Build 52618cae. Embedded assets live in a 272-entry table at 4418320 with
  // 16-byte records { pathPtr, pathLen, contentPtr, contentLen }. Update the
  // corruption petal description before static constructors (Of) parse i18n,
  // and point Corruption's tooltip vtable slot (4537632: f2612, table 16682) to
  // f1729 (table 1863, calls base f558 only) to drop its unused attribute lines.
  function patchCorruptionDescriptions() {
    if (!runtime.HEAPU8 || !runtime.HEAPU32) return;
    const corruptionTooltipSlot = 4537632 >>> 2;
    if (runtime.HEAPU32.length > corruptionTooltipSlot &&
        runtime.HEAPU32[corruptionTooltipSlot] === 16682) {
      runtime.HEAPU32[corruptionTooltipSlot] = 1863;
    }
    const allocate = runtime.asm?.Qf;
    if (typeof allocate !== 'function') return;
    const tableStart = 4418320;
    const entryCount = 272;
    if (runtime.HEAPU8.length < tableStart + entryCount * 16) return;
    const key = encodeUtf8('Petals/corruption/Description=');
    for (let index = 0; index < entryCount; ++index) {
      const words = runtime.HEAPU32;
      const bytes = runtime.HEAPU8;
      const entry = (tableStart + index * 16) >>> 2;
      const pathPtr = words[entry];
      const pathLen = words[entry + 1];
      if (!pathPtr || pathLen === 0 || pathLen > 64 || pathPtr + pathLen > bytes.length) continue;
      let assetPath = '';
      for (let i = 0; i < pathLen; ++i) assetPath += String.fromCharCode(bytes[pathPtr + i]);
      const replacementText = corruptionDescriptions[assetPath];
      if (!replacementText) continue;
      const contentPtr = words[entry + 2];
      const contentLen = words[entry + 3];
      if (!contentPtr || !contentLen || contentPtr + contentLen > bytes.length) continue;
      const content = bytes.subarray(contentPtr, contentPtr + contentLen);
      const start = findSubarray(content, key);
      if (start < 0) continue;
      const valueStart = start + key.length;
      let valueEnd = valueStart;
      while (valueEnd < content.length && content[valueEnd] !== 10 && content[valueEnd] !== 13) {
        ++valueEnd;
      }
      const replacement = encodeUtf8(replacementText);
      const updated = new Uint8Array(content.length - (valueEnd - valueStart) + replacement.length);
      updated.set(content.subarray(0, valueStart), 0);
      updated.set(replacement, valueStart);
      updated.set(content.subarray(valueEnd), valueStart + replacement.length);
      const targetPtr = allocate(updated.length);
      if (!targetPtr) continue;
      // Re-read heap views after allocation in case Wasm memory grew.
      runtime.HEAPU8.set(updated, targetPtr);
      runtime.HEAPU32[entry + 2] = targetPtr;
      runtime.HEAPU32[entry + 3] = updated.length;
    }
  }
  window.__worldInstallCatalog?.(runtime);
  const existingPreRun = runtime.preRun;
  runtime.preRun = [
    ...(typeof existingPreRun === 'function'
      ? [existingPreRun]
      : Array.isArray(existingPreRun)
        ? existingPreRun
        : []),
    patchCorruptionDescriptions,
  ];
  // Build 52618cae. The icon's copied type (+18) lags equipment by one frame.
  // Read the same followed player and unlocked row as the native f885 getter.
  function syncPassiveMimics() {
    const { HEAPU8: bytes, HEAPU32: words, HEAPF32: floats } = runtime;
    if (!bytes || !words || !floats || !bytes[5440332] || !words[5440920 >>> 2]) return;
    const view = words[words[5440928 >>> 2] >>> 2];
    const entity = view && words[(view + 12) >>> 2];
    const player = entity && words[(entity + 68) >>> 2];
    if (!player) return;

    // The highest unlocked extra slot is encoded in talent bits 7 through 11.
    const extraSlots = (bytes[player + 33] >> 7) | ((bytes[player + 34] & 15) << 1);
    const rowSize = 5 + (32 - Math.clz32(extraSlots));
    const equipment = player + 52;
    const count = words[5189044 >>> 2];
    let widget = words[5189052 >>> 2];
    for (let index = 0; index < count; ++index, widget += 384) {
      if (bytes[widget] !== 93) continue;
      // f2195 uses the destination slot while the icon is changing rows.
      const slot = words[(widget + (bytes[widget + 376] === 6 ? 328 : 4)) >>> 2];
      if (slot >= rowSize || bytes[equipment + 2 * slot] !== 93) continue;
      const source = bytes[equipment + 2 * (slot === 0 ? rowSize - 1 : slot - 1)];
      // Corruption (80) is passive but cannot be copied.
      if (source && source !== 80 && bytes[5716260 + 40 * source]) {
        // f2237 eases increases but clamps down to the server value immediately.
        // Start passive copies at ready so disabled slots still clamp to zero.
        floats[(widget + 304) >>> 2] = 1;
      }
    }
  }
  const preMainLoop = runtime.preMainLoop;
  runtime.preMainLoop = function (...args) {
    // f665/f3618 read this native Skip flag; f1535 clears it on account reset.
    runtime.HEAPU8[4663825] = 1;
    syncPassiveMimics();
    syncSuperCraftChatEntries();
    return preMainLoop?.apply(this, args);
  };
  const log = [];
  let pendingDiscovery,
    attempts = 0;
  function discoveryStatus(value) {
    const status = window.document?.getElementById('local-network-status');
    if (!status) return;
    status.textContent = value;
    status.hidden = !value;
  }
  function observe(event) {
    const item = Object.freeze({ time: performance.now(), ...event });
    if (log.length < 2048) log.push(item);
    window.__worldObserve?.(item);
  }
  function http(value) {
    const url = new URL(value, local);
    let route;
    if (url.origin === 'https://api.n.m28.io') {
      if (
        /^\/endpoint\/(?:florrio-map-[0-9]-green|latency)\/findEach\/$/.test(url.pathname) ||
        /^\/server\/[a-zA-Z0-9_-]{1,64}\/?$/.test(url.pathname)
      ) {
        route = '/world/discovery' + url.pathname + url.search;
      }
    }
    const result = route ? new URL(route, local).href : value;
    if (route && !route.includes('/endpoint/latency/')) {
      attempts = pendingDiscovery === route ? attempts + 1 : 1;
      pendingDiscovery = route;
      if (attempts >= 2) discoveryStatus('Local world connection unavailable. Retrying discovery…');
    }
    observe({ kind: 'http', original: value, mapped: result });
    return result;
  }
  function socket(value) {
    const url = new URL(value);
    let id;
    if (
      ['ws:', 'wss:'].includes(url.protocol) &&
      url.pathname === '/' &&
      !url.search &&
      !url.hash &&
      !url.username &&
      !url.password &&
      (!url.port || url.port === '443')
    ) {
      const match = /^([a-zA-Z0-9_-]{1,64})\.s\.m28n\.net$/.exec(url.hostname);
      if (match) id = match[1];
      // The native discovery response supplies ipv4; current f3991 adds :443.
      // This address belongs only to our map-0 fixture, never an official IP.
      if (url.protocol === 'ws:' && url.hostname === '127.0.0.1' && url.port === '443')
        id = 'world-map-0';
    }
    if (!id) {
      observe({ kind: 'socket-rejected', original: value });
      throw new Error(`Unsupported World socket URL: ${url.hostname}`);
    }
    const mapped = new URL('/world/socket/' + encodeURIComponent(id), local);
    if (id !== 'world-latency') {
      pendingDiscovery = undefined;
      attempts = 0;
      discoveryStatus('');
    }
    mapped.protocol = local.protocol === 'https:' ? 'wss:' : 'ws:';
    observe({ kind: 'socket', original: value, mapped: mapped.href });
    return mapped.href;
  }
  Object.defineProperty(window, '__worldNetworkLog', { value: log });
  Object.defineProperty(window, '__worldLocal', { value: Object.freeze({ http, socket }) });
})();
