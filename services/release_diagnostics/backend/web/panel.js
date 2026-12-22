const $ = id => document.getElementById(id);
const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));
const textEncoder = new TextEncoder();
const textDecoder = new TextDecoder();
const chunkSize = 48 * 1024;
const uid = 'SERVICE_UID_TEMPLATE';
let module, session, app;
let busy = false;

class Writer {
  constructor() { this.parts = []; }
  number(value) {
    const buffer = new Uint8Array(8);
    new DataView(buffer.buffer).setBigUint64(0, BigInt(value), true);
    this.parts.push(buffer);
    return this;
  }
  blob(value) { this.number(value.length); this.parts.push(value); return this; }
  text(value) { return this.blob(textEncoder.encode(value)); }
  bytes() {
    const output = new Uint8Array(this.parts.reduce((sum, part) => sum + part.length, 0));
    let offset = 0;
    for (const part of this.parts) { output.set(part, offset); offset += part.length; }
    return output;
  }
}
class Reader {
  constructor(data) { this.data = data; this.offset = 0; }
  number() {
    const value = Number(new DataView(this.data.buffer, this.data.byteOffset + this.offset, 8).getBigUint64(0, true));
    this.offset += 8;
    return value;
  }
  blob() {
    const size = this.number();
    if (!Number.isSafeInteger(size) || size > this.data.length - this.offset) throw new Error('Invalid Æthernet reply');
    const chunk = this.data.slice(this.offset, this.offset + size);
    this.offset += size;
    return chunk;
  }
  text() { return textDecoder.decode(this.blob()); }
}
function sync(populate) {
  return new Promise((resolve, reject) => module.FS.syncfs(populate, error => error ? reject(error) : resolve()));
}
async function connect() {
  if (module) return;
  if (!crossOriginIsolated) throw new Error('This page requires the browser isolation headers for Æthernet WASM.');
  if (!/^[a-f0-9]{8}(-[a-f0-9]{4}){3}-[a-f0-9]{12}$/.test(uid)) throw new Error('Configure the Æthernet service UID.');
  const wasmUrl = new URL('./note-aether.wasm', import.meta.url);
  const wasmResponse = await fetch(wasmUrl, {cache: 'no-store'});
  if (!wasmResponse.ok) throw new Error('Cannot load the Æthernet module (HTTP ' + wasmResponse.status + ').');
  module = await globalThis.CreateNoteModule({
    wasmBinary: new Uint8Array(await wasmResponse.arrayBuffer()),
    mainScriptUrlOrBlob: new URL('./note-aether.js', import.meta.url).href,
  });
  module.FS.mkdir('/note-identity');
  module.FS.mount(module.IDBFS, {}, '/note-identity');
  await sync(true);
  if (!module.ccall('NoteStart', 'number', ['string'], [uid])) throw new Error('Cannot start Æthernet.');
  for (let attempt = 0; attempt < 450; ++attempt) {
    const ready = module.ccall('NoteReady', 'number', [], []);
    if (ready === 1) { await sync(false); return; }
    if (ready < 0) break;
    await sleep(200);
  }
  throw new Error('Æthernet could not connect. Reload to retry.');
}
async function call(op, message) {
  await connect();
  const data = message.bytes();
  const buffer = module._malloc(131072);
  try {
    module.HEAPU8.set(data, buffer);
    if (!module.ccall('NoteSend', 'number', ['number','number','number'], [op, buffer, data.length])) {
      throw new Error('A request is already pending.');
    }
    for (let attempt = 0; attempt < 600; ++attempt) {
      const length = module.ccall('NoteRead', 'number', ['number','number'], [buffer, 131072]);
      if (length) {
        const reply = new Reader(module.HEAPU8.slice(buffer + 1, buffer + length));
        if (!module.HEAPU8[buffer]) throw new Error(reply.text());
        return reply;
      }
      await sleep(150);
    }
    module.ccall('NoteCancel', null, [], []);
    throw new Error('The Æthernet service did not respond.');
  } finally { module._free(buffer); }
}
const request = () => new Writer().text(app).text(session);
const notify = value => { $('message').textContent = value; };
async function action(task) {
  if (busy) return;
  busy = true;
  const buttons = document.querySelectorAll('button');
  buttons.forEach(button => { button.disabled = true; });
  try { await task(); }
  catch (error) { notify(error.message); }
  finally { busy = false; buttons.forEach(button => { button.disabled = false; }); }
}
async function refresh() {
  const reply = await call(15, request());
  const role = reply.text();
  const total = reply.number();
  $('installations').replaceChildren();
  for (let i = 0; i < total; ++i) {
    const row = $('installations').insertRow();
    for (const value of [reply.text(), reply.text(), reply.number(), reply.number()]) {
      row.insertCell().textContent = value;
    }
  }
  const channels = [];
  for (const platform of ['Windows', 'Android']) for (const channel of ['beta', 'stable']) {
    const data = reply.blob();
    channels.push(platform + ' ' + channel + ' · ' + (data.length ? new Reader(data).text() : '—'));
  }
  $('channels').textContent = channels.join(' | ');
  $('workspace').hidden = false;
  $('grant').hidden = role !== 'owner';
  $('release').hidden = $('promote').hidden = role === 'viewer';
  notify('Signed in as ' + role + '.');
}
function form(id, handler) {
  $(id).addEventListener('submit', event => {
    event.preventDefault();
    const data = new FormData(event.currentTarget);
    action(() => handler(data));
  });
}
form('signin', async fields => {
  $('workspace').hidden = $('bootstrap').hidden = true;
  $('diagnostics-summary').replaceChildren();
  $('diagnostics-status').textContent = 'Choose a release to load its explicitly attributed telemetry.';
  $('diagnostics-time').textContent = '';
  app = fields.get('app');
  session = '';
  $('signin').elements.password.value = '';
  notify('Connecting through Æthernet…');
  session = (await call(11, new Writer().text(app).text(fields.get('email').toLowerCase()).text(fields.get('password')))).text();
  if (app === 'console') {
    $('bootstrap').hidden = false;
    notify('Signed into the console.');
  } else await refresh();
});
form('diagnostics', async fields => {
  $('diagnostics-summary').replaceChildren();
  $('diagnostics-status').textContent = 'Loading this application and release through Æthernet…';
  $('diagnostics-time').textContent = '';
  const platform = fields.get('platform'), version = fields.get('version');
  try {
    const reply = await call(24, request().text(platform).text(version));
    const summary = JSON.parse(reply.text());
    if (summary.schema !== 1 || summary.application !== app ||
        summary.platform !== platform || summary.release !== version) {
      throw new Error('The service returned a different diagnostics scope.');
    }
    const row = $('diagnostics-summary').insertRow();
    for (const key of ['log_records', 'error_records', 'warning_records', 'metric_samples', 'emitter_count']) {
      if (!Number.isSafeInteger(summary[key]) || summary[key] < 0) throw new Error('Invalid diagnostics aggregate.');
      row.insertCell().textContent = summary[key];
    }
    $('diagnostics-status').textContent = summary.status === 'ready' ?
      'Matched explicit product, emitter UID and build commit bindings for ' + app + ' / ' + platform + ' / ' + version + '.' :
      'No matching telemetry has been captured for this explicitly configured release.';
    if (summary.attribution_scope === 'build') $('diagnostics-status').textContent += ' Historical records have build scope; release context is unavailable.';
    $('diagnostics-time').textContent = 'Keeper receipt window: ' + summary.receipt_from + ' — ' + summary.receipt_to +
      '. Exported: ' + summary.generated_at + '. Latest receipt: ' + (summary.latest_received || 'none') + '.';
    notify('Release diagnostics loaded.');
  } catch (error) {
    $('diagnostics-summary').replaceChildren();
    $('diagnostics-status').textContent = 'Release diagnostics unavailable: ' + error.message;
    throw error;
  }
});
form('create', async fields => {
  await call(16, request().text(fields.get('app')));
  $('signin').elements.app.value = fields.get('app');
  notify('Workspace created. Sign in to open it.');
});
form('grant', async fields => {
  await call(17, request().text(fields.get('email').toLowerCase()).text(fields.get('role')));
  notify('Access granted.');
});
form('release', async fields => {
  const match = /^deploy ([a-z0-9_-]{1,64}) (windows|android) (beta|stable)$/i.exec(fields.get('command').trim());
  if (!match) throw new Error('Use “Deploy VERSION windows beta” or choose android and stable.');
  const [, version, platform, channel] = match.map(value => value.toLowerCase());
  const file = fields.get('artifact');
  if (!file.size || file.size > 128 * 1024 * 1024) throw new Error('Choose an artifact up to 128 MiB.');
  const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', await file.arrayBuffer()));
  const hash = Array.from(digest, byte => byte.toString(16).padStart(2, '0')).join('');
  const release = () => request().text(platform).text(version);
  let offset = (await call(18, release().number(file.size).text(hash).number(fields.get('schema')))).number();
  while (offset < file.size) {
    const block = new Uint8Array(await file.slice(offset, offset + chunkSize).arrayBuffer());
    const next = (await call(19, release().number(offset).blob(block))).number();
    if (next !== offset + block.length) throw new Error('Invalid upload offset.');
    offset = next;
    notify('Uploaded ' + Math.floor(100 * offset / file.size) + '%.');
  }
  await call(20, release());
  await call(21, release().text(channel));
  await refresh();
  notify('Deployed ' + version + ' to ' + platform + ' ' + channel + '.');
});
form('promote', async fields => {
  await call(21, request().text(fields.get('platform')).text(fields.get('version')).text(fields.get('channel')));
  await refresh();
  notify('Channel updated.');
});
$('refresh').onclick = () => action(refresh);
