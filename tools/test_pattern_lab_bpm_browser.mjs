// UX-007 F-02: types into the BPM field of the shipped Pattern Lab bundle with real key events and
// checks which tempos reach the native side (savePattern). Local only: the bundle is served from
// 127.0.0.1, the JUCE host is a stub, no MIDI is involved.
import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {once} from 'node:events';
import fs from 'node:fs/promises';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';
import {setTimeout as delay} from 'node:timers/promises';
import {fileURLToPath} from 'node:url';

const [executable, bundle = fileURLToPath(new URL('../assets/pattern-lab', import.meta.url))] = process.argv.slice(2);
if (!executable) {
  console.error('Usage: node tools/test_pattern_lab_bpm_browser.mjs <Edge or Chromium executable> [bundle folder]');
  process.exit(1);
}

const types = {'.html':'text/html', '.js':'text/javascript', '.css':'text/css'};
const server = http.createServer(async (request, response) => {
  const name = new URL(request.url, 'http://x').pathname;
  try {
    const body = await fs.readFile(path.join(bundle, name === '/' ? 'index.html' : path.normalize(name)));
    response.writeHead(200, {'content-type': types[path.extname(name === '/' ? '.html' : name)] ?? types['.html']}).end(body);
  } catch { response.writeHead(404).end(); }
});
server.listen(0, '127.0.0.1');
await once(server, 'listening');

// Stub of the JUCE backend: answers every request and records the saved tempos.
const host = `(() => {
  const listeners = {};
  const emit = (id, payload) => (listeners[id] ?? []).forEach(fn => fn(payload));
  window.savedTempos = [];
  window.__JUCE__ = {backend: {
    addEventListener(id, fn) { (listeners[id] ??= []).push(fn); return fn; },
    emitEvent(id, {params, resultId}) {
      const request = JSON.parse(params[0]);
      if (request.type === 'savePattern') window.savedTempos.push(request.payload.pattern.tempo);
      const result = request.type === 'hello' ? {side: 'native', version: 1} : {};
      if (request.ok === undefined)
        setTimeout(() => emit('__juce__complete', {promiseId: resultId,
          result: JSON.stringify({v: 1, id: request.id, ok: true, result})}), 0);
      if (request.type === 'hello') setTimeout(() => emit('aplBridge', JSON.stringify({v: 1, id: 'n-1',
        type: 'loadPattern', payload: {slot: 'A', candidatePattern: null, pattern: {format: 'apl-pattern', version: 1,
          id: 'f02', length: 4, stepsPerBeat: 4, tempo: 125,
          steps: [36, 38, 40, 41].map(p => ({e: 'n', p})), meta: {name: 'f02'}}}})), 50);
    }}};
})();`;

const profile = await fs.mkdtemp(path.join(os.tmpdir(), 'tb3-bpm-browser-'));
const browser = spawn(executable, ['--headless=new','--disable-gpu','--disable-extensions',
  '--disable-background-networking','--no-default-browser-check','--no-first-run',
  '--remote-debugging-port=0','--user-data-dir=' + profile,'about:blank'], {windowsHide:true,stdio:'ignore'});
