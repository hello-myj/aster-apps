// Package the shipping WASM and its original asset table into one offline page.
// No asset paths are fetched at runtime, including when launched from file://.
'use strict'
const fs = require('node:fs')
const path = require('node:path')
const { loadPackage } = require('../tools/sim-root.cjs')('package')
const root = path.resolve(__dirname, '..')

function defaultPackage() {
  const app = fs.readFileSync(path.join(root, 'app.toml'), 'utf8')
  const id = app.match(/^id\s*=\s*"([a-zA-Z0-9_.-]+)"/m)[1]
  return path.join(root, 'dist/riscv/osptek-p4', id + '.ast')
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
  return player.replace('/*__PACKAGE__*/', () => json)
}

function build(input, output = path.join(root, 'dist/Play.html')) {
  const html = pack(input)
  fs.mkdirSync(path.dirname(output), { recursive: true })
  fs.writeFileSync(output, html)
  console.log(output, fs.statSync(output).size + ' bytes')
}

if (require.main === module) build(...process.argv.slice(2))
module.exports = { pack, build }
