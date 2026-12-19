(() => {
  'use strict';

  const editor = document.getElementById('layout-editor');
  if (!editor || location.pathname !== '/aparencia') return;

  const field = name => document.getElementById('layout-' + name);
  const controls = field('controls');
  const surface = field('hit');
  const pixels = field('pixels');
  const context = pixels.getContext('2d');
  const guides = surface.getContext('2d');
  const mode = field('mode');
  const screen = field('screen');
  const elements = field('element');
  const x = field('x');
  const y = field('y');
  const visible = field('visible');
  const status = field('status');
  const endpoint = '/api/aparencia/layout';

  let active, draft, defaults, registry, legacyCounts, weatherMode, showProvider;
  const profiles = {};
  let screenId = 'relogio';
  const urlFor = (id, path = '') => endpoint + path + '?tela=' + id;
  let boxes, contours, supportsContours, selected, drag;
  let loading = false;
  let saving = false, loadError = "";
  const notify = () => window.dispatchEvent(new Event("nv3007:settings"));
  let timer, previewAbort;
  let revision = 0;

  const copy = value => JSON.parse(JSON.stringify(value));
  const changesPending = (profile = {registry, active, draft}) => profile.registry.some(({id}) => {
    const a = profile.active.elements[id], b = profile.draft.elements[id];
    return a.x !== b.x || a.y !== b.y || a.visible !== b.visible;
  });
  const anyPending = () => Object.values(profiles).some(profile => changesPending(profile));
  function saveProfile() {
    if (registry && draft) Object.assign(profiles[screenId], {registry, active, draft, defaults, legacyCounts, supportsContours, boxes, contours});
  }
  function switchProfile(id) {
    saveProfile();
    invalidatePreview();
    screenId = id;
    const profile = profiles[id];
    ({registry, active, draft, defaults, legacyCounts, supportsContours, boxes, contours} = profile);
    selected = null;
    drag = null;
    boxes = contours = undefined;
    controls.disabled = true;
    context.clearRect(0, 0, pixels.width, pixels.height);
    updateList();
    refreshPreview(0);
  }
  const show = (message, error = false) => {
    status.textContent = message;
    status.classList.toggle('error', error);
  };

  async function request(url, method = 'GET', payload, signal) {
    const response = await fetch(url, {
      method, cache: 'no-store', signal: signal ?? AbortSignal.timeout(10000),
      ...(payload === undefined ? {} : {
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify(payload)
      })
    });
    if (!response.ok) {
      const error = await response.json().catch(() => null);
      throw Error(error?.erro || 'HTTP ' + response.status);
    }
    return response;
  }

  function validLayout(config, expectedCount = registry.length, profile = {registry, defaults}) {
    const {registry, defaults} = profile;
    if (!config || Object.keys(config).length !== 3 || config.schemaVersion !== defaults.schemaVersion ||
        !config.display || Object.keys(config.display).length !== 2 ||
        config.display.width !== defaults.display.width || config.display.height !== defaults.display.height ||
        !config.elements || Object.keys(config.elements).length !== expectedCount) {
      return false;
    }
    const coordinate = (value, max) => value === null || (Number.isInteger(value) && value >= 0 && value <= max);
    return registry.slice(0, expectedCount).every(item => {
      const value = config.elements[item.id];
      return value && Object.keys(value).length === 3 && typeof value.visible === 'boolean' &&
        coordinate(value.x, pixels.width - item.larguraMaxima) &&
        coordinate(value.y, pixels.height - item.alturaMaxima);
    });
  }

  function availableItems() {
    return registry.filter(item => item.grupo === 'comum' || item.grupo === mode.value || (screenId === 'radio' && item.grupo === 'radio'));
  }

  function maxX(item, base = boxes[item.id]) {
    return pixels.width - (item.limiteXVisivel ? base.w : item.larguraMaxima);
  }

  function maxY(item, base = boxes[item.id]) {
    return pixels.height - (item.limiteYVisivel ? base.h : item.alturaMaxima);
  }

  function currentBox(item) {
    const value = draft.elements[item.id];
    const base = boxes[item.id];
    const xAtual = value.x ?? base.x;
    const yAtual = value.y ?? base.y;
    return {x: item.limiteXVisivel ? Math.min(xAtual, maxX(item, base)) : xAtual,
      y: item.limiteYVisivel ? Math.min(yAtual, maxY(item, base)) : yAtual, w: base.w, h: base.h};
  }

  function selectionBox(item) {
    const base = currentBox(item);
    if (!contours) return base;
    const outline = contours[item.id];
    if (!draft.elements[item.id].visible || !outline) {
      return {...base, w: Math.min(base.w, 7), h: Math.min(base.h, 7)};
    }
    return {x: base.x + outline.x, y: base.y + outline.y, w: outline.w, h: outline.h};
  }

  function paintGuides() {
    guides.clearRect(0, 0, surface.width, surface.height);
    if (!boxes) return;
    if (field('grid').checked) {
      guides.strokeStyle = 'rgba(235,225,205,.28)';
      guides.beginPath();
      for (let i = 10; i < surface.width; i += 10) {
        guides.moveTo(i + 0.5, 0);
        guides.lineTo(i + 0.5, surface.height);
      }
      for (let i = 10; i < surface.height; i += 10) {
        guides.moveTo(0, i + 0.5);
        guides.lineTo(surface.width, i + 0.5);
      }
      guides.stroke();
    }
    if (!selected) return;
    const box = selectionBox(selected);
    const left = box.x + 0.5;
    const top = box.y + 0.5;
    const right = left + Math.max(0, box.w - 1);
    const bottom = top + Math.max(0, box.h - 1);
    if (drag?.horizontal || drag?.vertical) {
      guides.strokeStyle = 'rgba(98, 201, 255, .7)';
      guides.setLineDash([4, 3]);
      guides.beginPath();
      if (drag.horizontal) {
        for (const edge of new Set([left, right])) {
          guides.moveTo(edge, top);
          guides.lineTo(edge, 0);
          guides.moveTo(edge, bottom);
          guides.lineTo(edge, surface.height);
        }
      }
      if (drag.vertical) {
        for (const edge of new Set([top, bottom])) {
          guides.moveTo(left, edge);
          guides.lineTo(0, edge);
          guides.moveTo(right, edge);
          guides.lineTo(surface.width, edge);
        }
      }
      guides.stroke();
    }
    guides.strokeStyle = '#62c9ff';
    guides.setLineDash(draft.elements[selected.id].visible ? [] : [3, 2]);
    guides.strokeRect(left, top, right - left, bottom - top);
    guides.setLineDash([]);
  }

  function syncControls() {
    notify();
    x.disabled = y.disabled = visible.disabled = !selected;
    if (!selected) {
      x.value = y.value = '';
      visible.checked = false;
      paintGuides();
      return;
    }
    if (!boxes) return;
    const box = currentBox(selected);
    x.max = maxX(selected);
    y.max = maxY(selected);
    x.value = box.x;
    y.value = box.y;
    visible.checked = draft.elements[selected.id].visible;
    paintGuides();
  }

  function select(item) {
    selected = item;
    elements.value = item?.id ?? '';
    syncControls();
  }

  function updateList() {
    const items = availableItems();
    const options = [new Option('Selecione um elemento', '')];
    for (const [label, icons] of [['Elementos', false], ['Ícones', true]]) {
      const group = document.createElement('optgroup');
      group.label = label;
      group.append(...items.filter(item => Boolean(item.icone) === icons)
        .map(item => new Option(item.nome, item.id)));
      if (group.children.length) options.push(group);
    }
    elements.replaceChildren(...options);
    select(items.find(item => item.id === selected?.id));
  }

  function changePosition(item, nextX, nextY, initial = currentBox(item)) {
    const old = draft.elements[item.id];
    const base = boxes[item.id];
    const move = (value, before, original, max, previous) => {
      if (value === before) return previous;
      const bounded = Math.max(0, Math.min(max, value));
      return bounded === original ? null : bounded;
    };
    old.x = move(nextX, initial.x, base.x, maxX(item, base), old.x);
    old.y = move(nextY, initial.y, base.y, maxY(item, base), old.y);
    syncControls();
  }

  function invalidatePreview() {
    clearTimeout(timer);
    previewAbort?.abort();
    ++revision;
  }

  function refreshPreview(delay = 120) {
    invalidatePreview();
    const requested = revision;
    timer = setTimeout(async () => {
      const controller = new AbortController();
      previewAbort = controller;
      const deadline = setTimeout(() => controller.abort(), 10000);
      try {
        const payload = {layout: copy(draft), modo: mode.value};
        if (supportsContours) payload.contornosVisiveis = true;
        const theme = window.NV3007Theme?.getPreviewConfig?.() ?? window.NV3007Theme?.getConfig();
        if (theme) payload.tema = theme;
        if (typeof showProvider === 'boolean') payload.mostrarProvedor = showProvider;
        const response = await request(urlFor(screenId, '/previa'), 'POST', payload, controller.signal);
        const buffer = await response.arrayBuffer();
        if (requested !== revision) return;
        const bytesBoxes = registry.length * 8;
        const pixelStart = supportsContours ? bytesBoxes * 2 : bytesBoxes;
        if (buffer.byteLength !== pixelStart + pixels.width * pixels.height * 2) {
          throw Error('Formato de prévia incompatível');
        }
        const data = new DataView(buffer);
        const readBox = at => ({
          x: data.getInt16(at, true), y: data.getInt16(at + 2, true),
          w: data.getInt16(at + 4, true), h: data.getInt16(at + 6, true)
        });
        boxes = Object.fromEntries(registry.map(({id}, index) => [id, readBox(index * 8)]));
        contours = supportsContours ? Object.fromEntries(registry.map((item, index) => {
          const {id} = item;
          const outline = readBox(bytesBoxes + index * 8);
          const position = payload.layout.elements[id];
          const xEnviado = position.x ?? boxes[id].x;
          const xRenderizado = item.limiteXVisivel ? Math.min(xEnviado, maxX(item)) : xEnviado;
          const yEnviado = position.y ?? boxes[id].y;
          const yRenderizado = item.limiteYVisivel ? Math.min(yEnviado, maxY(item)) : yEnviado;
          return [id, outline.w > 0 && outline.h > 0 ? {
            x: outline.x - xRenderizado,
            y: outline.y - yRenderizado,
            w: outline.w, h: outline.h
          } : null];
        })) : null;
        const image = context.createImageData(pixels.width, pixels.height);
        for (let i = 0; i < image.data.length; i += 4) {
          const rgb = data.getUint16(pixelStart + i / 2, true);
          image.data[i] = ((rgb >> 11) * 255 + 15) / 31;
          image.data[i + 1] = (((rgb >> 5) & 63) * 255 + 31) / 63;
          image.data[i + 2] = ((rgb & 31) * 255 + 15) / 31;
          image.data[i + 3] = 255;
        }
        context.putImageData(image, 0, 0);
        loadError = '';
        controls.disabled = saving;
        saveProfile();
        syncControls();
        show(changesPending() ? 'Alterações no rascunho.' : '');
      } catch (error) {
        if (requested === revision) { if(!boxes)loadError=error.message;show('Falha na prévia. ' + error.message, true);notify(); }
      } finally {
        clearTimeout(deadline);
        if (previewAbort === controller) previewAbort = null;
      }
    }, delay);
  }

  function point(event) {
    const bounds = surface.getBoundingClientRect();
    return {
      x: Math.floor((event.clientX - bounds.left) * surface.width / bounds.width),
      y: Math.floor((event.clientY - bounds.top) * surface.height / bounds.height)
    };
  }

  surface.addEventListener('pointerdown', event => {
    if (!boxes || saving || event.button !== 0 || drag) return;
    const hit = point(event);
    const item = availableItems().reverse().find(candidate => {
      if (!draft.elements[candidate.id].visible) return false;
      const box = selectionBox(candidate);
      return hit.x >= box.x && hit.x < box.x + box.w && hit.y >= box.y && hit.y < box.y + box.h;
    });
    select(item);
    if (!item) return;
    surface.focus({preventScroll: true});
    surface.setPointerCapture(event.pointerId);
    drag = {id: event.pointerId, item, hit, base: currentBox(item), before: {...draft.elements[item.id]}};
    invalidatePreview();
  });

  surface.addEventListener('pointermove', event => {
    if (event.pointerId !== drag?.id) return;
    const hit = point(event);
    const dx = hit.x - drag.hit.x;
    const dy = hit.y - drag.hit.y;
    drag.horizontal = dx !== 0;
    drag.vertical = dy !== 0;
    draft.elements[drag.item.id] = {...drag.before};
    changePosition(drag.item, drag.base.x + dx, drag.base.y + dy, drag.base);
  });

  function finishDrag(event) {
    if (event.pointerId !== drag?.id) return;
    if (event.type !== 'pointerup') draft.elements[drag.item.id] = drag.before;
    drag = null;
    syncControls();
    refreshPreview();
  }
  for (const type of ['pointerup', 'pointercancel', 'lostpointercapture']) {
    surface.addEventListener(type, finishDrag);
  }

  surface.addEventListener('keydown', event => {
    if (!boxes || !selected || saving || drag || event.altKey || event.ctrlKey || event.metaKey) return;
    const steps = {ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1]};
    const delta = steps[event.key];
    if (!delta) return;
    event.preventDefault();
    const before = currentBox(selected);
    changePosition(selected, before.x + delta[0], before.y + delta[1], before);
    refreshPreview();
  });

  elements.addEventListener('change', () => select(availableItems().find(item => item.id === elements.value)));
  mode.addEventListener('change', () => { updateList(); refreshPreview(0); });
  screen.addEventListener('change', () => { if (!saving && profiles[screen.value]) switchProfile(screen.value); });
  field('grid').addEventListener('change', paintGuides);
  for (const input of [x, y]) {
    input.addEventListener('change', () => {
      if (!boxes || !selected) return;
      if (!input.checkValidity() || !Number.isInteger(input.valueAsNumber)) {
        syncControls();
        show('Informe uma coordenada inteira dentro do display.', true);
        return;
      }
      changePosition(selected, x.valueAsNumber, y.valueAsNumber);
      refreshPreview();
    });
  }
  visible.addEventListener('change', () => {
    draft.elements[selected.id].visible = visible.checked;
    syncControls();
    refreshPreview();
  });

  async function saveLayout() {
    if (!draft || !boxes || saving) throw Error('Layout indisponível.');
    saveProfile();
    if (!anyPending()) return;
    saving = controls.disabled = screen.disabled = true;
    notify();
    invalidatePreview();
    const errors = [];
    try {
      for (const [id, profile] of Object.entries(profiles)) {
        if (!changesPending(profile)) continue;
        try {
          const response = await request(urlFor(id), 'PUT', profile.draft);
          const saved = (await response.json()).layout;
          if (!validLayout(saved, profile.registry.length, profile)) throw Error('Layout não confirmado');
          profile.active = saved;
          if (changesPending(profile)) throw Error('A configuração retornada difere da solicitada.');
          profile.draft = copy(saved);
        } catch (error) {
          try {
            const result = (await (await request(urlFor(id))).json()).layout;
            if (validLayout(result, profile.registry.length, profile)) profile.active = result;
          } catch { /* Preserva o rascunho se a consulta falhar. */ }
          if (changesPending(profile)) errors.push((id === 'radio' ? 'Rádio Web' : 'Relógio') + ': ' + error.message);
        }
      }
      if (errors.length) throw Error(errors.join(' · '));
    } finally {
      ({active, draft} = profiles[screenId]);
      controls.disabled = screen.disabled = saving = false;
      syncControls();
      refreshPreview(0);
    }
  }

  function useDraft(value) {
    draft = copy(value);
    saveProfile();
    syncControls();
    refreshPreview(0);
  }

  function normalizeLayout(config, profile) {
    if (!profile) throw Error('Aguarde o carregamento do layout.');
    if (config?.elements && Object.hasOwn(config.elements, 'graphic_eq') &&
        !Object.hasOwn(config.elements, 'codec') && profile.registry.some(item => item.id === 'codec')) {
      config = copy(config);
      config.elements.codec = config.elements.graphic_eq;
      delete config.elements.graphic_eq;
    }
    if (validLayout(config, profile.registry.length, profile)) return copy(config);
    const obsolete = profile.obsoleteElements;
    if (obsolete.length && config?.elements &&
        Object.keys(config.elements).length === profile.registry.length + obsolete.length &&
        obsolete.every(id => Object.hasOwn(config.elements, id))) {
      const filtered = copy(config);
      for (const id of obsolete) delete filtered.elements[id];
      if (validLayout(filtered, profile.registry.length, profile)) return filtered;
    }
    if (!profile.legacyCounts.some(count => validLayout(config, count, profile))) {
      throw Error('Versão, elementos ou coordenadas do layout incompatíveis.');
    }
    const migrated = {...config, elements: {...copy(profile.defaults.elements), ...copy(config.elements)}};
    const sensor = config.elements.sensor;
    const icon = profile.registry.find(item => item.id === 'iconeSensor');
    if (sensor && icon && !config.elements.iconeSensor) {
      migrated.elements.iconeSensor = {
        x: sensor.x === null ? null : Math.min(sensor.x, pixels.width - icon.larguraMaxima),
        y: sensor.y === null ? null : Math.min(sensor.y, pixels.height - icon.alturaMaxima),
        visible: sensor.visible
      };
      if (sensor.x !== null) {
        migrated.elements.sensor.x = Math.min(sensor.x + profile.sensorOffsetX, pixels.width - 1);
      }
    }
    return migrated;
  }

  function importLayouts(clock, radio) {
    saveProfile();
    const values = {};
    if (clock !== undefined) values.relogio = normalizeLayout(clock, profiles.relogio);
    if (radio !== undefined) values.radio = normalizeLayout(radio, profiles.radio);
    for (const [id, value] of Object.entries(values)) profiles[id].draft = value;
    draft = profiles[screenId].draft;
    syncControls();
    refreshPreview(0);
  }

  field('refresh').addEventListener('click', () => refreshPreview(0));
  field('reset').addEventListener('click', () => {
    if (window.confirm('Restaurar o padrão no rascunho? Use Salvar alterações para gravar no relógio.')) useDraft(defaults);
  });

  window.addEventListener('beforeunload', event => {
    if (draft && anyPending()) {
      event.preventDefault();
      event.returnValue = '';
    }
  });

  window.addEventListener('nv3007:preview', event => {
    const {modo, mostrarProvedor} = event.detail ?? {};
    if (modo === 'periodos' || modo === 'agora') {
      weatherMode = modo;
      mode.value = modo;
      if (registry && draft) updateList();
    }
    if (typeof mostrarProvedor === 'boolean') showProvider = mostrarProvedor;
    if (editor.open && draft && !drag && !saving) refreshPreview(220);
  });

  async function openEditor() {
    if (!editor.open) { invalidatePreview(); return; }
    if (loading) return;
    if (profiles.relogio && profiles.radio) {
      refreshPreview(0);
      return;
    }
    loading = true; loadError = ""; notify();
    try {
      for (const id of ['relogio', 'radio']) {
        const data = await (await request(urlFor(id))).json();
        const profile = {registry: data.elementos, supportsContours: data.contornosVisiveis === true,
          defaults: data.padrao, active: data.layout, draft: copy(data.layout),
          sensorOffsetX: data.sensorOffsetX ?? 0,
          obsoleteElements: data.elementosObsoletos ?? [],
          legacyCounts: data.tamanhosLegados ?? [data.elementosLegados]};
        if (!Array.isArray(profile.registry) || !profile.registry.length ||
            !validLayout(profile.defaults, profile.registry.length, profile) ||
            !validLayout(profile.active, profile.registry.length, profile) ||
            (id === 'radio' && !profile.registry.some(item => item.grupo === 'radio'))) {
          throw Error('Configuração do firmware inválida ou incompatível');
        }
        profile.legacyCounts = profile.legacyCounts.filter(count => Number.isInteger(count) && count > 0 && count < profile.registry.length);
        profiles[id] = profile;
        if (id === 'relogio') mode.value = weatherMode ?? data.modo;
      }
      screen.disabled = false;
      switchProfile(screenId);
    } catch (error) {
      loadError = error.message; show('Falha ao abrir o editor. ' + error.message, true);
    } finally {
      loading = false; notify();
    }
  }
  window.NV3007Layout = Object.freeze({
    state: () => ({ready: !!(draft && boxes && profiles.radio), busy: loading || saving || (!boxes && !loadError),
      dirty: !!(draft && anyPending()), error: loadError}),
    getConfig: () => profiles.relogio ? copy(profiles.relogio.draft) : null,
    getRadioConfig: () => profiles.radio ? copy(profiles.radio.draft) : null,
    setConfig: config => importLayouts(config),
    setConfigs: importLayouts,
    save: saveLayout, retry: openEditor,
    cancel: () => {
      for (const profile of Object.values(profiles)) profile.draft = copy(profile.active);
      if (profiles[screenId]) useDraft(profiles[screenId].draft);
    }
  });
  editor.addEventListener('toggle', openEditor);
  if (editor.open) openEditor();
})();
