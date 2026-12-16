// Smoke test of the WebAssembly build: node wasm/test.js <path of vlink_wasm.js>
'use strict';
const assert = require('node:assert');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const vlink = require(path.resolve(process.argv[2]));

// Amiga hunk object of "start: moveq #0,d0 / rts" in a code section, "start" exported
const OBJECT = '000003e700000001742e7300000003e800000001636f6465000003e90000000170004e75' +
  '000003ef0100000273746172740000000000000000000000000003f000000002737461727400' +
  '00000000000000000000000003f2';

(async () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'vlink-wasm-'));
  fs.mkdirSync(path.join(dir, 'obj'));
  fs.writeFileSync(path.join(dir, 'obj', 't.o'), Buffer.from(OBJECT, 'hex'));

  // relative paths are resolved against options.cwd
  let r = await vlink.run(['-bamigahunk', '-Bstatic', '-o', 'prog', 'obj/t.o'], { cwd: dir });
  assert.strictEqual(r.exitCode, 0, r.stderr);
  const exe = fs.readFileSync(path.join(dir, 'prog'));
  assert.strictEqual(exe.readUInt32BE(0), 0x3f3, 'HUNK_HEADER expected');
  assert.ok(exe.includes(Buffer.from('70004e75', 'hex')), 'code expected');

  // errors are reported on stderr with a non zero exit code
  r = await vlink.run(['-bamigahunk', '-o', path.join(dir, 'x'), path.join(dir, 'missing.o')]);
  assert.notStrictEqual(r.exitCode, 0);
  assert.match(r.stderr, /missing\.o/);
  assert.strictEqual(process.exitCode, undefined);

  fs.rmSync(dir, { recursive: true });
  console.log('wasm smoke test passed');
})().catch((e) => { console.error(e); process.exit(1); });