const exited = once(browser, 'exit').catch(() => {});
let socket;
try {
  let port;
  for (let i = 0; i < 100 && !port && browser.exitCode === null; i++) {
    port = await fs.readFile(path.join(profile,'DevToolsActivePort'),'utf8').catch(() => undefined);
    if (!port) await delay(100);
  }
  assert.ok(port, 'Browser did not start its local DevTools endpoint');
  const pages = await (await fetch('http://127.0.0.1:' + port.split('\n')[0] + '/json/list')).json();
  socket = new WebSocket(pages.find(target => target.type === 'page').webSocketDebuggerUrl);
  await once(socket, 'open');
  const pending = new Map();
  let nextId = 0;
  socket.addEventListener('message', ({data}) => {
    const reply = JSON.parse(data);
    if (!reply.id) return;
    const {resolve, reject} = pending.get(reply.id);
    pending.delete(reply.id);
    if (reply.error) reject(new Error(reply.error.message)); else resolve(reply.result);
  });
  const send = (method, params = {}) => new Promise((resolve, reject) => {
    pending.set(++nextId, {resolve, reject});
    socket.send(JSON.stringify({id: nextId, method, params}));
  });
  const evaluate = async expression => {
    const reply = await send('Runtime.evaluate', {expression, returnByValue: true, awaitPromise: true});
    if (reply.exceptionDetails) throw new Error(reply.exceptionDetails.exception?.description || expression);
    return reply.result.value;
  };
  const press = async (key, windowsVirtualKeyCode, text, commands) => {
    await send('Input.dispatchKeyEvent', {type: 'keyDown', key, windowsVirtualKeyCode, text, commands});
    await send('Input.dispatchKeyEvent', {type: 'keyUp', key, windowsVirtualKeyCode});
    await delay(60); // one render and save per key, like typing
  };
  const type = async text => { for (const c of text) await press(c, c.charCodeAt(0), c); };
  const backspace = () => press('Backspace', 8);
  const field = `document.querySelector('input[type=number][max="300"]')`;

  await send('Page.enable');
  await send('Page.addScriptToEvaluateOnNewDocument', {source: host});
  await send('Page.navigate', {url: `http://127.0.0.1:${server.address().port}/`});
  for (let i = 0; i < 100 && await evaluate(`${field}?.value`) !== '125'; i++) await delay(50);
  assert.equal(await evaluate(`${field}?.value`), '125', 'the native pattern with 125 BPM was not loaded');

  const failures = [];
  async function check(label, action, tempos, shown) {
    // Start each case from 125 BPM with the caret at the end.
    await evaluate(`${field}.blur()`);
    await evaluate(`${field}.focus()`);
    await press('a', 65, undefined, ['selectAll']);
    await send('Input.insertText', {text: '125'});
    await press('End', 35);
    await delay(150);
    await evaluate('window.savedTempos.length = 0');
    await action();
    await delay(150);
    const saved = (await evaluate('window.savedTempos')).filter((t, i, all) => t !== all[i - 1]);
    const value = await evaluate(`${field}.value`);
    const ok = JSON.stringify(saved) === JSON.stringify(tempos) && value === shown;
    console.log(`${ok ? 'PASS' : 'FAIL'} ${label}: sent ${JSON.stringify(saved)}, field "${value}"`);
    if (!ok) failures.push(`${label}: expected ${JSON.stringify(tempos)} and "${shown}"`);
  }
  const selectAll = () => press('a', 65, undefined, ['selectAll']);
  await check('delete and type 139', async () => { for (let i = 0; i < 3; i++) await backspace(); await type('139'); }, [139], '139');
  await check('Ctrl+A and type 139', async () => { await selectAll(); await type('139'); }, [139], '139');
  await check('Ctrl+A and type 90', async () => { await selectAll(); await type('90'); }, [90], '90');
  await check('paste 139', async () => { await selectAll(); await send('Input.insertText', {text: '139'}); }, [139], '139');
  await check('arrow up twice', async () => { await press('ArrowUp', 38); await press('ArrowUp', 38); }, [126, 127], '127');
  await check('empty the field and leave it', async () => { await selectAll(); await backspace(); await evaluate(`${field}.blur()`); }, [], '125');
  await check('type 13 and leave the field', async () => { await selectAll(); await type('13'); await evaluate(`${field}.blur()`); }, [], '125');
  await check('type 999 and leave the field', async () => { await selectAll(); await type('9'); await type('99'); await evaluate(`${field}.blur()`); }, [99], '99');
  assert.deepEqual(failures, []);
  console.log('PASS Pattern Lab BPM field');
} finally {
  socket?.close();
  browser.kill();
  await Promise.race([exited, delay(5000)]);
  server.close();
  await fs.rm(profile, {recursive: true, force: true, maxRetries: 10, retryDelay: 200}).catch(() => {});
}
