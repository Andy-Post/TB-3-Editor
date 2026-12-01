import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {once} from 'node:events';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import {setTimeout as delay} from 'node:timers/promises';
import {fileURLToPath, pathToFileURL} from 'node:url';

const [executable, screenshot] = process.argv.slice(2);
if (!executable) {
  console.error('Usage: node tools/test_standalone_guide_browser.mjs <Edge or Chromium executable> [preview.png]');
  process.exit(1);
}

const html = fileURLToPath(new URL('../docs/TB-3-Standalone-Guide.html', import.meta.url));
const profile = await fs.mkdtemp(path.join(os.tmpdir(), 'tb3-guide-browser-'));
const browser = spawn(executable, ['--headless=new','--disable-gpu','--disable-extensions',
  '--disable-background-networking','--no-default-browser-check','--no-first-run',
  '--remote-debugging-port=0','--user-data-dir=' + profile,'about:blank'], {windowsHide:true,stdio:'ignore'});
const exited = once(browser, 'exit').catch(() => {});
let socket;
try {
  let port;
  for (let i=0; i<100 && !port && browser.exitCode === null; i++) {
    port = await fs.readFile(path.join(profile,'DevToolsActivePort'),'utf8').catch(error => {
      if (error.code !== 'ENOENT') throw error;
    });
    if (!port) await delay(100);
  }
  assert.ok(port, 'Browser did not start its local DevTools endpoint');
  const pages = await (await fetch('http://127.0.0.1:' + port.split('\n')[0] + '/json/list')).json();
  socket = new WebSocket(pages.find(target => target.type === 'page').webSocketDebuggerUrl);
  await new Promise((resolve,reject) => {
    socket.addEventListener('open',resolve,{once:true});
    socket.addEventListener('error',reject,{once:true});
  });
  const errors = [], remote = [], pending = new Map(), events = new Map();
  let nextId = 0;
  socket.addEventListener('message', ({data}) => {
    const reply = JSON.parse(data);
    if (reply.id) {
      const {resolve,reject} = pending.get(reply.id);
      pending.delete(reply.id);
      if (reply.error) reject(new Error(reply.error.message)); else resolve(reply.result);
    } else {
      if (reply.method === 'Runtime.exceptionThrown') errors.push(reply.params.exceptionDetails.text);
      if (reply.method === 'Network.requestWillBeSent' && /^https?:/.test(reply.params.request.url))
        remote.push(reply.params.request.url);
      events.get(reply.method)?.();
      events.delete(reply.method);
    }
  });
  function send(method, params = {}) {
    return new Promise((resolve,reject) => {
      const id = ++nextId;
      pending.set(id,{resolve,reject});
      socket.send(JSON.stringify({id,method,params}));
    });
  }
  async function evaluate(expression) {
    const reply = await send('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true});
    if (reply.exceptionDetails) throw new Error(reply.exceptionDetails.exception?.description || expression);
    return reply.result.value;
  }
  async function expect(expression, label) { assert.equal(await evaluate(expression), true, label); }
  async function visit(locale, task) {
    const url = pathToFileURL(html);
    url.searchParams.set('lang', locale);
    url.hash = task;
    const loaded = new Promise(resolve => events.set('Page.loadEventFired',resolve));
    const reply = await send('Page.navigate',{url:url.href});
    assert.equal(reply.errorText,undefined);
    await loaded;
  }
  async function key(key, code, windowsVirtualKeyCode) {
    for (const type of ['keyDown','keyUp']) await send('Input.dispatchKeyEvent',{type,key,code,windowsVirtualKeyCode});
  }

  await send('Page.enable');
  await send('Runtime.enable');
  await send('Network.enable');
  await send('Network.emulateNetworkConditions',{offline:true,latency:0,downloadThroughput:0,uploadThroughput:0});
  await send('Emulation.setDeviceMetricsOverride',{width:1440,height:960,deviceScaleFactor:1,mobile:false});
  await visit('de','connect');
  await expect("document.documentElement.lang === 'de' && document.querySelector('h2').textContent.includes('TB-3 verbinden')", 'DE deep link');
  await expect("document.querySelectorAll('.callout').length >= 3 && location.protocol === 'file:'", 'Offline markers');
  await expect("Array.from(document.querySelectorAll('.svg-panel image')).every(i=>i.getAttribute('href').startsWith('data:image/png;base64,'))", 'Embedded images');
  await evaluate("document.querySelector('button.step').click()");
  await expect("document.querySelector('.callout[aria-pressed=true]').dataset.step === document.querySelector('button.step[aria-pressed=true]').dataset.step", 'Step selects its marker');
  await evaluate("document.querySelectorAll('.callout')[1].focus()");
  await key('Enter','Enter',13);
  await expect("document.activeElement.matches('button.step[aria-pressed=true]')", 'Keyboard marker focuses matching step');
  await evaluate("const zoomButton = document.querySelector('figcaption button'); zoomButton.focus(); zoomButton.click()");
  await expect("document.querySelector('dialog').open && document.querySelector('dialog svg') !== null", 'Zoom opens');
  await key('Escape','Escape',27);
  await evaluate('new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)))');
  await expect("!document.querySelector('dialog').open && document.activeElement.matches('figcaption button')", 'Escape restores focus');
  if (screenshot) {
    await evaluate('window.scrollTo(0,0)');
    const {data} = await send('Page.captureScreenshot',{format:'png'});
    await fs.writeFile(screenshot,Buffer.from(data,'base64'));
  }

  await evaluate("document.querySelector('[data-lang=fr]').click()");
  await expect("document.documentElement.lang === 'fr' && location.hash === '#connect' && new URLSearchParams(location.search).get('lang') === 'fr'", 'FR switch preserves task and URL');
  await evaluate("const search = document.querySelector('#search'); search.value='creer variation'; search.dispatchEvent(new Event('input'))");
  await expect("document.querySelector('#navigation [data-task=mutate]') !== null", 'Accent-insensitive search');
  await evaluate("search.value='zz_nonexistent_zz'; search.dispatchEvent(new Event('input'))");
  await expect("!document.querySelector('#no-results').hidden && document.querySelectorAll('#navigation a').length === 0", 'Search empty state');
  await evaluate("document.querySelector('#quick [data-task=step-guide]').click()");
  await expect("location.hash === '#step-guide' && document.querySelector('#steps').textContent.includes('STEP-GUIDE.md')", 'Quick navigation bypasses search filter');
  await evaluate("const previous = new Promise(resolve=>window.addEventListener('hashchange',()=>resolve(true),{once:true})); history.back(); previous");
  await expect("location.hash === '#connect' && document.querySelector('h2').textContent.includes('Connecter')", 'Browser back');

  await send('Emulation.setDeviceMetricsOverride',{width:390,height:844,deviceScaleFactor:1,mobile:true});
  await visit('en','prm-export');
  await expect("document.documentElement.lang === 'en' && document.querySelector('h2').textContent.includes('PRM comparison')", 'EN deep link');
  await expect("!document.querySelector('#sidebar').open && document.documentElement.scrollWidth <= 390", 'Mobile layout and compact navigation');
  await expect("!document.querySelector('#steps').textContent.includes('STEP-GUIDE.md') && document.querySelector('#steps').textContent.includes('manifest.json')", 'Separate release export workflow');
  await evaluate("document.querySelector('.reference summary').click()");
  await expect("document.querySelector('.reference').open && document.querySelector('.reference-body').innerText.includes('64')", 'Shared manual details visible');
  assert.deepEqual(errors, [], 'Browser exceptions');
  assert.deepEqual(remote, [], 'Network requests during offline test');
  console.log('Offline Chromium browser checks passed (DE, EN, FR, desktop and mobile).');
} finally {
  socket?.close();
  browser.kill();
  await Promise.race([exited, delay(2500)]);
  assert.ok(path.dirname(profile) === path.resolve(os.tmpdir()) && path.basename(profile).startsWith('tb3-guide-browser-'));
  await fs.rm(profile,{recursive:true,force:true,maxRetries:5,retryDelay:200}).catch(error =>
    console.warn('Temporary browser profile cleanup:', error.message));
}
