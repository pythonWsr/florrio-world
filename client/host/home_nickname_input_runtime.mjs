export function bindHomeNicknameInputRuntime({
  app,
  canvas,
  container,
  documentRef = globalThis.document,
  windowRef = globalThis.window,
} = {}) {
  if (typeof app?.setNicknameInputHost !== 'function' ||
      typeof app?.nicknameInputFocus !== 'function') {
    throw new TypeError('Nickname input application callbacks are unavailable');
  }
  if (typeof documentRef?.createElement !== 'function' || !canvas || !windowRef) {
    throw new TypeError('Nickname input browser environment is unavailable');
  }
  const parent = container ?? documentRef.getElementById('textInputContainer');
  if (typeof parent?.appendChild !== 'function' ||
      typeof parent?.removeChild !== 'function') {
    throw new TypeError('Nickname input container is unavailable');
  }
  let input;
  let disposed = false;

  const place = layout => {
    if (disposed) return;
    if (!input) {
      const created = documentRef.createElement('input');
      created.type = 'text';
      created.className = 'textInput';
      created.value = layout.initialValue;
      created.style.position = 'fixed';
      created.onfocus = () => {
        if (!disposed && input === created) app.nicknameInputFocus();
      };
      parent.appendChild(created);
      input = created;
    }
    const scale = layout.framebufferWidth /
      (layout.heightRelative ? windowRef.innerHeight : windowRef.innerWidth);
    input.maxLength = layout.maxLength < 0 ? null : layout.maxLength;
    input.disabled = !layout.enabled;
    input.style.left = `${layout.x / scale}px`;
    input.style.top = `${layout.y / scale}px`;
    input.style.width = `${(layout.width - 2 * layout.padding) / scale}px`;
    input.style.height = `${layout.height / scale}px`;
    input.style.fontSize = `${((2048 * layout.fontSize) | 0) / 2048 / scale}px`;
    input.style.color =
      `rgb(${layout.color.red}, ${layout.color.green}, ${layout.color.blue})`;
    input.style.paddingLeft = `${layout.padding / scale}px`;
    input.style.paddingRight = `${layout.padding / scale}px`;
    input.style.textAlign = layout.centered ? 'center' : 'start';
    if (layout.focused) {
      if (documentRef.activeElement !== input) input.focus();
    } else if (documentRef.activeElement === input) {
      input.blur();
    }
  };
  const poll = previousValue => {
    if (!disposed && input && input.value !== previousValue) {
      return { value: input.value };
    }
    return undefined;
  };
  const hide = () => {
    if (input) {
      parent.removeChild(input);
      input = undefined;
    }
  };
  const setValue = value => {
    if (!disposed && input) input.value = value;
  };
  const selection = () => {
    if (disposed || !input) return undefined;
    return input.selectionDirection === 'backward'
      ? { anchor: input.selectionEnd, focus: input.selectionStart }
      : { anchor: input.selectionStart, focus: input.selectionEnd };
  };
  const setSelection = (anchor, focus) => {
    if (disposed || !input) return;
    if (anchor > focus) {
      input.selectionStart = focus;
      input.selectionEnd = anchor;
      input.selectionDirection = 'backward';
    } else if (anchor < focus) {
      input.selectionStart = anchor;
      input.selectionEnd = focus;
      input.selectionDirection = 'forward';
    } else {
      input.selectionStart = input.selectionEnd = anchor;
      input.selectionDirection = 'none';
    }
  };
  const focus = () => {
    if (!disposed && input) input.focus();
  };
  const blur = () => {
    if (!disposed && input) input.blur();
  };

  app.setNicknameInputHost(
    place, poll, hide, setValue, selection, setSelection, focus, blur);
  return {
    dispose() {
      if (disposed) return;
      disposed = true;
      hide();
    },
  };
}
