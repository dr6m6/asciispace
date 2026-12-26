import {createServer} from 'node:http'
import {randomBytes} from 'node:crypto'
import {execFile, spawn} from 'node:child_process'
import {readFile} from 'node:fs/promises'
import {once} from 'node:events'
import {promisify} from 'node:util'
import {binary, dir, status, update} from './controller.mjs'
import {encode} from './scenes.mjs'
import {png} from '../png.mjs'

const run = promisify(execFile)
const assets = new Map([
  ['/', ['ui/index.html', 'text/html']],
  ['/index.html', ['ui/index.html', 'text/html']],
  ['/studio.js', ['ui/studio.js', 'text/javascript']],
  ['/studio.css', ['ui/studio.css', 'text/css']],
  ['/scenes.mjs', ['scenes.mjs', 'text/javascript']],
])
const policy = [
  "default-src 'none'", "script-src 'self'", "style-src 'self' 'unsafe-inline'",
  "connect-src 'self'", "img-src 'self' blob: data:", "frame-ancestors 'none'",
  "base-uri 'none'", "form-action 'none'",
].join('; ')

function fail(code,message) {
  throw Object.assign(new Error(message), {httpCode:code})
}

async function body(req,limit) {
  if (+req.headers['content-length']>limit) fail(413,'File too large')
  const chunks = []
  let length = 0
  for await (const chunk of req) {
    length += chunk.length
    if (length>limit) fail(413,'File too large')
    chunks.push(chunk)
  }
  return Buffer.concat(chunks)
}

async function params(req) {
  if (req.headers['content-type']?.split(';')[0]!=='application/json') fail(415,'Expected JSON')
  const value = JSON.parse((await body(req,128*1024)).toString())
  if (!value || Array.isArray(value) || typeof value!=='object') fail(400,'Expected an object')
  return value
}

// One render per request, independent of the desktop switch. Binary data
// goes straight through the pipe, never through an image path from the web.
export async function render(scene,orbit,width,time,crop) {
  if (![800,1920,3840].includes(width) || !Number.isFinite(time) || time<0 || time>1e8)
    fail(400,'Invalid frame dimensions or time')
  const settings = encode(scene,orbit)
  const length = width*width*9/16*4+54
  let bmp
  try {
    const result = await run(binary,['--frame',dir,settings,String(width),crop?'1':'0',String(time)],
      {encoding:'buffer',maxBuffer:length,timeout:8000})
    bmp=result.stdout
  } catch {
    fail(422,'Could not render this frame. Check the renderer and imported picture.')
  }
  if (bmp.length!==length || bmp.toString('ascii',0,2)!=='BM') fail(500,'Incomplete frame')
  if (width===800) return bmp
  const rgb = Buffer.allocUnsafe((length-54)/4*3)
  for (let from=54,to=0;from<length;from+=4) {
    rgb[to++]=bmp[from+2]
    rgb[to++]=bmp[from+1]
    rgb[to++]=bmp[from]
  }
  return png(rgb,width)
}

export async function studio({port=0,open=true}={}) {
  if (!Number.isInteger(port) || port<0 || port>65535) throw new Error('Invalid studio port')
  const token=process.env.ASCIISPACE_STUDIO_TOKEN ?? randomBytes(32).toString('hex')
  delete process.env.ASCIISPACE_STUDIO_TOKEN
  if (!/^[a-f0-9]{64}$/.test(token)) throw new Error('Expected a 64-digit hex studio token')
  let current=await status()
  let busy=0, last=Date.now(), origin
  const server=createServer({requestTimeout:30000,headersTimeout:10000},async (req,res)=>{
    res.setHeader('content-security-policy',policy)
    res.setHeader('cache-control','no-store')
    res.setHeader('referrer-policy','no-referrer')
    res.setHeader('cross-origin-resource-policy','same-origin')
    res.setHeader('x-content-type-options','nosniff')
    function send(data,type='application/json') {
      res.setHeader('content-type',type)
      res.end(type==='application/json' ? JSON.stringify(data) : data)
    }
    try {
      if ('http://'+req.headers.host!==origin ||
          (req.headers.origin && req.headers.origin!==origin)) fail(403,'Invalid origin')
      const url=new URL(req.url,origin)
      const route=url.pathname, get=req.method==='GET'
      if (url.origin!==origin) fail(403,'Invalid address')
      if ((get || req.method==='HEAD') && assets.has(route)) {
        const [file,type]=assets.get(route)
        return send(await readFile(new URL(file,import.meta.url)),type+'; charset=utf-8')
      }
      if (get && route==='/favicon.ico') {res.writeHead(204);return res.end()}
      if (req.headers.authorization!=='Bearer '+token) fail(401,'Reopen asciispace studio')
      last=Date.now()
      if (get && route==='/api/ping') return send({ok:true})
      if (get && route==='/api/state') return send(current=await status())
      if (req.method==='POST') {
        if (route==='/api/state') {
          const changes=await params(req)
          if (Object.hasOwn(changes,'image')) fail(400,'Use the image importer')
          return send(current=await update(changes))
        }
        if (route==='/api/image') {
          const image=await body(req,32*1024*1024)
          return send(current=await update({image}))
        }
      }
      const preview=req.method==='POST' && route==='/api/preview'
      if (!preview && !(get && route==='/api/export')) fail(404,'Unknown request')
      if (busy>=3) fail(429,'Wait for the current frame to finish')
      busy++
      try {
        if (preview) {
          const {scene,time,crop}=await params(req)
          const orbit=current.orbit ?? {at:Number(process.hrtime.bigint())/1e9,utc:Date.now()/1000}
          return send(await render(scene,orbit,800,time,crop),'image/bmp')
        }
        const width=Number(url.searchParams.get('width')??'1920')
        if (width!==1920 && width!==3840) fail(400,'Choose 1920 or 3840')
        const {scene,orbit}=await status()
        const time=Number(url.searchParams.get('time')??0)
        const frame=await render(scene,orbit,width,time,false)
        res.setHeader('content-disposition','attachment; filename="asciispace-'+scene.id+'-'+width+'.png"')
        return send(frame,'image/png')
      } finally {busy--}
    } catch (error) {
      res.statusCode=error.httpCode ?? (error.code==='ENOENT' ? 500 : 400)
      send({error:res.statusCode===500 ? 'Studio files unavailable. Reinstall asciispace.' : error.message})
    }
  })
  server.listen(port,'127.0.0.1')
  await once(server,'listening')
  origin='http://127.0.0.1:'+server.address().port
  // Use the fragment so credentials never appear in HTTP requests or logs.
  const link=origin+'/#'+token
  if (open) {
    const idle=setInterval(()=>{
      if (!busy && Date.now()-last>180000) server.close()
    },30000)
    idle.unref()
    server.on('close',()=>clearInterval(idle))
    const browser=spawn('firefox',[link],{stdio:'ignore',detached:true})
    browser.on('error',()=>console.error('Open in Firefox: '+link))
    browser.on('exit',code=>{if(code) console.error('Open in Firefox: '+link)})
    browser.unref()
  } else console.log(link)
  return server
}
