'use strict';
const byId = id => document.getElementById(id);
const dataElement = byId('guide-data');
const guide = JSON.parse(dataElement.textContent);
dataElement.remove();
const svgNS = 'http://www.w3.org/2000/svg';
const compact = window.matchMedia('(max-width: 860px)');
const preferenceKey = 'tb3-standalone-guide-lang';
byId('sidebar').open = !compact.matches;
new ResizeObserver(([entry]) => {
  document.documentElement.style.setProperty('--header-height', entry.target.offsetHeight + 'px');
}).observe(document.querySelector('header'));
const firstTask = guide.operations[0];
let language = initialLanguage();
let activeTask = firstTask;
let activeStep = null;
let zoomOrigin;
let zoomSelectedStep = false;

function initialLanguage() {
  const requested = new URLSearchParams(location.search).get('lang');
  let saved;
  try { saved = localStorage.getItem(preferenceKey); } catch {}
  return guide.languages.find(code => code === requested)
    || guide.languages.find(code => code === saved) || 'de';
}
const ui = () => guide.documents[language].ui;
const copy = operation => guide.documents[language][operation.id];
const element = (tag, className, value) => {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (value) node.textContent = value;
  return node;
};
function svgNode(tag, attributes = {}) {
  const node = document.createElementNS(svgNS, tag);
  for (const [key, value] of Object.entries(attributes)) node.setAttribute(key, value);
  return node;
}
function setLocation(id, historyAction) {
  const url = new URL(location.href);
  url.hash = id;
  if (historyAction === 'language') url.searchParams.set('lang', language);
  try {
    if (historyAction === 'push' && url.hash !== location.hash) history.pushState(null, '', url.href);
    else history.replaceState(null, '', url.href);
  } catch {
    // The guide remains usable when a local-file policy blocks history writes.
  }
}

