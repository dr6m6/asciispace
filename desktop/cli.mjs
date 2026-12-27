#!/usr/bin/env node
import {spawn} from 'node:child_process'
import {once} from 'node:events'
import {existsSync, readFileSync, statSync} from 'node:fs'
import {fileURLToPath} from 'node:url'
import {status, update} from './controller.mjs'
import {defaults, scenes} from './scenes.mjs'

const help = `asciispace — live ASCII wallpapers

  asciispace [studio]                              Open the native studio
  asciispace list                                  List the built-in scenes
  asciispace on [SCENE]                            Start or resume the wallpaper
  asciispace off | toggle                          Stop or toggle the wallpaper
  asciispace status [--json]                       Show the current state
  asciispace set SCENE [KEY=VALUE ...]             Choose a scene and turn it on
  asciispace import FILE                           Use a PNG, JPEG or WebP picture
  asciispace save NAME                             Save or replace a template
  asciispace load NAME                             Restore a template
  asciispace remove NAME                           Remove a template
  asciispace autostart on|off                      Configure XDG autostart

Examples
  asciispace set moth size=94 motionSpeed=70 glowLevel=135
  asciispace set koi fps=24 ink='#9efff4'
  asciispace set cat interact=true tracks=true
  asciispace set willow wind=70 fireflies=160 interact=false
  asciispace set image sourceColors=true
  asciispace status --json`

function usage() {
  throw new Error('Invalid arguments. Run asciispace --help for usage.')
}

async function studio() {
  const local = path=>fileURLToPath(new URL(path,import.meta.url))
  const executable = [local('asciispace-studio'),local('../build/asciispace-studio')].find(existsSync)
  if (!executable) throw new Error('Studio missing. Run make studio or install a release.')
  const child = spawn(executable,[process.execPath,local('studio.mjs')],{stdio:['ignore','inherit','inherit']})
  const stop = ()=>child.kill()
  process.once('SIGTERM',stop)
  process.once('SIGINT',stop)
  const [code,signal] = await once(child,'exit')
  if (signal) throw new Error('Studio stopped ('+signal+')')
  process.exitCode = code
}

function configure(scene,args) {
  for (const arg of args) {
    const [key,value,...extra] = arg.split('=')
    if (!value || extra.length || key==='id' || !Object.hasOwn(scene,key)) usage()
    if (scene.id==='image' && (key==='ink' || key==='glow')) scene.sourceColors=false
    scene[key] = value==='true' ? true : value==='false' ? false : /^-?\d+$/.test(value) ? Number(value) : value
  }
  return scene
}

async function run(command='studio',...args) {
  if (['--help','-h','help'].includes(command)) return console.log(help)
  if (command==='studio' && !args.length) return studio()
  const [first] = args
  const n = args.length
  if (command==='list' && !n) {
    for (const entry of scenes) if (entry.id!=='image') console.log(entry.id)
    return
  }
  let state
  if (command==='status' && (!n || (n===1 && first==='--json'))) {
    state = await status()
    if (first) return console.log(JSON.stringify(state,null,2))
  } else if (command==='on' && n<=1) {
    state = await update({enabled:true,scene:first===undefined ? undefined : defaults(first)})
  } else if (command==='off' && !n) {
    state = await update({enabled:false})
  } else if (command==='toggle' && !n) {
    state = await update({enabled:!(await status()).enabled})
  } else if (command==='set' && n) {
    const {scene} = await status()
    state = await update({enabled:true,scene:configure(scene.id===first ? scene : defaults(first),args.slice(1))})
  } else if (command==='import' && n===1) {
    const file = statSync(first)
    if (!file.isFile() || file.size>32*1024*1024) throw new Error('Choose a picture up to 32 MiB.')
    state = await update({image:readFileSync(first),enabled:true})
  } else if (['save','load','remove'].includes(command) && n===1) {
    state = await update({[command]:first})
  } else if (command==='autostart' && n===1 && ['on','off'].includes(first)) {
    state = await update({autostart:first==='on'})
  } else usage()
  console.log([state.enabled ? 'on' : 'off',state.scene.id,state.backend,
    'autostart '+(state.autostart ? 'on' : 'off')].join(' · '))
}

try { await run(...process.argv.slice(2)) }
catch (error) {
  console.error('asciispace: '+error.message)
  process.exitCode = 1
}
