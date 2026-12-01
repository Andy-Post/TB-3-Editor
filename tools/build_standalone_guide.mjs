import fs from 'node:fs';
import path from 'node:path';
import {createHash} from 'node:crypto';
import {fileURLToPath} from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const source = path.join(root, 'tools/standalone-guide');
const editorial = path.join(root, 'docs/standalone-guide');
const LANGUAGES = ['de', 'en', 'fr'];
const UI_FIELDS = ['title', 'sub', 'search', 'navigation', 'stepsHeading', 'visualHeading',
  'legendClick', 'empty', 'noGraphic', 'cropNotice', 'language', 'zoom', 'close',
  'details', 'skip', 'pending', 'notesHeading', 'quick'];
const LIST_FIELDS = new Set(['steps', 'notes', 'search', 'visuals']);
const idPattern = /^[a-z][a-z0-9]*(?:-[a-z0-9]+)*$/;
const manualFiles = {de:'USER_GUIDE.de.md', en:'USER_GUIDE.md', fr:'USER_GUIDE.fr.md'};
const fail = message => { throw new Error(message); };
const read = file => fs.readFileSync(file, 'utf8').replace(/\r\n/g, '\n');
const json = file => JSON.parse(read(path.join(source, file)));
const sameKeys = (actual, expected, context) => {
  const unexpected = actual.filter(key => !expected.includes(key));
  const missing = expected.filter(key => !actual.includes(key));
  if (missing.length || unexpected.length)
    fail(context + ': missing [' + missing.join(', ') + '], unexpected [' + unexpected.join(', ') + ']');
};
const unique = (values, context) => {
  if (new Set(values).size !== values.length) fail(context + ': duplicate values');
};
const esc = value => String(value).replace(/[&<>"']/g, char =>
  ({'&':'&amp;', '<':'&lt;', '>':'&gt;', '"':'&quot;', "'":'&#39;'})[char]);
const serialize = value => JSON.stringify(value).replace(/</g, '\\u003c');


export function parseMarkdown(text, filename) {
  const sections = Object.create(null);
  let section, field, heading = false;
  for (const [index, line] of text.replace(/\r\n/g, '\n').split('\n').entries()) {
    const where = `${filename}:${index + 1}`;
    if (/^# [^#]/.test(line)) {
      if (heading || section) fail(`${where}: unexpected document heading.`);
      heading = true; continue;
    }
    if (line.startsWith('## ')) {
      section = line.slice(3); field = section === 'language' ? 'value' : undefined;
      if (Object.hasOwn(sections, section)) fail(`${where}: duplicate ID/section "${section}".`);
      sections[section] = Object.create(null);
      if (field) sections[section][field] = [];
      continue;
    }
    if (line.startsWith('### ')) {
      if (!section || section === 'language') fail(`${where}: field outside entry.`);
      field = line.slice(4);
      if (Object.hasOwn(sections[section], field)) fail(`${where}: duplicate field "${field}" in "${section}".`);
      sections[section][field] = []; continue;
    }
    if (!line.trim()) continue;
    if (!section || !field) fail(`${where}: text outside a field.`);
    if (/^#{1,6}\s/.test(line)) fail(`${where}: unsupported heading.`);
    sections[section][field].push(line);
  }
  if (!heading) fail(`${filename}: missing document heading.`);
  for (const [id, fields] of Object.entries(sections)) for (const [key, lines] of Object.entries(fields)) {
    if ((id === 'ui' && key === 'quick') || (!['ui','categories','language'].includes(id) && LIST_FIELDS.has(key))) {
      if (key === 'search' && lines.length && lines.every(line => !line.startsWith('- '))) {
        fields[key] = [lines.join(' ')];
        continue;
      }
      fields[key] = lines.map((line, i) => {
        const match = line.match(key === 'steps' ? /^(\d+)\. (.+)$/ : /^- (.+)$/);
        if (!match || (key === 'steps' && Number(match[1]) !== i + 1))
          fail(`${filename}, ${id}.${key}: expected ${key === 'steps' ? 'consecutive numbered' : 'bullet'} list at item ${i + 1}.`);
        return match[key === 'steps' ? 2 : 1];
      });
    } else {
      fields[key] = lines.join(' ');
      if (!fields[key].trim())
        fail(`${filename}, ${id}.${key}: required text is empty.`);
    }
  }
  return sections;
}


function references(lang) {
  const text = read(path.join(editorial, 'reference.' + lang + '.md'));
  const sections = new Map();
  const headings = [...text.matchAll(/^## (\d+(?:\.\d+)?)\.? (.+)$/gm)];
  for (const [i, match] of headings.entries()) {
    if (sections.has(match[1])) fail(lang + ': duplicate manual section ' + match[1]);
    const end = headings[i + 1]?.index ?? text.length;
    sections.set(match[1], {title:match[2], body:text.slice(match.index + match[0].length, end).trim()});
  }
  return {text, sections};
}

function ensureBounds(bounds, crop, context) {
  const [x,y,width,height] = bounds;
  const [cx,cy,cw,ch] = crop;
  if (bounds.length !== 4 || !bounds.every(Number.isInteger) || width < 1 || height < 1
      || x < cx || y < cy || x + width > cx + cw || y + height > cy + ch)
    fail(context + ': bounds are outside the visible image or invalid');
}

function loadAssets(structure, manifest) {
  const assets = {};
  const images = new Set();
  for (const [id, info] of Object.entries(structure.assets)) {
    if (!idPattern.test(id) || info.file !== 'assets/' + id + '.png' ||
        !/^[0-9a-f]{40}$/.test(info.commit) || !/^[0-9a-f]{64}$/.test(info.sha256))
      fail(id + ': invalid image provenance or path');
    const data = fs.readFileSync(path.join(source, info.file));
    if (data.length < 24 || data.subarray(0, 16).toString('hex') !== '89504e470d0a1a0a0000000d49484452'
        || data.readUInt32BE(16) !== info.width || data.readUInt32BE(20) !== info.height
        || createHash('sha256').update(data).digest('hex') !== info.sha256)
      fail(id + ': PNG dimensions or SHA-256 do not match');
    const frame = [0,0,info.width,info.height];
    if (info.crop) ensureBounds(info.crop, frame, id);
    assets[id] = {width:info.width, height:info.height, crop:info.crop || frame,
      earlierCrop:Boolean(info.crop), url:'data:image/png;base64,' + data.toString('base64')};
    images.add(id);
  }
  sameKeys(fs.readdirSync(path.join(source,'assets')), Array.from(images, id => id + '.png'), 'Screenshot files');
  const controls = {};
  const usedRecords = new Map();
  for (const [key, ref] of Object.entries(structure.controls)) {
    const asset = assets[ref.asset];
    const record = manifest[ref.asset]?.[ref.element];
    if (!asset || !Number.isInteger(ref.element) || !record) fail(key + ': unknown manifest element');
    const {x,y,width,height} = record.bounds;
    ensureBounds([x,y,width,height], asset.crop, key);
    usedRecords.set(ref.asset, [...(usedRecords.get(ref.asset) || []), String(ref.element)]);
    controls[key] = {asset:ref.asset, bounds:[x,y,width,height]};
  }
  sameKeys(Object.keys(manifest), Array.from(usedRecords.keys()), 'Coordinate records by image');
  for (const [key, records] of usedRecords)
    sameKeys(Object.keys(manifest[key]), [...new Set(records)], key + ': coordinate records');
  return {assets, controls};
}

function validate(structure, documents, manuals) {
  if (JSON.stringify(structure.languages) !== JSON.stringify(LANGUAGES) || !/^\d+\.\d+\.\d+$/.test(structure.version))
    fail('Invalid release version or language codes');
  const ids = structure.operations.map(op => op.id);
  unique(ids, 'Operations'); unique(structure.categories, 'Categories'); unique(structure.quick, 'Quick navigation');
  for (const id of structure.quick) if (!ids.includes(id)) fail(id + ': unknown quick-navigation ID');
  const usedAssets = new Set(), usedControls = new Set();
  for (const op of structure.operations) {
    if (!idPattern.test(op.id) || !structure.categories.includes(op.cat) || !op.controls.length)
      fail(op.id + ': invalid ID, category or step map');
    if (op.pendingVisual !== undefined && typeof op.pendingVisual !== 'boolean') fail(op.id + ': invalid image status');
    unique(op.visuals, op.id + ': visuals');
    for (const key of op.visuals) {
      if (!Object.hasOwn(structure.assets, key)) fail(op.id + ': unknown image ' + key);
      usedAssets.add(key);
    }
    for (const key of op.controls.filter(key => key !== null)) {
      const control = structure.controls[key];
      if (!control || !op.visuals.includes(control.asset)) fail(op.id + ': unknown control or image ' + key);
      usedControls.add(key);
    }
  }
  sameKeys(Object.keys(structure.assets), [...usedAssets], 'Structure image usage');
  sameKeys(Object.keys(structure.controls), [...usedControls], 'Structure control usage');
  for (const lang of LANGUAGES) {
    const doc = documents[lang];
    sameKeys(Object.keys(doc), ['language','ui','categories',...ids], lang);
    if (doc.language.value !== lang) fail(lang + ': invalid language code');
    sameKeys(Object.keys(doc.ui), UI_FIELDS, lang + ': UI');
    if (doc.ui.quick.length !== structure.quick.length) fail(lang + ': quick labels must match the quick task list');
    sameKeys(Object.keys(doc.categories), structure.categories, lang + ': categories');
    for (const op of structure.operations) {
      const entry = doc[op.id], context = lang + '/' + op.id;
      const required = ['title','summary','steps'];
      const optional = ['notes','search','visuals'].filter(key => Object.hasOwn(entry, key));
      sameKeys(Object.keys(entry), [...required,...optional], context);
      for (const field of ['notes','search','visuals']) entry[field] ??= [];
      if (entry.steps.length !== op.controls.length || entry.notes.length !== (documents.de[op.id].notes?.length ?? 0)
          || entry.visuals.length !== (documents.de[op.id].visuals?.length ?? 0)
          || (entry.visuals.length && entry.visuals.length !== op.visuals.length))
        fail(context + ': mismatched steps, notes or captions');
      for (const section of op.manual.split(' ')) if (!manuals[lang].sections.has(section))
        fail(context + ': no manual section ' + section);
    }
  }
}

// Render the small Markdown subset used by the retained manual chapters.
// Offline details display link captions, while the Markdown outputs retain full links.
function inline(text) {
  return esc(text).replace(/!\[([^\]]*)\]\([^)]+\)/g, '$1')
    .replace(/\[([^\]]+)\]\([^)]+\)/g, '$1')
    .replace(/\x60([^\x60]+)\x60|\*\*([^*]+)\*\*|\*([^*]+)\*/g,
      (_, code, bold, italics) => code ? '<code>' + code + '</code>' :
        bold ? '<strong>' + bold + '</strong>' : '<em>' + italics + '</em>');
}
function renderDetails(markdown) {
  const output = [];
  let list, table = false, code = false;
  function closeBlocks() {
    if (list) output.push('</' + list + '>');
    if (table) output.push('</tbody></table></div>');
    list = undefined;
    table = false;
  }
  for (const line of markdown.split('\n')) {
    if (/^\x60{3}/.test(line)) {
      closeBlocks();
      output.push(code ? '</code></pre>' : '<pre><code>');
      code = !code;
      continue;
    }
    if (code) { output.push(esc(line) + '\n'); continue; }
    const item = line.match(/^(-|\d+\.) (.+)$/);
    if (item) {
      const type = item[1] === '-' ? 'ul' : 'ol';
      if (list !== type) { closeBlocks(); output.push('<' + type + '>'); list = type; }
      output.push('<li>' + inline(item[2]) + '</li>');
      continue;
    }
    if (line.startsWith('|')) {
      if (/^[|:\s-]+$/.test(line)) continue;
      const continued = table;
      if (!table) { closeBlocks(); output.push('<div class="table-wrap"><table><tbody>'); table = true; }
      const tag = continued ? 'td' : 'th';
      output.push('<tr>' + line.split('|').slice(1,-1).map(cell =>
        '<' + tag + '>' + inline(cell.trim()) + '</' + tag + '>').join('') + '</tr>');
      continue;
    }
    closeBlocks();
    const heading = line.match(/^#{3,5} (.+)$/);
    if (heading) output.push('<h5>' + inline(heading[1]) + '</h5>');
    else if (line.trim() && !line.startsWith('!['))
      output.push('<p>' + inline(line.replace(/^> /, '')) + '</p>');
  }
  if (code) fail('Unclosed manual code fence');
  closeBlocks();
  return output.join('');
}

function renderManual(lang, structure, doc, reference) {
  const header = reference.text.indexOf('\n');
  const localized = LANGUAGES.map(code => code === lang ? '**' + code.toUpperCase() + '**' :
    '[' + code.toUpperCase() + '](' + manualFiles[code] + ')').join(' · ');
  const referenceBody = reference.text.slice(header + 1).replace(/^\s*(?:\*\*English\*\*|\[English\]).*\n/, '').trim();
  const result = [reference.text.slice(0,header), '<!-- Generated by tools/build_standalone_guide.mjs. Edit docs/standalone-guide/. -->',
    localized, '[HTML · DE / EN / FR](TB-3-Standalone-Guide.html?lang=' + lang + ')',
    '## ' + doc.ui.navigation];
  for (const category of structure.categories) {
    const operations = structure.operations.filter(op => op.cat === category);
    result.push('### ' + doc.categories[category], operations.map(op =>
      '- [' + doc[op.id].title + '](#task-' + op.id + ')').join('\n'));
    for (const op of operations) {
      const {title, summary, steps, notes} = doc[op.id];
      result.push('<a id="task-' + op.id + '"></a>\n\n#### ' + title, summary,
        steps.map((step,i) => (i + 1) + '. ' + step).join('\n'));
      if (notes.length) result.push(notes.map(note => '- ' + note).join('\n'));
    }
  }
  result.push('---', referenceBody);
  return result.join('\n\n') + '\n';
}

function generate() {
  const structure = json('structure.json');
  const manuals = Object.fromEntries(LANGUAGES.map(lang => [lang, references(lang)]));
  const documents = Object.fromEntries(LANGUAGES.map(lang => [
    lang, parseMarkdown(read(path.join(editorial, lang + '.md')), lang + '.md')]));
  validate(structure, documents, manuals);
  for (const doc of Object.values(documents)) doc.ui.sub = doc.ui.sub.replace('{version}', structure.version);
  const {assets, controls} = loadAssets(structure, json('manifest-coordinates.json'));
  const details = Object.fromEntries(LANGUAGES.map(lang => [lang,
    Object.fromEntries(Array.from(manuals[lang].sections, ([key, section]) => [key,
      {title:section.title, html:renderDetails(section.body)}]))]));
  const data = {operations:structure.operations, categories:structure.categories, quick:structure.quick,
    documents, assets, controls, details, languages:LANGUAGES};
  const template = read(path.join(source, 'template.html'));
  const values = {CSS:read(path.join(source, 'styles.css')), DATA:serialize(data),
    LICENSE:read(path.join(source, 'FRONTPANEL-MIT.txt')).trim(),
    LOGIC:read(path.join(source, 'guide.js')), TITLE:esc(documents.de.ui.title)};
  const html = template.replace(/\{\{([A-Z]+)\}\}/g, (_, key) => {
    if (!Object.hasOwn(values, key)) fail('Unknown HTML placeholder ' + key);
    return values[key];
  });
  return new Map([['TB-3-Standalone-Guide.html',html],
    ...LANGUAGES.map(lang => [manualFiles[lang],renderManual(lang,structure,documents[lang],manuals[lang])])]);
}

try {
  const args = process.argv.slice(2);
  if (args.length > 1 || args.some(arg => arg !== '--check')) fail('Usage: node tools/build_standalone_guide.mjs [--check]');
  const files = generate();
  for (const [name, content] of files) {
    const file = path.join(root,'docs',name);
    if (!args.length) fs.writeFileSync(file, content, 'utf8');
    else if (read(file) !== content) fail(name + ' is stale. Run the build.');
  }
  console.log((args.length ? 'Validated ' : 'Generated ') + [...files.keys()].join(', '));
} catch (error) {
  console.error('ERROR: ' + error.message);
  process.exitCode = 1;
}
