// After make, run node tests/studio-firefox.mjs. Uses a disposable profile
// and XDG tree, no browser automation packages and no real desktop output.
import assert from 'node:assert/strict'
import {spawn} from 'node:child_process'
import {randomBytes} from 'node:crypto'
import {mkdirSync, mkdtempSync, rmSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'

// Runs in the page, in the same module as the studio. Waiting for the actual
// draft / refresh promises avoids races with the debounce and loopback HTTP.
async function exercise() {
  const check = (condition, label) => { if (!condition) throw new Error(label) }
  async function until(condition) {
    for (let i=0; i<200 && !condition(); i++) await new Promise(resolve => setTimeout(resolve,25))
    check(condition(), 'Timed out waiting for ' + condition)
  }
  const click = (id,name) => {
    const b = [...$(id).querySelectorAll('button')].find(el => el.textContent === name)
    check(b,'Missing ' + name)
    b.click()
  }
  const errors = []
  window.addEventListener('error', event => errors.push(event.message))
  window.addEventListener('unhandledrejection', event => errors.push(String(event.reason)))
  try {
    await until(() => $('preview-error').hidden)
    if (paused) $('pause').click()
    await until(() => shownTime > 0)
    $('pause').click()
    await until(() => !rendering && !requested)
    // Let the real export request run without putting a file in Downloads.
    HTMLAnchorElement.prototype.click = () => {}
    $('download').click()
    await until(() => !$('download').disabled)
    const png = performance.getEntriesByType('resource').find(r => r.name.includes('/api/export?'))
    check(png && Number(new URL(png.name).searchParams.get('time')) === shownTime, 'Wrong export time')
    click('collections','Space')
    click('tabs','Motion')
    check($('title').textContent === 'Moth' && $('fps'), 'Browsing Space changed the active scene')
    click('scenes','Jupiter')
    click('collections','Animals')
    click('tabs','Scene')
    check($('moons') && !$('tracks'), 'Wrong settings for Jupiter')
    click('collections','Ocean')
    click('scenes','Koi')
    click('collections','Animals')
    click('tabs','Scene')
    check($('ripples') && !$('tracks'), 'Wrong settings for Koi')
    let count = 0
    for (const category of ['Classics','Ocean','Animals','Space']) {
      click('collections',category)
      for (const name of [...$('scenes').children].map(el => el.textContent)) {
        click('scenes',name)
        check($('title').textContent === name,'Selection failed for ' + name)
        for (const el of $('tabs').children) el.click()
        click('tabs','Motion')
        check($('fps').min === '5' && $('fps').max === '120','FPS range for ' + name)
        count++
      }
    }
    check(count === 38, 'Expected 38 scenes')
    click('tabs','Palettes')
    const form = $('settings').querySelector('form')
    form.querySelector('input').value = 'Test palette'
    form.requestSubmit()
    await until(() => !working)
    const remove = document.querySelector('[aria-label="Delete Test palette"]')
    check(remove,'Palette was not saved')
    await refresh()
    check(remove.isConnected, 'Refresh should keep unchanged palette controls')
    window.confirm = () => true
    remove.click()
    await until(() => !working)
    check(!remove.isConnected && !(await request('state')).palettes.length, 'Palette survived deletion after refresh')
    check($('notice').hidden, $('notice').textContent)
  } catch (error) {
    errors.push(error.message)
  }
  await fetch('/results',{method:'POST',headers:{Authorization:'Bearer '+token},body:JSON.stringify(errors)})
}

const root = mkdtempSync(join(tmpdir(),'asciispace-firefox-'))
const profile = join(root,'profile')
const token = randomBytes(32).toString('hex')
let server, browser, timer
try {
  mkdirSync(profile)
  Object.assign(process.env,{
    HOME:root,XDG_CONFIG_HOME:join(root,'config'),XDG_STATE_HOME:join(root,'state'),
    XDG_DATA_HOME:join(root,'data'),XDG_CACHE_HOME:join(root,'cache'),XDG_RUNTIME_DIR:root,
    ASCIISPACE_STUDIO_TOKEN:token,ASCIISPACE_BACKEND:'wayland',
  })
  const {studio} = await import('../desktop/studio.mjs')
  const log = console.log
  console.log = () => {} // --no-open normally prints the private URL
  try { server = await studio({open:false}) } finally { console.log = log }
  const url = 'http://127.0.0.1:' + server.address().port
  const {promise,resolve,reject} = Promise.withResolvers()
  const [handler] = server.listeners('request')
  server.removeListener('request',handler)
  server.on('request',(req,res) => {
    if (req.url === '/results' && req.headers.authorization === 'Bearer '+token) {
      let data = ''
      req.on('data',chunk => { data += chunk })
      req.on('end',() => { res.end(); resolve(data) })
      return
    }
    if (req.url === '/studio.js') {
      const end = res.end.bind(res)
      res.end = script => end(script + '\n;(' + exercise.toString() + ')()')
    }
    handler(req,res)
  })
  browser = spawn(process.env.FIREFOX || 'firefox',[
    '--headless','--no-remote','--profile',profile,'--width','940','--height','840',url+'/#'+token,
  ],{stdio:'ignore'})
  browser.on('error',reject)
  browser.on('exit',code => reject(new Error('Firefox exited early ('+code+')')))
  timer = setTimeout(() => reject(new Error('Firefox did not report results')),30000)
  assert.deepEqual(JSON.parse(await promise),[])
  log('Firefox passed 38 scenes, collection browsing, FPS limits, paused export and palette deletion after refresh.')
} finally {
  clearTimeout(timer)
  server?.close()
  server?.closeAllConnections()
  if (browser?.pid && browser.exitCode === null && browser.signalCode === null) {
    await new Promise(resolve => { browser.once('exit',resolve); browser.kill() })
  }
  rmSync(root,{recursive:true,force:true})
}
