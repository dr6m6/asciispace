import test from 'node:test'
import assert from 'node:assert/strict'
import {execFileSync, spawn, spawnSync} from 'node:child_process'
import {once} from 'node:events'
import {copyFileSync, existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {setTimeout as delay} from 'node:timers/promises'
import {fileURLToPath} from 'node:url'
import {coats, encode, orbitSpeeds, palettes, scenes} from '../desktop/scenes.mjs'
import {png} from '../png.mjs'

const desktop = fileURLToPath(new URL('../desktop/',import.meta.url))
const renderer = fileURLToPath(new URL('../plugin/asciispace',import.meta.url))
const built = existsSync(renderer)
const temporary = ()=>mkdtempSync(join(tmpdir(),'asciispace studio-'))

test('studio starts the installed Qt app or checkout binary with Node and the absolute bridge path',t=>{
  const root = temporary()
  t.after(()=>rmSync(root,{recursive:true,force:true}))
  const local = join(root,'desktop')
  mkdirSync(local)
  mkdirSync(join(root,'build'))
  for (const file of ['cli.mjs','controller.mjs','scenes.mjs']) copyFileSync(join(desktop,file),join(local,file))
  const env = {...process.env,ASCIISPACE_LAUNCHER:join(root,'asciispace')}
  const run = (...args)=>spawnSync(process.execPath,[join(local,'cli.mjs'),...args],{env,encoding:'utf8'})
  assert.match(run().stderr,/make studio/)
  for (const folder of ['build','desktop']) {
    const file = join(root,folder,'asciispace-studio')
    writeFileSync(file,'#!'+process.execPath+'\nconsole.log(JSON.stringify([process.env.ASCIISPACE_LAUNCHER,...process.argv.slice(1)]))\n',{mode:0o755})
    const result = run(...(folder==='build' ? [] : ['studio']))
    assert.equal(result.status,0,result.stderr)
    assert.deepEqual(JSON.parse(result.stdout),[env.ASCIISPACE_LAUNCHER,file,process.execPath,join(local,'studio.mjs')])
  }
  assert.equal(run('--port','42').status,1)
  assert.equal(run('studio','--no-open').status,1)
})

function studio(t) {
  const root = temporary()
  const env = {...process.env,HOME:root,XDG_CONFIG_HOME:join(root,'config'),XDG_STATE_HOME:join(root,'state'),
    XDG_DATA_HOME:join(root,'data'),XDG_RUNTIME_DIR:root,ASCIISPACE_BACKEND:'kde',
    ASCIISPACE_WIDTH:'400',ASCIISPACE_HEIGHT:'225'}
  const child = spawn(process.execPath,[join(desktop,'studio.mjs')],{env,timeout:30000})
  const done = once(child,'close')
  let errors = ''
  child.stderr.setEncoding('utf8').on('data',data=>{ errors+=data })
  t.after(async()=>{
    child.stdin.end()
    child.stdout.resume()
    const result = await done
    if (existsSync(join(root,'state/asciispace/renderer.json')))
      execFileSync(process.execPath,[join(desktop,'cli.mjs'),'off'],{env})
    rmSync(root,{recursive:true,force:true})
    assert.deepEqual(result,[0,null],errors)
    assert.equal(errors,'')
  })

  const chunks = child.stdout[Symbol.asyncIterator]()
  let pending = Buffer.alloc(0)
  async function bytes(length) {
    const output = Buffer.alloc(length)
    for (let offset=0;offset<length;) {
      if (!pending.length) {
        const {value,done} = await chunks.next()
        assert.ok(!done,errors || 'Incomplete studio reply')
        pending = value
      }
      const count = pending.copy(output,offset)
      pending = pending.subarray(count)
      offset += count
    }
    return output
  }
  async function read() {
    const header = await bytes(8)
    assert.ok(header.readUInt32BE()<=1024*1024 && header.readUInt32BE(4)<=40*1024*1024)
    const json = JSON.parse((await bytes(header.readUInt32BE())).toString())
    const size = header.readUInt32BE(4)
    if (!size) return json
    if (Object.hasOwn(json,'utc')) return {...json,pixels:await bytes(size)}
    assert.deepEqual(json,{})
    return bytes(size)
  }
  const ask = data=>{
    child.stdin.write(JSON.stringify(data)+'\n')
    return read()
  }
  return {root,child,done,ask,read}
}

test('stdio handles partial UTF-8, mixed requests, large lines and invalid edits in order',async t=>{
  const {root,child,read,ask,done} = studio(t)
  const {state,...catalogue} = await ask({op:'init'})
  assert.deepEqual(catalogue,{scenes,palettes,coats,orbitSpeeds})
  assert.equal(state.enabled,false)
  assert.equal(state.hasImage,false)
  const save = 'звезда 🐟'
  const edit = Buffer.from(JSON.stringify({op:'update',edit:{save,scene:{id:'jupiter',orbitSpeed:60}}})+'\n')
  const cut = edit.indexOf('🐟')+1
  child.stdin.write(edit.subarray(0,cut))
  await delay(10)
  child.stdin.write(edit.subarray(cut))
  const saved = (await read()).state
  assert.deepEqual(saved.templates,[save])
  assert.equal(saved.orbit.rate,60)
  child.stdin.write('x'.repeat(256*1024)+'\n{\nnull\n')
  child.stdin.write(Buffer.from([0xff,10]))
  child.stdin.write('{"op":"state"}\n'.repeat(64))
  assert.match((await read()).error,/large/)
  for (let i=0;i<3;i++) assert.ok((await read()).error)
  for (let i=0;i<64;i++) assert.deepEqual((await read()).state,saved)
  for (const item of [
    {op:'update',edit:{image:'file'}},{op:'update',edit:{scene:{id:'moth',fps:200}}},
    {op:'import',path:'relative.png'},{op:'import',path:root},{op:'toString'},
    {op:'preview',scene:saved.scene,time:2,crop:1},{op:'preview',scene:saved.scene,time:-1},
    {op:'preview',scene:{id:'moth'},time:0,utc:1700000000},
    {op:'preview',scene:saved.scene,time:0,utc:null},{op:'preview',scene:saved.scene,time:0,utc:'1'},
    {op:'preview',scene:saved.scene,time:0,utc:1.5},{op:'preview',scene:saved.scene,time:0,utc:-1},
    {op:'export',scene:saved.scene,time:0,width:1920,utc:253402300800},
    {op:'export',scene:saved.scene,time:0,width:1920,path:join(root,'test.png')},
    {op:'export',scene:saved.scene,time:0,width:9999},
  ]) assert.equal(typeof (await ask(item)).error,'string')
  assert.deepEqual((await ask({op:'state'})).state,saved)
  child.stdin.end('{"op":"update","edit":{"autostart":true}}')
  await done
  assert.ok(!existsSync(join(root,'config/autostart/asciispace.desktop')))
})

test('the bridge exits cleanly if the native window closes its read pipe',async t=>{
  const {child,done} = studio(t)
  child.stdout.destroy()
  child.stdin.write('{"op":"init"}\n')
  await done
})

test('import accepts a local image without starting the wallpaper',
  {skip:!!spawnSync('ffmpeg',['-version']).error},async t=>{
    const {root,ask} = studio(t)
    const path = join(root,'моя картинка.png')
    writeFileSync(path,png(Buffer.alloc(12,80),2))
    const {state} = await ask({op:'import',path})
    assert.equal(state.scene.id,'image')
    assert.equal(state.hasImage,true)
    assert.equal(state.enabled,false)
  })

test('restoring source colors reproduces the imported preview and PNG after recoloring',
  {skip:!built || !!spawnSync('ffmpeg',['-version']).error},async t=>{
    const {root,ask} = studio(t)
    const path = join(root,'color.png')
    writeFileSync(path,png(Buffer.alloc(12,Buffer.from([220,120,40])),2))
    const {state:{scene}} = await ask({op:'import',path})
    const preview = {op:'preview',scene,time:0,crop:true}
    const original = await ask(preview)
    const hasOrange = frame=>{
      for (let i=54;i<frame.length;i+=4) if (frame.readUIntLE(i,3)===0xdc7828) return true
      return false
    }
    assert.ok(hasOrange(original))
    const output = {op:'export',scene,time:0,width:1920}
    const exported = await ask(output)
    const recolored = {...scene,sourceColors:false,ink:'#00ff00',glow:'#000000'}
    const {state} = await ask({op:'update',edit:{scene:recolored}})
    assert.ok(!hasOrange(await ask({...preview,scene:state.scene})))
    const restored = {...state.scene,sourceColors:true}
    assert.deepEqual(await ask({...preview,scene:restored}),original)
    assert.deepEqual(await ask({...output,scene:restored}),exported)
  })

test('preview returns BMP and export encodes the requested scene and time as PNG',{skip:!built},async t=>{
  const {root,ask} = studio(t)
  const scene = {id:'moth',ink:'#ff0088'}
  const preview = {op:'preview',scene,time:1.375}
  assert.ok((await ask({...preview,scene:{id:'image'}})).error)
  const image = await ask(preview)
  assert.equal(image.toString('ascii',0,2),'BM')
  assert.equal(image.readUInt32LE(18),800)
  assert.equal(image.readInt32LE(22),-450)
  assert.equal(image.length,800*450*4+54)
  const args = ['--frame',join(root,'state/asciispace'),encode(scene),'800','0','1.375']
  assert.deepEqual(image,execFileSync(renderer,args,{maxBuffer:image.length}))
  assert.notDeepEqual(await ask({...preview,crop:true}),image)
  const frame = async (width,time,settings=scene)=>{
    const data = await ask({op:'export',scene:settings,time,width})
    assert.equal(data.toString('hex',0,8),'89504e470d0a1a0a')
    assert.equal(data.readUInt32BE(16),width)
    assert.equal(data.readUInt32BE(20),width*9/16)
    return data
  }
  const initial = await frame(1920,0)
  assert.notDeepEqual(await frame(1920,1.3),initial)
  assert.notDeepEqual(await frame(1920,0,{id:'moth'}),initial)
  assert.deepEqual(await frame(1920,0),initial)
  await frame(3840,2)
  assert.equal((await ask({op:'state'})).state.enabled,false)
})

test('Jupiter holds the displayed orbit during pause and PNG export',{skip:!built},async t=>{
  const {root,ask} = studio(t)
  const time = 3.125
  const before = Math.floor(Date.now()/1000)
  const live = await ask({op:'preview',scene:{id:'jupiter'},time})
  assert.ok(live.utc>=before && live.utc<=Math.floor(Date.now()/1000))
  const {state} = await ask({op:'update',edit:{scene:{id:'jupiter',orbitSpeed:3600}}})
  const preview = {op:'preview',time,scene:state.scene}
  await delay(80)
  const {utc,pixels} = await ask(preview)
  assert.ok(Number.isInteger(utc) && utc>=state.orbit.utc+120)
  const changing = await ask({...preview,scene:{...state.scene,orbitSpeed:5}})
  assert.ok(changing.utc>=utc,'an unsaved speed change must not rewind the orbit')
  assert.equal(pixels.length,800*450*4+54)
  const exportFrame = {op:'export',scene:state.scene,time,width:1920,utc}
  const frozen = await ask(exportFrame)
  assert.ok(Buffer.isBuffer(frozen))
  await delay(80)
  assert.ok((await ask(preview)).utc>utc)
  assert.deepEqual(await ask({...preview,utc}),{utc,pixels})
  assert.deepEqual(await ask(exportFrame),frozen)
  assert.notDeepEqual(await ask({...exportFrame,utc:utc+3600}),frozen)
  assert.deepEqual((await ask({op:'state'})).state.orbit,state.orbit)

  const args = ['--frame',join(root,'state/asciispace'),encode(state.scene,state.orbit),'800','0',String(time)]
  assert.deepEqual(execFileSync(renderer,[...args,String(utc)],{maxBuffer:pixels.length}),pixels)
  for (const stamp of ['','-1','1.5','3e10','253402300800','9'.repeat(40)])
    assert.equal(spawnSync(renderer,[...args,stamp]).status,1)
})

test('explicit off clears the last desktop frame after a renderer crash',{skip:!built},async t=>{
  const {root,ask} = studio(t)
  const dir = join(root,'state/asciispace')
  const frame = join(root,'asciispace/frame.bmp')
  assert.equal((await ask({op:'update',edit:{enabled:true}})).state.enabled,true)
  const {pid} = JSON.parse(readFileSync(join(dir,'renderer.json'),'utf8'))
  assert.ok(existsSync(frame))
  // Only signal the child renderer launched with this private directory.
  assert.ok(readFileSync('/proc/'+pid+'/cmdline','utf8').split('\0').includes(dir))
  process.kill(pid,'SIGKILL')
  for (let i=0;i<60 && (await ask({op:'state'})).state.enabled;i++) await delay(20)
  assert.equal((await ask({op:'state'})).state.enabled,false)
  assert.ok(existsSync(frame))
  assert.equal((await ask({op:'update',edit:{enabled:false}})).state.enabled,false)
  assert.ok(!existsSync(frame))
})
