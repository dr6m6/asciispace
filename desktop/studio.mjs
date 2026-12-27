import {execFile} from 'node:child_process'
import {constants} from 'node:fs'
import {open} from 'node:fs/promises'
import {isAbsolute} from 'node:path'
import {promisify} from 'node:util'
import {binary, dir, status, update} from './controller.mjs'
import {coats, defaults, encode, orbitSpeeds, palettes, scenes} from './scenes.mjs'
import {png} from '../png.mjs'

const run = promisify(execFile)
const fields = {
  init:[],state:[],update:['edit'],import:['path'],
  preview:['scene','time','crop','utc','gust'],export:['scene','time','width','utc','gust'],
}
let current

async function picture(path) {
  if (typeof path!=='string' || !isAbsolute(path)) throw new Error('Choose an absolute picture path.')
  const file = await open(path,constants.O_RDONLY|constants.O_NONBLOCK)
  try {
    const stat = await file.stat()
    if (!stat.isFile() || !stat.size || stat.size>32*1024*1024) throw new Error('Choose a picture up to 32 MiB.')
    return await file.readFile()
  } finally { await file.close() }
}

// Match orbit_time() in engine/render.h, including the cached backdrop ticks
// used when only the stars or seasonal overlay move between orbital frames.
function orbitTime(scene,orbit) {
  const {orbitSpeed,shimmer,snow,stars,starTwinkle,starDrift} = {...defaults('jupiter'),...scene}
  if (orbitSpeed===1) return Math.floor(Date.now()/1000)
  // During a pending slider edit the old clock still owns all elapsed time.
  // The controller starts the new rate at the current pose when it saves.
  const rate = orbit.rate ?? orbitSpeed
  let elapsed = Math.max(0,Number(process.hrtime.bigint())/1e9-orbit.at)
  if (!shimmer && (snow || (stars && (starTwinkle || starDrift)))) {
    const fps = Math.min(30,1+Math.floor(rate/20))
    elapsed = Math.floor(elapsed*fps)/fps
  }
  return Math.floor(orbit.utc+elapsed*rate)
}

// Qt keeps both clocks for pausing and exporting the displayed Jupiter pose.
async function render({op,scene,time,crop=false,width=800,utc,gust}) {
  if (op==='export' && width!==1920 && width!==3840) throw new Error('Choose 1920 or 3840.')
  if (typeof crop!=='boolean' || !Number.isFinite(time) || time<0 || time>1e8)
    throw new Error('Invalid crop or frame time.')
  current ??= await status()
  const orbit = current.orbit ?? {at:Number(process.hrtime.bigint())/1e9,utc:Date.now()/1000}
  let settings = encode(scene,orbit)
  if (gust!==undefined) {
    if (!Object.hasOwn(defaults(scene.id),'wind') || !Number.isFinite(gust) || gust<0 || gust>2e8)
      throw new Error('Invalid gust time.')
    settings+=' '+gust.toFixed(9)
  }
  const args = ['--frame',dir,settings,String(width),crop?'1':'0',String(time)]
  if (scene.id==='jupiter' && utc===undefined) utc = orbitTime(scene,orbit)
  if (utc!==undefined) {
    if (scene.id!=='jupiter' || !Number.isInteger(utc) || utc<0 || utc>253402300799)
      throw new Error('Invalid Jupiter timestamp.')
    args.push(String(utc))
  }
  const length = width*width*9/16*4+54
  let bmp
  try {
    const result = await run(binary,args,{encoding:'buffer',maxBuffer:length,timeout:8000})
    bmp=result.stdout
  } catch {
    throw new Error('Could not render this frame. Check the renderer and imported picture.')
  }
  if (bmp.length!==length || bmp.toString('ascii',0,2)!=='BM') throw new Error('Incomplete frame.')
  if (op==='preview') return {pixels:bmp,utc}
  const rgb = Buffer.allocUnsafe((length-54)/4*3)
  for (let from=54,to=0;from<length;from+=4) {
    rgb[to++]=bmp[from+2]
    rgb[to++]=bmp[from+1]
    rgb[to++]=bmp[from]
  }
  return {pixels:png(rgb,width)}
}

async function request(data) {
  const op = data?.op
  if (typeof op!=='string' || !Object.hasOwn(fields,op) ||
      Object.keys(data).some(key=>key!=='op' && !fields[op].includes(key))) throw new Error('Unknown studio request.')
  if (op==='preview' || op==='export') return render(data)
  if (op==='update') {
    if (data.edit && Object.hasOwn(data.edit,'image')) throw new Error('Use the image importer.')
    current = await update(data.edit)
  } else if (op==='import') {
    current = await update({image:await picture(data.path)})
  } else {
    current = await status()
  }
  return op==='init' ? {state:current,scenes,palettes,coats,orbitSpeeds} : {state:current}
}

const write = bytes=>new Promise((resolve,reject)=>{
  process.stdout.write(bytes,error=>error ? reject(error) : resolve())
})
async function reply({pixels,...info}) {
  const json = Buffer.from(JSON.stringify(info))
  const header = Buffer.allocUnsafe(8)
  header.writeUInt32BE(json.length)
  header.writeUInt32BE(pixels?.length ?? 0,4)
  await write(Buffer.concat([header,json]))
  if (pixels) await write(pixels)
}

// One request in flight. Backpressure from Qt pauses input and rendering.
// Discard an oversized line through its newline, keeping the stream aligned.
async function bridge() {
  const utf8 = new TextDecoder('utf-8',{fatal:true})
  const line = Buffer.allocUnsafe(128*1024)
  let length = 0
  for await (const chunk of process.stdin) {
    for (let start=0;start<chunk.length;) {
      const newline = chunk.indexOf(10,start)
      const end = newline<0 ? chunk.length : newline
      if (length+end-start<=line.length) chunk.copy(line,length,start,end)
      length += end-start
      if (newline<0) break
      let result
      try {
        if (length>line.length) throw new Error('Studio request too large.')
        result = await request(JSON.parse(utf8.decode(line.subarray(0,length))))
      } catch (error) {
        result = {error:error.message}
      }
      await reply(result)
      length = 0
      start = end+1
    }
  }
}

process.stdout.on('error',()=>process.stdin.destroy())
try { await bridge() }
catch (error) {
  if (!['EPIPE','ECONNRESET','ERR_STREAM_PREMATURE_CLOSE','ERR_STREAM_DESTROYED'].includes(error.code)) {
    console.error('asciispace studio: '+error.message)
    process.exitCode = 1
  }
}
