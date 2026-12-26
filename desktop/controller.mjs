import {execFile, spawn} from 'node:child_process'
import {randomUUID} from 'node:crypto'
import {closeSync, existsSync, fstatSync, mkdirSync, mkdtempSync, openSync, readFileSync, readdirSync,
  readSync, renameSync, rmdirSync, rmSync, statSync, writeFileSync} from 'node:fs'
import {homedir} from 'node:os'
import {dirname, isAbsolute, join} from 'node:path'
import {setTimeout as delay} from 'node:timers/promises'
import {fileURLToPath} from 'node:url'
import {defaults, encode, validate} from './scenes.mjs'

const xdg = (key,fallback)=>isAbsolute(process.env[key] || '') ? process.env[key] : join(homedir(),fallback)
export const dir = join(xdg('XDG_STATE_HOME','.local/state'),'asciispace')
export const binary = fileURLToPath(new URL('../plugin/asciispace',import.meta.url))
const data = join(xdg('XDG_DATA_HOME','.local/share'),'asciispace')
const templates = join(data,'templates')
const autostart = join(xdg('XDG_CONFIG_HOME','.config'),'autostart/asciispace.desktop')
const image = join(dir,'image.gray')
const sceneFile = join(dir,'scene')
const session = join(dir,'session.json')
const processFile = join(dir,'renderer.json')
const readyLog = join(dir,'renderer.log')
const paletteFile = join(data,'palettes.json')
const mkdir = path=>mkdirSync(path,{recursive:true,mode:0o700})
const monotonic = ()=>Number(process.hrtime.bigint())/1e9

function read(path) {
  try { return readFileSync(path,'utf8') }
  catch (error) {
    if (error.code!=='ENOENT') throw error
  }
}
function readJSON(path,fallback) {
  const value = read(path)
  if (value===undefined) return fallback
  try { return JSON.parse(value) }
  catch { throw new Error('Cannot read '+path+'. Check the file before editing.') }
}
function replace(path,value) {
  const tmp = path+'.'+randomUUID()
  try {
    writeFileSync(tmp,value,{flag:'wx',mode:0o600})
    renameSync(tmp,path)
  } finally { rmSync(tmp,{force:true}) }
}

// Linux start ticks disambiguate reused PIDs. Never signal a recorded PID.
// The dedicated scene file is the only control channel for a running renderer.
function startTicks(pid) {
  if (!Number.isSafeInteger(pid) || pid<=0) return
  const stat = read('/proc/'+pid+'/stat')
  const fields = stat?.slice(stat.lastIndexOf(')')+2).split(' ')
  if (fields && fields[0]!=='Z') return fields[19]
}
function alive(record) {
  return !!record?.ticks && record.ticks===startTicks(record.pid)
}

// CLI commands and multiple studios can update the same files concurrently.
// Rename a populated directory into place. A stale owner can be removed by
// its exact name without ever unlinking a competing writer's replacement.
async function exclusive(action) {
  mkdir(dir)
  const lock = join(dir,'controller.lock')
  const candidate = mkdtempSync(join(dir,'writer-'))
  const token = [process.pid,startTicks(process.pid),randomUUID()].join('.')
  writeFileSync(join(candidate,token),'')
  let acquired = false
  try {
    for (let i=0;!acquired;i++) {
      try { renameSync(candidate,lock); acquired=true }
      catch (error) {
        if (!['EEXIST','ENOTEMPTY'].includes(error.code)) throw error
        if (i>=500) throw new Error('Another wallpaper edit is taking too long. Try again.')
        for (const owner of readdirSync(lock)) {
          const [pid,ticks] = owner.split('.')
          if (!alive({pid:Number(pid),ticks})) rmSync(join(lock,owner),{force:true})
        }
        await delay(20)
      }
    }
    return await action()
  } finally {
    const path = acquired ? lock : candidate
    rmSync(join(path,token),{force:true})
    if (!acquired) rmdirSync(candidate)
  }
}

