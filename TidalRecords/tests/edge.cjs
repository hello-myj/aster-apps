// End-to-end check of the actual file:// page, CSP, browser canvas, storage
// and Web Audio. Use a temporary browser profile, never the user's profile.
const { chromium } = require('playwright-core')
const assert = require('node:assert/strict')
const path = require('node:path')
const fs = require('node:fs')
const { pathToFileURL } = require('node:url')
const root = path.resolve(__dirname, '..')
const url = pathToFileURL(path.join(root, 'dist/Play.html')).href
const out = path.join(root, 'build', 'offline')
fs.mkdirSync(out,{recursive:true})

async function check(mode) {
  const browser = await chromium.launch({
    channel:'msedge', headless:true,
    args:mode === 'jitless' ? ['--js-flags=--jitless'] : []
  })
  try {
    const page = await browser.newPage({viewport:{width:933,height:884},hasTouch:true})
    const errors = []
    page.on('pageerror',err=>errors.push(err.message))
    page.on('console',m=>{if(m.type()==='error')errors.push(m.text().slice(0,300))})
    if(mode==='denied') await page.addInitScript(()=>{
      WebAssembly.instantiate = async () => {throw new Error('Compilation disabled for test')}
    })
    const waitForGame = async () => {
      await page.waitForFunction(()=>document.querySelector('#note').textContent || frame>1,null,{timeout:10000})
      assert.equal(await page.locator('#note').textContent(),'')
      const result = await page.evaluate(()=>{
        const surface=document.querySelector('#screen')
        const data=surface.getContext('2d').getImageData(0,0,460,460).data
        return {colors:new Set(new Uint32Array(data.buffer)).size,
          wasm:typeof WebAssembly!=='undefined' && app.memory instanceof WebAssembly.Memory}
      })
      assert(result.colors>1000,'Black or incomplete first frame')
      assert.equal(result.wasm,mode==='native')
    }
    await page.goto(url+(mode==='compat'?'#compat':''))
    await waitForGame()
    const file=name=>path.join(out,mode+'-'+name+'.png')
    await page.locator('#sound').click()
    await page.waitForFunction(()=>music?.node && ac?.state==='running')
    await page.screenshot({path:file('title')})
    const bounds=await page.locator('#screen').boundingBox()
    const point=(x,y)=>[bounds.x+x*bounds.width/460,bounds.y+y*bounds.height/460]
    const tap=async(x,y)=>page.touchscreen.tap(...point(x,y))
    await tap(100,410)
    await page.waitForFunction(()=>music?.file.endsWith('1.mp3') && music.node && localStorage.length===1)
    await page.mouse.move(...point(146,106))
    await page.mouse.down()
    await page.mouse.move(...point(258,106),{steps:8})
    await page.mouse.up()
    await page.waitForFunction(()=>localStorage.length===2)
    const moves=async()=>page.evaluate(()=>{
      const data=atob(localStorage.getItem('aster.tidalrecords:/data/tide0.sav'))
      return data.charCodeAt(48)
    })
    assert.equal(await moves(),1)
    await page.reload()
    await waitForGame()
    await tap(100,410)
    await page.waitForFunction(()=>music?.file.endsWith('1.mp3') && music.node)
    assert.equal(await moves(),1)
    await page.screenshot({path:file('board')})
    assert.deepEqual(errors,[])
    console.log('Edge',browser.version(),mode,'passed: title, audio, touch, drag, save and reload')
  } finally {
    await browser.close()
  }
}
;(async()=>{
  for(const mode of ['native','jitless','denied','compat'])await check(mode)
})().catch(err=>{console.error(err);process.exitCode=1})
