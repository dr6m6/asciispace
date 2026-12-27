import test from 'node:test'
import assert from 'node:assert/strict'
import {execFileSync, spawnSync} from 'node:child_process'
import {existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {fileURLToPath} from 'node:url'
import {setTimeout as delay} from 'node:timers/promises'
import {png} from '../png.mjs'
import {scenes, defaults, validate, encode, palettes} from '../desktop/scenes.mjs'

const cli = fileURLToPath(new URL('../desktop/cli.mjs',import.meta.url))
const renderer = fileURLToPath(new URL('../plugin/asciispace',import.meta.url))
const run = (...args)=>execFileSync(process.execPath,[cli,...args],{encoding:'utf8',stdio:'pipe'})

async function isolated(t) {
  const root = mkdtempSync(join(tmpdir(),'asciispace-desktop-'))
  const env = {
    HOME:root,XDG_RUNTIME_DIR:root,XDG_STATE_HOME:join(root,'state'),XDG_CONFIG_HOME:join(root,'config'),
    XDG_DATA_HOME:join(root,'data'),XDG_CURRENT_DESKTOP:'ubuntu:GNOME',ASCIISPACE_BACKEND:'',
    ASCIISPACE_WIDTH:'400',ASCIISPACE_HEIGHT:'225',ASCIISPACE_LAUNCHER:join(root,'my % app','asciispace'),
  }
  for (const [key,value] of Object.entries(env)) {
    const previous = process.env[key]
    process.env[key] = value
    t.after(()=>{ if (previous===undefined) delete process.env[key]; else process.env[key]=previous })
  }
  t.after(()=>rmSync(root,{recursive:true,force:true}))
  return {root,...await import('../desktop/controller.mjs?root='+encodeURIComponent(root))}
}

test('standalone catalogue covers the renderer IDs with stable settings and validated ranges',()=>{
  const models = scenes.filter(s=>s.id!=='image')
  assert.deepEqual(run('list').trim().split('\n'),models.map(s=>s.id))
  assert.equal(new Set(models.map(s=>s.id)).size,46)
  assert.deepEqual(scenes.map(s=>s.shape).sort((a,b)=>a-b),
    Array.from({length:52},(_,i)=>i).filter(i=>![11,14,17,18,19].includes(i)))
  for (const {id,shape,controls} of scenes) {
    const scene = defaults(id)
    assert.equal(+encode(scene).split(' ')[0],shape)
    for (const {key,min,max} of controls) {
      assert.doesNotThrow(()=>validate({id,[key]:min}))
      assert.doesNotThrow(()=>validate({id,[key]:max}))
      assert.throws(()=>validate({id,[key]:max+1}))
    }
  }
  for (const invalid of [{id:'missing'},{id:'koI'},{id:'koi',ink:'#000'},{id:'koi',fps:121},
    {id:'moth',size:50.5},{id:'moth',motion:1},{id:'dog',unknown:1},{id:'jupiter',orbitSpeed:100}])
    assert.throws(()=>encode(invalid))
  assert.match(encode({id:'moth',season:2,snow:24}),/ 2 0 24 .* FFAACA /)
  assert.match(encode({id:'cat',interact:false,tracks:true,accent:'#111111'}),/ 0 1118481 1$/)
  assert.match(encode({id:'koi',motes:12}),/ 1 1 12 FF8151 94D1FA 100 100 100$/)
  assert.match(encode({id:'willow',wind:100,interact:false,branchLength:125}),/ 0 100 120 B9D8BD FFED87 125 100$/)
  assert.match(encode({id:'wheat',fireflies:0,awns:20}),/ 1 32 0 C68A3A FFED87 100 20$/)
  assert.match(encode({id:'manta',wingStroke:135}),/ 24 100 135 9DFCF8 276578 135 100 100$/)
  assert.match(encode({id:'nursery',stars:false}),/ 7 1 0 CFEEFF BCD3FF 4 100 100 100$/)
  assert.match(encode({id:'image',framing:2,alignX:17}),/ 2 17 50 0$/)
  const picture = encode({id:'image',sourceColors:true}).split(' ')
  assert.equal(picture.length,21)
  assert.equal(picture[20],'1')
  assert.throws(()=>validate({id:'image',sourceColors:1}))
  assert.throws(()=>validate({id:'moth',sourceColors:true}))
})

test('XDG state, palettes, nested template names and orbit anchors are independent of Noctalia',async t=>{
  const {root,dir,status,update} = await isolated(t)
  const initial = await status()
  assert.equal(initial.enabled,false)
  assert.equal(initial.backend,'gnome')
  assert.equal(initial.autostart,false)
  assert.deepEqual(initial.palettes,[])
  const palette = {...palettes[0],name:'My palette'}
  const name = '../my space/🐟'
  const first = await update({scene:{id:'jupiter',orbitSpeed:60},save:name,palettes:[palette]})
  const second = await update({scene:{...first.scene,size:82}})
  assert.deepEqual(second.orbit,first.orbit)
  await update({scene:{id:'blue-tang'}})
  const loaded = await update({load:name})
  assert.deepEqual(loaded.scene,first.scene)
  assert.deepEqual(loaded.palettes,[palette])
  assert.deepEqual(loaded.templates,[name])
  assert.equal(dir,join(root,'state','asciispace'))
  assert.equal(existsSync(join(root,'state','noctalia')),false)
  assert.equal(existsSync(join(root,'data','asciispace','my space')),false)
  await assert.rejects(update({save:'z'.repeat(41)}))
  await assert.rejects(update({palettes:[{...palette,ink:'bad'}]}))
  await assert.rejects(update({image:Buffer.from('bad')}))
  await assert.rejects(update({scene:{id:'image'}}))
  await assert.rejects(update({enabled:'true'}))
  assert.deepEqual((await update({remove:name})).templates,[])
  assert.deepEqual((await status()).palettes,[palette])
  assert.equal(JSON.parse(run('status','--json')).scene.id,'jupiter')
})

test('only opt-in XDG autostart entries created by this app can be changed',async t=>{
  const {root,status,update} = await isolated(t)
  const path = join(root,'config/autostart/asciispace.desktop')
  assert.equal((await status()).autostart,false)
  run('autostart','on')
  assert.equal((await status()).autostart,true)
  assert.match(readFileSync(path,'utf8'),/^Exec=".*my %% app\/asciispace" on$/m)
  run('autostart','off')
  assert.equal(existsSync(path),false)
  writeFileSync(path,'[Desktop Entry]\nExec=custom\n')
  await assert.rejects(update({autostart:true}),/custom/)
  await assert.rejects(update({autostart:false}),/custom/)
  assert.equal(readFileSync(path,'utf8'),'[Desktop Entry]\nExec=custom\n')
})

test('simultaneous template edits survive a stale writer and a recycled PID',async t=>{
  const {status,update,dir} = await isolated(t)
  const stale = join(dir,'controller.lock')
  mkdirSync(stale,{recursive:true})
  writeFileSync(join(stale,process.pid+'.stale.previous'),'')
  writeFileSync(join(dir,'renderer.json'),JSON.stringify({pid:process.pid,ticks:'stale'}))
  await Promise.all(['a','b','c'].map(save=>update({save})))
  assert.deepEqual((await status()).templates,['a','b','c'])
  assert.equal((await update({enabled:false})).enabled,false)
})

test('a full-size P6 template preserves the RGB data across palette changes and a new import',
  {skip:!!spawnSync('ffmpeg',['-version']).error},async t=>{
    const {dir,update} = await isolated(t)
    const path = join(dir,'image.gray')
    const first = await update({image:png(Buffer.alloc(16*9*3,Buffer.from([220,120,40])),16)})
    const original = readFileSync(path)
    assert.equal(first.hasImage,true)
    assert.equal(first.hasSourceColors,true)
    assert.equal(first.scene.id,'image')
    assert.equal(first.scene.sourceColors,true)
    const header = 'P6\n1280 720\n255\n'
    assert.equal(original.toString('ascii',0,header.length),header)
    assert.equal(original.length,header.length+1280*720*3)
    assert.deepEqual([...original.subarray(header.length,header.length+3)],[220,120,40])
    await update({save:'photo',scene:{...first.scene,invert:true,framing:2,alignX:17,sourceColors:false}})
    await update({image:png(Buffer.alloc(12,150),2)})
    assert.notDeepEqual(readFileSync(path),original)
    const loaded = await update({load:'photo'})
    assert.equal(loaded.scene.alignX,17)
    assert.equal(loaded.scene.invert,true)
    assert.equal(loaded.scene.sourceColors,false)
    assert.equal(loaded.hasSourceColors,true)
    const restored = await update({scene:{...loaded.scene,sourceColors:true},save:'original'})
    assert.equal(restored.scene.sourceColors,true)
    assert.equal((await update({load:'original'})).scene.sourceColors,true)
    assert.deepEqual(readFileSync(path),original)
  })

test('older P5 imports and templates remain usable without claiming unavailable colors',async t=>{
  const {root,dir,status,update} = await isolated(t)
  await status()
  const bytes = Buffer.concat([Buffer.from('P5\n2 1\n255\n'),Buffer.from([80,220])])
  const image = join(dir,'image.gray')
  const scene = {id:'image',invert:true,alignY:38}
  const folder = join(root,'data','asciispace','templates')
  const template = join(folder,Buffer.from('old').toString('base64url')+'.json')
  writeFileSync(image,bytes)
  writeFileSync(join(dir,'session.json'),JSON.stringify({scene}))
  writeFileSync(template,JSON.stringify({scene,gray:bytes.toString('base64')}))
  const saved = await status()
  assert.equal(saved.hasImage,true)
  assert.equal(saved.hasSourceColors,false)
  assert.equal(saved.scene.sourceColors,false)
  await update({save:'copy'})
  await update({scene:{id:'moth'}})
  for (const load of ['old','copy']) {
    const loaded = await update({load})
    assert.deepEqual(loaded.scene,saved.scene)
    assert.equal(loaded.hasSourceColors,false)
    assert.deepEqual(readFileSync(image),bytes)
  }
  await assert.rejects(update({scene:{...saved.scene,sourceColors:true}}),/original image again/)
  for (const bad of [Buffer.from('P6\n2 1\n255\nxx'),Buffer.from('P5\n1 1\n255\nxxx'),Buffer.alloc(3*1280*720+40)]) {
    writeFileSync(template,JSON.stringify({scene,gray:bad.toString('base64')}))
    await assert.rejects(update({load:'old'}),/Invalid stored picture/)
    assert.deepEqual(readFileSync(image),bytes)
  }
})

test('the compiled renderer accepts every standalone scene and hot reloads outside the plugin',
  {skip:!existsSync(renderer)},async t=>{
    const {dir,root,status,update} = await isolated(t)
    const runtime = join(root,'asciispace/frame.bmp')
    const record = ()=>JSON.parse(readFileSync(join(dir,'renderer.json'),'utf8'))
    await status()
    for (const {id} of scenes) if (id!=='image') {
      const result = spawnSync(renderer,['--frame',dir,encode({id}),'800','0','0'],{maxBuffer:2e6})
      assert.equal(result.status,0,id)
      assert.equal(result.stdout.length,800*450*4+54)
    }
    try {
      run('on','moth')
      assert.equal((await status()).enabled,true)
      const pid = record().pid
      assert.equal(readFileSync(runtime).readUInt32LE(18),400)
      run('set','koi','motes=112')
      await assert.rejects(update({enabled:false,scene:{id:'koi',size:201}}))
      await assert.rejects(update({enabled:false,save:' '}))
      assert.equal((await status()).enabled,true)
      assert.equal((await status()).scene.motes,112)
      assert.equal(record().pid,pid)
      const pixel = ()=>readFileSync(runtime).readUInt32LE(54)
      for (let i=0;i<80 && pixel()!==0xff020910;i++) await delay(25)
      assert.equal(pixel(),0xff020910)
    } finally { await update({enabled:false}) }
    assert.equal(existsSync(runtime),false)
  })
