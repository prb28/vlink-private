// Emscripten --extern-post-js for the WebAssembly build of vlink (Makefile.wasm).
// Runs after the module factory is defined (module.exports = createVlink).

(function () {
  var factory = module.exports;
  var compiled; // WebAssembly.Module, compiled once and shared by every run

  function getCompiled() {
    if (!compiled) {
      var file = require('node:path').join(__dirname, __filename.replace(/^.*[\\/]/, '').replace(/\.[cm]?js$/, '.wasm'));
      compiled = WebAssembly.compile(require('node:fs').readFileSync(file));
    }
    return compiled;
  }

  /**
   * Runs vlink once, like the command line tool.
   * vlink keeps global state, so every run gets its own instance.
   * @param {string[]} args command line arguments (without the program name)
   * @param {{cwd?: string}} [options] cwd: directory for relative paths (default: process.cwd())
   * @returns {Promise<{exitCode: number, stdout: string, stderr: string}>}
   */
  async function run(args, options) {
    options = options || {};
    var out = [], err = [];
    var wasmModule = await getCompiled();
    var savedExitCode = process.exitCode;
    var instance = await factory({
      cwd: options.cwd,
      onStdout: (b) => out.push(b),
      onStderr: (b) => err.push(b),
      instantiateWasm: (imports, done) => {
        WebAssembly.instantiate(wasmModule, imports).then((i) => done(i, wasmModule));
        return {};
      },
    });
    var exitCode;
    try {
      exitCode = instance.callMain(args);
    } finally {
      // the runtime reports the exit status through process.exitCode
      process.exitCode = savedExitCode;
    }
    var text = (chunks) => Buffer.concat(chunks).toString('latin1');
    return { exitCode: exitCode, stdout: text(out), stderr: text(err) };
  }

  module.exports.run = run;

  // Command line use: node vlink_wasm.js [options] <objects>
  if (require.main === module) {
    factory().then((instance) => {
      process.exitCode = instance.callMain(process.argv.slice(2));
    });
  }
})();