function applyUI() {
  const labels = ui();
  document.documentElement.lang = language;
  document.title = labels.title;
  document.querySelector('h1').textContent = labels.title;
  byId('subtitle').textContent = labels.sub;
  byId('skip').textContent = labels.skip;
  byId('navigation-name').textContent = labels.navigation;
  byId('search').placeholder = labels.search;
  byId('search').setAttribute('aria-label', labels.search);
  byId('no-results').textContent = labels.empty;
  byId('language').setAttribute('aria-label', labels.language);
  byId('quick').setAttribute('aria-label', labels.navigation);
  byId('zoom-close').textContent = labels.close;
  for (const button of byId('language').querySelectorAll('button')) {
    const current = button.dataset.lang === language;
    button.classList.toggle('active', current);
    button.setAttribute('aria-pressed', current);
  }
  byId('quick').replaceChildren(...guide.quick.map((id, index) => {
    const operation = guide.operations.find(item => item.id === id);
    const link = taskLink(operation, 'qbtn');
    link.textContent = labels.quick[index];
    return link;
  }));
}
function taskLink(operation, className) {
  const link = element('a', className, copy(operation).title);
  link.href = '#' + operation.id;
  link.dataset.task = operation.id;
  link.addEventListener('click', event => {
    if (event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return;
    event.preventDefault();
    selectTask(operation, 'push');
    if (compact.matches) byId('sidebar').open = false;
    byId('task-heading').focus({preventScroll:true});
    window.scrollTo(0, 0);
  });
  return link;
}
function normalize(text) {
  return text.toLowerCase().normalize('NFD').replace(/\p{M}/gu,'').replaceAll('ß','ss').trim();
}
function renderNavigation() {
  const terms = normalize(byId('search').value).split(/\s+/).filter(Boolean);
  const groups = [];
  for (const category of guide.categories) {
    const title = guide.documents[language].categories[category];
    const operations = guide.operations.filter(operation => {
      if (operation.cat !== category) return false;
      const t = copy(operation);
      const content = normalize([title,t.title,t.summary,...t.steps,...t.notes,...t.search,...t.visuals].join(' '));
      return terms.every(term => content.includes(term));
    });
    if (!operations.length) continue;
    const group = element('div');
    group.append(element('h3', 'cat-title', title), ...operations.map(operation => {
      const current = operation.id === activeTask.id;
      const link = taskLink(operation, 'opbtn' + (current ? ' active' : ''));
      if (current) link.setAttribute('aria-current','location');
      return link;
    }));
    groups.push(group);
  }
  byId('navigation').replaceChildren(...groups);
  byId('no-results').hidden = groups.length !== 0;
}
function selectTask(operation, historyAction) {
  activeTask = operation;
  activeStep = null;
  const labels = ui();
  const t = copy(operation);
  byId('category').textContent = guide.documents[language].categories[operation.cat];
  byId('task-heading').textContent = t.title;
  byId('summary').textContent = t.summary;
  byId('steps-heading').textContent = labels.stepsHeading;
  byId('legend').textContent = labels.legendClick;
  byId('legend').hidden = !operation.controls.some(Boolean);
  byId('visual-heading').textContent = labels.visualHeading;
  renderSteps(t);
  renderVisuals(t);
  renderDetails();
  renderNavigation();
  if (historyAction) setLocation(operation.id, historyAction);
}
function renderSteps(t) {
  byId('steps').replaceChildren(...t.steps.map((text, index) => {
    const item = element('li');
    const control = guide.controls[activeTask.controls[index]];
    const content = element(control ? 'button' : 'div', 'step');
    content.dataset.step = index;
    content.id = 'step-' + index;
    const number = element('span', 'num', String(index + 1));
    number.setAttribute('aria-hidden', 'true');
    content.append(number, element('span', '', text));
    if (control) {
      content.type = 'button';
      content.setAttribute('aria-pressed', 'false');
      content.addEventListener('click', () => highlight(index, 'step'));
    }
    item.append(content);
    return item;
  }));
  const notes = byId('notes');
  notes.replaceChildren();
  if (t.notes.length) {
    notes.append(element('h4','notes-heading',ui().notesHeading),
      ...t.notes.map(text => element('p','note',text)));
  }
}
function renderDetails() {
  const blocks = activeTask.manual.split(' ').map(key => {
    const section = guide.details[language][key];
    const details = element('details', 'reference card');
    const body = element('div', 'reference-body');
    body.innerHTML = section.html; // Escaped and formatted from repository Markdown at build time.
    details.append(element('summary', '', ui().details + ' · ' + section.title), body);
    return details;
  });
  byId('details').replaceChildren(...blocks);
}
function renderVisuals(t) {
  const box = byId('visuals');
  const figures = activeTask.visuals.map((key, index) => {
    const asset = guide.assets[key];
    const caption = t.visuals[index] || t.title + ' · ' + (index + 1) + '/' + activeTask.visuals.length;
    const frame = element('figure','video-visual');
    const wrap = element('div','panel-wrap');
    wrap.id = 'visual-' + key;
    wrap.append(renderImage(key, caption));
    const figcaption = element('figcaption','visual-caption');
    figcaption.append(element('span','', asset.earlierCrop ? caption + ' · ' + ui().cropNotice : caption));
    const zoom = element('button','qbtn', ui().zoom);
    zoom.type = 'button';
    zoom.addEventListener('click', () => openZoom(key, caption, zoom));
    figcaption.append(zoom);
    frame.append(wrap, figcaption);
    return frame;
  });
  if (activeTask.pendingVisual) figures.unshift(element('p','note',ui().pending));
  if (!figures.length) figures.push(element('p','legend',ui().noGraphic));
  box.replaceChildren(...figures);
}
function renderImage(key, caption) {
  const asset = guide.assets[key];
  const svg = svgNode('svg', {class:'svg-panel', viewBox:asset.crop.join(' '),
    'aria-label':caption, role:'group'});
  const picture = svgNode('image', {x:0,y:0,width:asset.width,height:asset.height,href:asset.url,
    'aria-hidden':'true'});
  svg.append(picture);
  const placed = [];
  activeTask.controls.forEach((id, index) => {
    const target = guide.controls[id];
    if (target?.asset !== key) return;
    const mark = marker(target.bounds, asset.crop, placed);
    placed.push(mark);
    const group = svgNode('g', {class:'callout', role:'button', tabindex:0,
      'aria-label':(index + 1) + '. ' + copy(activeTask).steps[index], 'aria-pressed':'false'});
    group.dataset.step = index;
    const leader = {x1:mark.x,y1:mark.y,x2:mark.tx,y2:mark.ty};
    const title = svgNode('title');
    title.textContent = group.getAttribute('aria-label');
    group.append(title, svgNode('line',{...leader,class:'leader-halo'}),
      svgNode('line',{...leader,class:'line'}), svgNode('circle',{cx:mark.tx,cy:mark.ty,r:4,class:'anchor'}),
      svgNode('circle',{cx:mark.x,cy:mark.y,r:mark.r,class:'ring'}));
    const text = svgNode('text',{x:mark.x,y:mark.y,class:'label','font-size':Math.round(mark.r * 1.07)});
    text.textContent = index + 1;
    group.append(text);
    group.addEventListener('click', () => highlight(index, 'marker'));
    group.addEventListener('keydown', event => {
      if (event.key !== 'Enter' && event.key !== ' ') return;
      event.preventDefault();
      highlight(index, 'marker');
    });
    svg.append(group);
  });
  return svg;
}
function marker(bounds, crop, placed) {
  const [x,y,w,h] = bounds, [left,top,width,height] = crop;
  const r = Math.max(12, Math.round(width / 61));
  const tx = x + w / 2, ty = y + h / 2;
  const adjust = (px,py) => [
    Math.min(left + width - r - 4, Math.max(left + r + 4, px)),
    Math.min(top + height - r - 4, Math.max(top + r + 4, py))];
  const margin = r + 12;
  const options = [[tx,y-margin],[x+w+margin,ty],[tx,y+h+margin],[x-margin,ty],
    [x+w+margin,y+h+margin],[x-margin,y-margin]].map(pair => adjust(...pair));
  const [mx,my] = options.find(([px,py]) => Math.hypot(px-tx,py-ty) >= r &&
    placed.every(point => Math.hypot(px-point.x,py-point.y) > 2*r+4)) || options[0];
  return {x:mx,y:my,tx,ty,r};
}
function liveStyle() {
  document.querySelectorAll('[data-step]').forEach(node => {
    const selected = Number(node.dataset.step) === activeStep;
    node.classList.toggle(node.classList.contains('callout') ? 'focus' : 'active', selected);
    if (node.hasAttribute('aria-pressed')) node.setAttribute('aria-pressed', selected);
  });
}
function highlight(index, source) {
  activeStep = index;
  const dialog = byId('zoom');
  if (source === 'marker' && dialog.open) {
    zoomSelectedStep = true;
    dialog.close();
  }
  liveStyle();
  if (source === 'step') {
    const {asset} = guide.controls[activeTask.controls[index]];
    byId('visual-' + asset).scrollIntoView({block:'nearest'});
  } else {
    const step = byId('step-' + index);
    step.focus({preventScroll:true});
    step.scrollIntoView({block:'nearest'});
  }
}
function openZoom(key, caption, origin) {
  const dialog = byId('zoom');
  zoomOrigin = origin;
  zoomSelectedStep = false;
  dialog.setAttribute('aria-label', caption);
  byId('zoom-image').replaceChildren(renderImage(key,caption));
  liveStyle();
  dialog.showModal();
}
byId('zoom-close').addEventListener('click', () => byId('zoom').close());
byId('zoom').addEventListener('close', () => {
  byId('zoom-image').replaceChildren();
  // A marker already moved focus to its step when it closed the enlarged view.
  if (!zoomSelectedStep) zoomOrigin?.focus();
});
byId('search').addEventListener('input', () => {
  byId('sidebar').open = true;
  renderNavigation();
});
byId('skip').addEventListener('click', event => {
  event.preventDefault();
  byId('task-heading').focus();
});
for (const button of byId('language').querySelectorAll('button')) {
  button.addEventListener('click', () => {
    language = button.dataset.lang;
    try { localStorage.setItem(preferenceKey, language); } catch {}
    applyUI();
    selectTask(activeTask, 'language');
  });
}
function followHash() {
  const nextLanguage = initialLanguage();
  if (nextLanguage !== language) { language = nextLanguage; applyUI(); }
  if (location.hash === '#task-heading') return;
  const task = guide.operations.find(item => '#' + item.id === location.hash) || firstTask;
  selectTask(task, null);
}
window.addEventListener('hashchange', followHash);
applyUI();
followHash();
