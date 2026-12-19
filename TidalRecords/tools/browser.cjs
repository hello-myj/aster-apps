// Package the shipping WASM and its original asset table into one offline page.
// No asset paths are fetched at runtime, including when launched from file://.
'use strict'
const fs = require('node:fs')
const path = require('node:path')
const { execFileSync } = require('node:child_process')
const { loadPackage } = require('../../../aster-sim/src/package')
const root = path.resolve(__dirname, '..')

function defaultPackage() {
  const app = fs.readFileSync(path.join(root, 'app.toml'), 'utf8')
  const id = app.match(/^id\s*=\s*"([a-zA-Z0-9_.-]+)"/m)[1]
  return path.join(root, 'dist/riscv', id + '.ast')
}

// Compile the exact same guest to plain JS at build time. The offline page
// needs neither the compiler nor dynamic code evaluation to use this path.
function compileFallback(wasm) {
  const compiler = [
    process.env.WASM2JS,
    path.join(root, 'node_modules/binaryen/bin/wasm2js'),
    path.join(root, '../PAL/port/node_modules/binaryen/bin/wasm2js')
  ].find(file => file && fs.existsSync(file))
  if (!compiler) throw Error('Install binaryen@123.0.0 or set WASM2JS to its bin/wasm2js script.')
  const dir = path.join(root, 'build', 'offline')
  fs.mkdirSync(dir, { recursive: true })
  const input = path.join(dir, 'game.wasm')
  fs.writeFileSync(input, wasm)
  const source = execFileSync(process.execPath, [
    compiler, input, '--all-features', '--alignment-lowering', '--emscripten'
  ], { encoding: 'utf8', windowsHide: true, maxBuffer: 8 * 1024 * 1024 })
  if (!/^function instantiate\(info\)/.test(source) || /<\/script/i.test(source))
    throw Error('Unexpected wasm2js output')
  return source.replace('function instantiate(info)', 'function instantiateJS(info)')
}

function pack(input = defaultPackage()) {
  const pkg = loadPackage(input)
  const player = fs.readFileSync(path.join(__dirname, 'player.html'), 'utf8')
  const module = new WebAssembly.Module(pkg.wasm)
  for (const { name, module: ns, kind } of WebAssembly.Module.imports(module)) {
    if (ns !== 'env' || kind !== 'function' || !player.includes('    ' + name + '('))
      throw Error('Offline player cannot provide ' + ns + '.' + name)
  }
  const payload = {
    id: pkg.manifest.id,
    wasm: pkg.wasm.toString('base64'),
    assets: [...pkg.assets].map(([name, file]) => ['/assets/' + name, file.toString('base64')])
  }
  const json = JSON.stringify(payload).replaceAll('<', '\\u003c')
  const fallback = compileFallback(pkg.wasm)
  return player.replace('/*__JS_GUEST__*/', () => fallback)
    .replace('/*__PACKAGE__*/', () => json)
}

function build(input, output = path.join(root, 'dist/Play.html')) {
  const html = pack(input)
  fs.mkdirSync(path.dirname(output), { recursive: true })
  fs.writeFileSync(output, html)
  console.log(output, fs.statSync(output).size + ' bytes')
}

if (require.main === module) build(...process.argv.slice(2))
module.exports = { pack, build }
