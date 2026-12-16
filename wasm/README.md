# vlink for WebAssembly

`Makefile.wasm` builds vlink with [Emscripten](https://emscripten.org) into a
Node.js module (`vlink_wasm.js`) and its `.wasm` file, which must stay side by
side with the names they were built with. It reads and writes the host file
system directly (NODERAWFS), so it runs the same way as the native executable
on Linux, macOS and Windows, with no binary per platform.

```sh
source /path/to/emsdk/emsdk_env.sh
make -f Makefile.wasm
node wasm/test.js vlink_wasm.js
```

The CI (`.github/workflows/build.yml`) builds it this way, uploads it as the
`vlink-wasm` artifact, and attaches `vlink-wasm.zip` to the release of a tag.

## Use from JavaScript (e.g. a VS Code extension)

```js
const vlink = require('./vlink_wasm.js');

const { exitCode, stdout, stderr } = await vlink.run(
  ['-bamigahunk', '-Bstatic', '-o', 'uae/dh0/prog', 'build/main.o'],
  { cwd: '/my/workspace' } // directory for relative paths, default process.cwd()
);
```

- Every call creates a new instance (vlink keeps global state), sharing one
  compiled `WebAssembly.Module`.
- `stdout` and `stderr` hold vlink's output, in the same format as the native
  executable, and are not written to the process' own descriptors.
- `cwd` applies to this run only: `process.cwd()` is never changed, and
  neither is `process.exitCode`.

## Command line

```sh
node vlink_wasm.js -bamigahunk -o prog main.o
```

Same arguments, output and exit code as the native `vlink`.
