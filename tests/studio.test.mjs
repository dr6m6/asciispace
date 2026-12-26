import test from 'node:test'
import assert from 'node:assert/strict'
import {existsSync, mkdtempSync, rmSync, readFileSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {randomBytes} from 'node:crypto'
import {request} from 'node:http'
import {setTimeout as delay} from 'node:timers/promises'

const built=existsSync(new URL('../plugin/asciispace',import.meta.url))
test('local studio isolates sessions, exports motion frames and recovers after renderer failure',
  {skip:!built},async t=>{
    const root=mkdtempSync(join(tmpdir(),'asciispace-studio-'))
    const key=randomBytes(32).toString('hex')
    const env={HOME:root,XDG_CONFIG_HOME:join(root,'config'),XDG_STATE_HOME:join(root,'state'),
      XDG_DATA_HOME:join(root,'data'),XDG_RUNTIME_DIR:root,ASCIISPACE_STUDIO_TOKEN:key,
      ASCIISPACE_BACKEND:'kde',ASCIISPACE_WIDTH:'400',ASCIISPACE_HEIGHT:'225'}
    for (const [k,v] of Object.entries(env)) {
      const old=process.env[k]
      process.env[k]=v
      t.after(()=>{if(old===undefined) delete process.env[k]; else process.env[k]=old})
    }
    const {studio}=await import('../desktop/studio.mjs')
    const {dir,update}=await import('../desktop/controller.mjs')
    const log=console.log
    let server
    try {
      console.log=()=>{}
      server=await studio({open:false})
    } finally {console.log=log}
    t.after(async()=>{
      server.close()
      server.closeAllConnections()
      await update({enabled:false})
      rmSync(root,{recursive:true,force:true})
    })
    const url='http://127.0.0.1:'+server.address().port
    const headers={authorization:'Bearer '+key,'content-type':'application/json'}
    const post=(path,data)=>fetch(url+path,{method:'POST',headers,body:JSON.stringify(data)})
    const get=path=>fetch(url+path,{headers})
    assert.equal((await fetch(url+'/api/state')).status,401)
    assert.equal((await fetch(url+'/api/state',{headers:{...headers,origin:'https://example.org'}})).status,403)
    assert.equal(await new Promise((resolve,reject)=>{
      request(url+'/api/state',{headers:{...headers,host:'example.org'}},res=>{
        res.resume()
        resolve(res.statusCode)
      }).on('error',reject).end()
    }),403)
    assert.equal((await get('/controller.mjs')).status,404)
    assert.equal((await post('/api/state',{image:'/tmp/not-a-file'})).status,400)
    assert.equal((await post('/api/state',{scene:{id:'moth',fps:200}})).status,400)
    assert.equal((await post('/api/preview',{scene:{id:'moth'},crop:true,time:2})).headers.get('content-type'),'image/bmp')
    const frame=async (width,time)=>{
      const result=await get('/api/export?width='+width+'&time='+time)
      assert.equal(result.headers.get('content-type'),'image/png')
      const data=Buffer.from(await result.arrayBuffer())
      assert.equal(data.readUInt32BE(16),width)
      assert.equal(data.readUInt32BE(20),width*9/16)
      return data
    }
    const initial=await frame(1920,0)
    assert.notDeepEqual(await frame(1920,1.3),initial)
    assert.deepEqual(await frame(1920,0),initial)
    await frame(3840,2)
    assert.equal((await get('/api/export?width=9999')).status,400)
    const result=await post('/api/state',{enabled:true})
    assert.equal((await result.json()).enabled,true)
    const framePath=join(root,'asciispace/frame.bmp')
    const record=JSON.parse(readFileSync(join(dir,'renderer.json'),'utf8'))
    assert.ok(existsSync(framePath))
    // This child was just launched with an isolated state directory.
    assert.ok(readFileSync('/proc/'+record.pid+'/cmdline','utf8').split('\0').includes(dir))
    process.kill(record.pid,'SIGKILL')
    for(let i=0;i<60 && (await (await get('/api/state')).json()).enabled;i++) await delay(20)
    assert.ok(existsSync(framePath))
    assert.equal((await post('/api/state',{enabled:false})).status,200)
    assert.ok(!existsSync(framePath))
  })