function display() {
  const desktops = (process.env.XDG_CURRENT_DESKTOP || '').toLowerCase().split(':')
  const backend = process.env.ASCIISPACE_BACKEND || desktops.find(x=>x==='gnome' || x==='kde') || 'wayland'
  if (!['gnome','kde','wayland'].includes(backend)) throw new Error('Choose a wayland, gnome or kde backend.')
  const width = Number(process.env.ASCIISPACE_WIDTH || 1920)
  const height = Number(process.env.ASCIISPACE_HEIGHT || 1080)
  if (![width,height].every(x=>Number.isInteger(x) && x>0 && x<=8192)) throw new Error('Invalid wallpaper dimensions')
  return {backend,width,height}
}

async function start({backend,width,height}) {
  if (!existsSync(binary)) throw new Error('Renderer missing. Build asciispace with make or install a release.')
  const args = backend==='wayland' ? [dir] : ['--wallpaper',dir,String(width),String(height)]
  replace(readyLog,'')
  const log = openSync(readyLog,'a')
  let child
  try {
    child = spawn(binary,args,{detached:true,stdio:['ignore',log,log]})
  } finally { closeSync(log) }
  let failure
  child.on('error',error=>{ failure=error })
  child.unref()
  try {
    const record = {backend,width,height,pid:child.pid,ticks:startTicks(child.pid)}
    replace(processFile,JSON.stringify(record))
    for (let i=0;i<200;i++) {
      await delay(25)
      if (failure) throw failure
      if (!alive(record)) break
      if (/^ready$/m.test(read(readyLog))) return
    }
    const hint = backend==='wayland' ? 'Check Wayland layer-shell and viewporter support.' : 'Check XDG_RUNTIME_DIR.'
    throw new Error('Renderer failed to start. '+hint+' See '+readyLog)
  } catch (error) {
    replace(sceneFile,'off')
    if (child.pid && child.exitCode===null && child.signalCode===null) child.kill()
    rmSync(processFile,{force:true})
    throw error
  }
}
async function stop() {
  replace(sceneFile,'off')
  const record = readJSON(processFile)
  for (let i=0;alive(record);i++) {
    if (i===100) throw new Error('Waiting for the previous renderer to stop.')
    await delay(20)
  }
  if (record && record.backend!=='wayland' && process.env.XDG_RUNTIME_DIR &&
      existsSync(join(process.env.XDG_RUNTIME_DIR,'asciispace','frame.bmp'))) {
    await new Promise((resolve,reject)=>execFile(binary,['--clear-wallpaper'],{timeout:2000},
      error=>error ? reject(new Error('Could not clear the last wallpaper frame.')) : resolve()))
  }
  rmSync(processFile,{force:true})
}

function orbitFor(scene,previous) {
  if (!(scene.orbitSpeed>1)) return
  const at = monotonic()
  if (previous?.at<=at && Number.isFinite(previous.utc) && Number.isFinite(previous.rate)) {
    if (previous.rate===scene.orbitSpeed) return previous
    return {rate:scene.orbitSpeed,at,utc:previous.utc+(at-previous.at)*previous.rate}
  }
  return {rate:scene.orbitSpeed,at,utc:Date.now()/1000}
}

