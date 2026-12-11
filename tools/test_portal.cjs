// DOM integration checks against the actual bundled page; no device/network writes.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {JSDOM} = require('../build/portal-tests/node_modules/jsdom');
const html = fs.readFileSync(path.join(__dirname, '../firmware/components/habbit_portal/portal.html'), 'utf8');
async function waitFor(check) {
  for (let i = 0; i < 40; i++) {
    if (check()) return;
    await new Promise(setImmediate);
  }
  assert.ok(check(), 'DOM did not reach the expected state');
}
async function fixture(aps, failScan=false) {
  const calls = [];
  let failSave = false;
  const dom = new JSDOM(html, {url:'http://tab5.test/', runScripts:'dangerously', beforeParse(w) {
    w.TextEncoder = TextEncoder;
    w.fetch = async (url, options={}) => {
      calls.push({url, ...options});
      if (url === '/config.json') {
        if (failScan) throw Error('offline');
        return {ok:true, json:async()=>({aps})};
      }
      if (failSave) throw Error('offline');
      return {ok:true};
    };
  }});
  await waitFor(()=>!dom.window.document.getElementById('refresh').disabled);
  const $ = id=>dom.window.document.getElementById(id);
  const input = (id,value)=>{$(id).value=value;$(id).dispatchEvent(new dom.window.Event('input',{bubbles:true}));};
  const submit = ()=>$('setup-form').dispatchEvent(new dom.window.Event('submit',{bubbles:true,cancelable:true}));
  return {dom,$,input,submit,calls, fail:()=>{failSave=true;}};
}
(async()=>{
  const evil = '<img src=x onerror="alert(1)">';
  const t = await fixture([{}, {ssid:'Casa & salón',rssi:-42,lock:1}, {ssid:'Casa & salón',rssi:-75,lock:1}, {ssid:evil,rssi:-60,lock:0}]);
  const buttons = [...t.$('networks').children];
  assert.equal(buttons.length,2,'duplicate SSIDs are merged');
  assert.equal(t.$('networks').querySelector('img'),null,'SSIDs cannot inject markup');
  assert.ok(t.$('networks').textContent.includes(evil));
  buttons[0].click();
  t.input('password','prueba + & á');
  t.$('show-password').click();
  assert.equal(t.$('password').type,'text');
  t.submit();
  await waitFor(()=>!t.$('sent').hidden);
  const save=t.calls.find(c=>c.url==='/wifisave');
  assert.equal(save.method,'POST');
  const params=new URLSearchParams(save.body);
  assert.equal(params.get('ssid'),'Casa & salón');
  assert.equal(params.get('psk'),'prueba + & á');
  assert.equal(t.$('password').value,'','password cleared after sending');
  t.$('edit').click();
  buttons[1].click();
  assert.equal(t.$('password-field').hidden,true);
  t.submit();
  await waitFor(()=>!t.$('sent').hidden);
  assert.equal(new URLSearchParams(t.calls.filter(c=>c.url==='/wifisave').at(-1).body).get('psk'),'');
  t.dom.window.close();
  const f = await fixture([],true);
  assert.match(f.$('scan-status').textContent,/No hemos podido/);
  f.$('manual-toggle').click();
  f.input('ssid','á'.repeat(17));
  f.submit();
  assert.match(f.$('form-error').textContent,/32 bytes/);
  f.input('ssid','Red oculta');
  f.fail();f.submit();
  await waitFor(()=>!f.$('form-error').hidden && !f.$('connect').disabled);
  assert.equal(f.$('sent').hidden,true,'failed saves never claim success');
  assert.equal(f.$('connect').disabled,false,'retry remains available');
  f.dom.window.close();
  console.log('Portal: protected/open networks, duplicates, escaped SSIDs, POST encoding, manual entry, UTF-8 limit, and failed-save retry passed.');
})().catch(e=>{console.error(e);process.exitCode=1;});