const managed = 'X-Asciispace-Managed=true'
function quote(arg) {
  if (!isAbsolute(arg) || /[\r\n]/.test(arg)) throw new Error('Invalid autostart path')
  // Desktop Entry escaping is decoded once for strings and once for Exec.
  return '"'+arg.replace(/["$`\\]/g,'\\$&').replaceAll('\\','\\\\').replaceAll('%','%%')+'"'
}
function setAutostart(enabled) {
  const text = read(autostart)
  if (text!==undefined && !text.split('\n').includes(managed)) throw new Error('Keep your custom '+autostart+' or move it first.')
  if (!enabled) return rmSync(autostart,{force:true})
  const launcher = process.env.ASCIISPACE_LAUNCHER
  const command = launcher ? quote(launcher) : quote(process.execPath)+' '+quote(fileURLToPath(new URL('cli.mjs',import.meta.url)))
  mkdir(dirname(autostart))
  replace(autostart,['[Desktop Entry]','Type=Application','Name=asciispace','Exec='+command+' on',managed,''].join('\n'))
}

function nameFor(name) {
  if (typeof name!=='string' || name.trim()!==name || !name || [...name].length>40 || /[\x00-\x1f\x7f]/.test(name))
    throw new Error('Use 1 to 40 characters without leading or trailing spaces.')
  return name
}
const templateFile = name=>join(templates,Buffer.from(nameFor(name)).toString('base64url')+'.json')
function checkedPalettes(list) {
  if (!Array.isArray(list) || list.length>100) throw new Error('Keep up to 100 palettes.')
  return list.map(p=>{
    const item = {name:nameFor(p?.name)}
    for (const key of ['bg','ink','glow','accent','starColor','moonColor']) {
      if ((key==='starColor' || key==='moonColor') && p[key]===undefined) continue
      if (typeof p[key]!=='string' || !/^#[0-9a-f]{6}$/i.test(p[key])) throw new Error('Invalid palette color')
      item[key] = p[key]
    }
    return item
  })
}
// Keep image.gray and the template's gray field compatible with old P5 files.
// P6 stores the original RGB samples even while a palette is in use.
const maxPicture = 1280*720*3+32
const maxEncoded = 4*Math.ceil(maxPicture/3)
function pictureType(bytes,length=bytes.length) {
  const header = /^(P[56])\n(\d{1,4}) (\d{1,4})\n255\n/.exec(bytes.toString('latin1',0,32))
  if (!header || +header[2]<1 || +header[3]<1 || +header[2]>1280 || +header[3]>720) return
  const channels = header[1]==='P6' ? 3 : 1
  if (header[0].length+header[2]*header[3]*channels===length) return header[1]
}
function checkedPicture(bytes) {
  if (!pictureType(bytes)) throw new Error('Invalid stored picture')
  return bytes
}
function storedPictureType() {
  // The studio polls status. Read only the header, never the whole image.
  let fd
  try {
    fd = openSync(image,'r')
    const header = Buffer.alloc(32)
    readSync(fd,header)
    return pictureType(header,fstatSync(fd).size)
  } catch (error) {
    if (error.code!=='ENOENT') throw error
  } finally { if (fd!==undefined) closeSync(fd) }
}

// Feed just the selected image through pipes. No format probing of arbitrary
// playlists or filenames, and no new permissions for local or network files.
async function convert(bytes) {
  if (!Buffer.isBuffer(bytes) || bytes.length>32*1024*1024) throw new Error('Choose a picture up to 32 MiB.')
  const prefix = bytes.subarray(0,12).toString('hex')
  const codec = prefix.startsWith('89504e470d0a1a0a') ? 'png' : prefix.startsWith('ffd8ff') ? 'mjpeg' :
    /^52494646.{8}57454250$/.test(prefix) ? 'webp' : null
  if (!codec) throw new Error('Choose a PNG, JPEG or WebP picture.')
  const args = ['-v','error','-nostdin','-protocol_whitelist','pipe','-threads','1','-f','image2pipe',
    '-c:v',codec,'-i','pipe:0','-frames:v','1','-vf','scale=1280:720:force_original_aspect_ratio=decrease:flags=lanczos,format=rgb24',
    '-c:v','ppm','-f','image2pipe','pipe:1']
  const result = await new Promise((resolve,reject)=>{
    const child = execFile('ffmpeg',args,{encoding:'buffer',timeout:15000,maxBuffer:maxPicture},(error,stdout)=>{
      if (error) reject(new Error(error.code==='ENOENT' ? 'Install FFmpeg to import pictures.' : 'Cannot decode this picture.'))
      else resolve(stdout)
    })
    child.stdin.on('error',error=>{ if (error.code!=='EPIPE') reject(error) })
    child.stdin.end(bytes)
  })
  return checkedPicture(result)
}

export async function status() {
  mkdir(dir)
  mkdir(templates)
  const saved = readJSON(session,{scene:defaults('moth')})
  const scene = validate(saved.scene)
  const format = storedPictureType()
  if (scene.id==='image' && format!=='P6') scene.sourceColors=false
  const record = readJSON(processFile)
  const enabled = alive(record)
  const {backend,width,height} = enabled ? record : display()
  const names = readdirSync(templates).filter(f=>/^[\w-]+\.json$/.test(f))
    .map(f=>Buffer.from(f.slice(0,-5),'base64url').toString('utf8')).sort((a,b)=>a.localeCompare(b))
  return {scene,enabled,backend,width,height,autostart:read(autostart)?.split('\n').includes(managed)??false,
    templates:names,palettes:checkedPalettes(readJSON(paletteFile,[])),hasImage:!!format,hasSourceColors:format==='P6',
    orbit:orbitFor(scene,saved.orbit)}
}

export async function update(edit) {
  if (!edit || typeof edit!=='object' || Array.isArray(edit)) throw new Error('Expected an edit object')
  for (const key of Object.keys(edit)) {
    if (!['scene','enabled','autostart','image','save','load','remove','palettes'].includes(key)) throw new Error('Unknown edit: '+key)
    if (['enabled','autostart'].includes(key) && typeof edit[key]!=='boolean') throw new Error(key+' must be true or false')
  }
  if (['save','load','remove','image'].filter(k=>edit[k]!==undefined).length>1) throw new Error('Use one library action at a time')
  const colors = edit.palettes!==undefined ? checkedPalettes(edit.palettes) : undefined
  let picture = edit.image!==undefined ? await convert(edit.image) : null
  return exclusive(async()=>{
    const old = await status()
    const enabled = edit.enabled??old.enabled
    let scene = edit.scene===undefined ? old.scene : validate(edit.scene)
    if (picture) scene = {...defaults('image'),sourceColors:true}
    if (edit.load!==undefined) {
      const path = templateFile(edit.load)
      if (statSync(path,{throwIfNoEntry:false})?.size>maxEncoded+128*1024) throw new Error('Template too large')
      const entry = readJSON(path)
      if (!entry) throw new Error('Template not found')
      scene = validate(entry.scene)
      if (scene.id==='image') {
        if (typeof entry.gray!=='string' || entry.gray.length>maxEncoded) throw new Error('Invalid stored picture')
        picture = checkedPicture(Buffer.from(entry.gray,'base64'))
      }
    }
    if (scene.id==='image' && !picture && !old.hasImage && (enabled || edit.scene!==undefined || edit.save!==undefined))
      throw new Error('Import a picture first.')
    if (scene.sourceColors && !(picture ? pictureType(picture)==='P6' : old.hasSourceColors))
      throw new Error('Choose the original image again to use its colors.')
    const orbit = orbitFor(scene,edit.load===undefined ? old.orbit : null)
    const line = encode(scene,orbit)
    const save = edit.save!==undefined ? templateFile(edit.save) : null
    const remove = edit.remove!==undefined ? templateFile(edit.remove) : null
    if (save && old.templates.length>=100 && !existsSync(save)) throw new Error('Keep up to 100 templates.')
    if (remove && !existsSync(remove)) throw new Error('Template not found')
    const gray = save && scene.id==='image' ? checkedPicture(readFileSync(image)).toString('base64') : undefined
    if (edit.autostart!==undefined) setAutostart(edit.autostart)
    if (edit.enabled===false) await stop()
    if (save) replace(save,JSON.stringify({scene,gray}))
    if (remove) rmSync(remove)
    if (colors) replace(paletteFile,JSON.stringify(colors))
    if (picture) replace(image,picture)
    if (edit.scene!==undefined || edit.load!==undefined || picture || (enabled && !old.enabled)) {
      replace(session,JSON.stringify({scene,orbit}))
      if (enabled) replace(sceneFile,line+'\n')
    }
    if (enabled && !old.enabled) await start(old)
    return status()
  })
}
