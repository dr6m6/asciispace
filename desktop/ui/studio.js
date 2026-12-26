import { scenes, defaults, palettes, coats, orbitSpeeds } from '/scenes.mjs'

if (location.hash) {
  sessionStorage.setItem('asciispace', location.hash.slice(1))
  history.replaceState(null, '', location.pathname)
}
const token = sessionStorage.getItem('asciispace')

const $ = id => document.getElementById(id)
const node = (tag, text, cls) => {
  const element = document.createElement(tag)
  if (text) element.textContent = text
  if (cls) element.className = cls
  return element
}
function button(text, action, selected) {
  const b = node('button', text)
  b.type = 'button'
  if (selected !== undefined) b.setAttribute('aria-pressed', selected)
  b.onclick = action
  return b
}
function input(type, label, value) {
  const el = node('input')
  el.type = type
  el.setAttribute('aria-label', label)
  if (value !== undefined) el.value = value
  return el
}

let state, scene, group, tab = 'Image'
let expired = false
const model = () => scenes.find(item => item.id === scene.id)
const busy = value => {
  for (const element of document.querySelectorAll('header,main,dialog')) element.inert = value
}
busy(true)
const notice = $('notice')
function message(text, retry) {
  if ($('library').open && !expired) {
    $('template-error').textContent = text
    $('template-error').hidden = false
    return
  }
  notice.firstElementChild.textContent = text
  notice.lastElementChild.textContent = retry ? 'Retry' : 'Dismiss'
  notice.lastElementChild.onclick = () => {
    notice.hidden = true
    retry?.()
  }
  notice.hidden = false
}

async function request(path, data, binary = false) {
  const file = data instanceof File
  const options = data === undefined ? {} : {
    method: 'POST',
    headers: {'Content-Type': file ? data.type || 'application/octet-stream' : 'application/json'},
    body: file ? data : JSON.stringify(data)
  }
  options.headers = {...options.headers, Authorization:'Bearer ' + token}
  const response = await fetch('/api/' + path, {...options, cache:'no-store'})
  if (response.status === 401) {
    expired = true
    $('library').close()
    busy(true)
    throw new Error('Session expired. Run asciispace studio to open a new session.')
  }
  if (!response.ok) {
    const body = await response.json().catch(() => ({}))
    throw new Error(body.error || 'Request failed (' + response.status + ').')
  }
  if (binary) return response.blob()
  if (path !== 'ping') return response.json()
}

// Coalesce slider writes, but serialize every state mutation, including image
// replacement and template operations. Never render an old save over a draft.
let dirty = false, writing, editTimer, working = false, revision = 0
function edit(changes) {
  Object.assign(scene, changes)
  revision++
  dirty = true
  clearTimeout(editTimer)
  editTimer = setTimeout(saveDraft, 130)
  preview()
}
async function saveDraft() {
  clearTimeout(editTimer)
  if (writing) return writing
  writing = (async () => {
    while (dirty) {
      const current = revision
      state = await request('state', {scene})
      if (current === revision) dirty = false
    }
    return true
  })().catch(error => {
    message('Could not save your changes. ' + error.message, expired ? null : saveDraft)
    return false
  }).finally(() => { writing = null })
  return writing
}

async function commit(data, success) {
  if (working || expired) return
  working = true
  revision++
  const focus = document.activeElement
  busy(true)
  try {
    if (!await saveDraft()) return
    const next = await request(data instanceof File ? 'image' : 'state', data)
    sync(next)
    success?.()
  } catch (error) {
    message(error.message)
    syncSwitches()
  } finally {
    working = false
    if (!expired) {
      busy(false)
      if (focus?.isConnected) focus.focus({preventScroll:true})
    }
  }
}

let reading = false
async function refresh() {
  if (reading || working || dirty || expired) return
  reading = true
  const current = revision
  try {
    const next = await request('state')
    if (current !== revision || working) return
    sync(next)
    busy(false)
  } catch (error) {
    message(error.message, expired ? null : refresh)
  } finally {
    reading = false
  }
}
function sync(next) {
  const changed = !state || JSON.stringify(scene) !== JSON.stringify(next.scene)
  const paletteChanged = !state || JSON.stringify(state.palettes) !== JSON.stringify(next.palettes)
  const libraryChanged = !state || JSON.stringify(state.templates) !== JSON.stringify(next.templates)
  const newImage = !state || state.hasImage !== next.hasImage
  state = next
  syncSwitches()
  if (changed) {
    scene = {...state.scene}
    showScene()
  } else {
    if (paletteChanged && tab === 'Palettes') settings()
    if (newImage) collections()
    preview()
  }
  if (libraryChanged && $('library').open) templates()
}
function syncSwitches() {
  $('autostart').checked = state.autostart
  $('enabled').checked = state.enabled
  const hint = {
    gnome:'In GNOME Extensions, turn on Asciispace to display the wallpaper.',
    kde:'In Desktop and Wallpaper, choose Asciispace as the wallpaper type.'
  }[state.backend]
  $('backend').textContent = hint || ''
  $('backend').hidden = !hint
}
for (const key of ['autostart','enabled']) {
  $(key).onchange = () => commit({[key]:$(key).checked})
}

// Keep drawing the previous bitmap while another frame is in flight.
const context = $('frame').getContext('2d', {alpha:false})
let paused = matchMedia('(prefers-reduced-motion: reduce)').matches
let crop = false, frameTimer, rendering = false, requested = false
let elapsed = 0, shownTime = 0, last = performance.now()
function preview() {
  requested = true
  clearTimeout(frameTimer)
  if (!rendering) frameTimer = setTimeout(frame, 0)
}
async function frame() {
  if (expired || document.hidden || !scene || rendering) return
  if (paused && !requested) return
  const now = performance.now()
  if (!paused) elapsed += (now - last) / 1000
  last = now
  requested = false
  rendering = true
  let interval = 110
  try {
    const blob = await request('preview', {scene,crop,time:elapsed}, true)
    const bitmap = await createImageBitmap(blob)
    context.drawImage(bitmap, 0, 0, context.canvas.width, context.canvas.height)
    shownTime = elapsed
    bitmap.close()
    $('preview-error').hidden = true
  } catch (error) {
    $('preview-error').textContent = error.message
    $('preview-error').hidden = false
    interval = 2000
    if (expired) message(error.message)
  } finally {
    rendering = false
    if (!document.hidden && !expired && (requested || !paused)) {
      frameTimer = setTimeout(frame, Math.max(0, interval - (performance.now() - now)))
    }
  }
}
function pause(value) {
  paused = value
  last = performance.now()
  $('pause-icon').setAttribute('d', paused ? 'M6 4l13 8-13 8z' : 'M8 5v14m8-14v14')
  $('pause').title = paused ? 'Play preview' : 'Pause preview'
  $('pause').setAttribute('aria-label', $('pause').title)
  preview()
}
$('pause').onclick = () => pause(!paused)
pause(paused)
for (const key of ['fit','crop']) {
  $(key).onclick = () => {
    crop = key === 'crop'
    $('frame').classList.toggle('crop', crop)
    $('fit').setAttribute('aria-pressed', !crop)
    $('crop').setAttribute('aria-pressed', crop)
    preview()
  }
}
$('expand').hidden = !document.fullscreenEnabled
$('expand').onclick = () => $('frame').requestFullscreen().catch(error => message(error.message))

// Only the explicitly selected image leaves Firefox, sent to this local server.
$('import').onclick = () => $('file').click()
$('file').onchange = async () => {
  const file = $('file').files[0]
  if (!file) return
  $('file').value = ''
  if (file.size > 32 * 1024 * 1024) return message('Choose a PNG, JPEG or WebP under 32 MiB.')
  $('import').lastElementChild.textContent = 'Importing…'
  await commit(file, () => {
    tab = 'Framing'
    tools()
  })
  $('import').lastElementChild.textContent = 'Choose image'
}
$('download').onclick = async () => {
  const time = shownTime
  $('download').disabled = true
  try {
    if (!await saveDraft()) return
    const link = node('a')
    link.download = 'asciispace-' + scene.id + '-' + $('resolution').value + '.png'
    const blob = await request('export?width=' + $('resolution').value + '&time=' + time, undefined, true)
    link.href = URL.createObjectURL(blob)
    link.click()
    setTimeout(() => URL.revokeObjectURL(link.href), 10000)
  } catch (error) {
    message(error.message)
  } finally {
    $('download').disabled = false
  }
}

function tabList(id, panel, items, selected, action) {
  const controls = items.map(name => {
    const b = button(name, () => {
      for (const control of controls) {
        control.setAttribute('aria-selected', control === b)
        control.tabIndex = control === b ? 0 : -1
      }
      $(panel).setAttribute('aria-labelledby', b.id)
      action(name)
    })
    b.id = id + '-' + name
    b.setAttribute('role','tab')
    b.setAttribute('aria-controls',panel)
    b.setAttribute('aria-selected',name === selected)
    b.tabIndex = name === selected ? 0 : -1
    return b
  })
  $(id).replaceChildren(...controls)
  $(panel).setAttribute('aria-labelledby', id + '-' + selected)
  $(id).onkeydown = event => {
    const i = controls.indexOf(event.target)
    const n = controls.length
    const next = {Home:0,End:n-1,ArrowRight:(i+1)%n,ArrowLeft:(i+n-1)%n}[event.key]
    if (next === undefined) return
    event.preventDefault()
    controls[next].focus()
    controls[next].click()
  }
}

const memory = new Map()
function showScene() {
  group = model().group
  $('title').textContent = model().name
  $('frame').setAttribute('aria-label', model().name + ' preview')
  collections()
  tools()
  preview()
}
function collections() {
  const items = [...new Set(scenes.map(s => s.group))].filter(name => name !== 'Image' || state.hasImage)
  tabList('collections', 'scenes', items, group, name => {
    group = name
    sceneButtons()
  })
  sceneButtons()
}
function sceneButtons() {
  const container = $('scenes')
  container.classList.toggle('classics', group === 'Classics')
  container.replaceChildren(...scenes.filter(s => s.group === group).map(s => {
    const b = button(s.name, () => {
      if (s.id === scene.id) return
      memory.set(scene.id, scene)
      scene = memory.get(s.id) || defaults(s.id)
      tab = group === 'Image' ? 'Framing' : group === 'Classics' ? 'Image' : 'Scene'
      edit({})
      showScene()
      container.querySelector('[aria-pressed=true]').focus({preventScroll:true})
    }, s.id === scene.id)
    return b
  }))
}
function tools() {
  const tabs = ['Image','Motion','Seasons','Palettes']
  if (model().group !== 'Classics') tabs.splice(2, 0, scene.id === 'image' ? 'Framing' : 'Scene')
  if (!tabs.includes(tab)) tab = 'Image'
  tabList('tabs','settings',tabs,tab,value => {
    tab = value
    settings()
  })
  settings()
}

// Native inputs expose keyboard editing, platform color selection and exact
// numeric entry. A slider never replaces its own DOM during a drag.
function slider(label, key, min, max, suffix = '%') {
  const row = node('div', null, 'slider')
  const range = input('range', label)
  const number = input('number', label + ' value')
  const title = node('label',label)
  title.htmlFor = range.id = key
  for (const el of [number,range]) {
    el.min = min
    el.max = max
    el.step = 1
    el.value = scene[key]
  }
  range.oninput = () => {
    number.value = range.value
    edit({[key]:range.valueAsNumber})
  }
  number.oninput = () => {
    if (!number.value || !number.validity.valid) return
    range.value = number.value
    edit({[key]:number.valueAsNumber})
  }
  number.onchange = () => { number.value = scene[key] }
  const value = node('div', null, 'value')
  value.append(number,node('span',suffix))
  row.append(title, range, value)
  return row
}
function toggle(label, key, change) {
  const control = input('checkbox', label)
  control.setAttribute('role','switch')
  control.checked = scene[key]
  control.id = key
  control.onchange = () => {
    edit({[key]:control.checked})
    change?.(control.checked)
  }
  const row = node('label', label)
  row.append(control)
  return row
}
function color(label, key) {
  const picker = input('color', label, scene[key])
  const hex = input('text', label + ' hex value',scene[key])
  hex.maxLength = 7
  hex.pattern = '#?[a-fA-F0-9]{6}'
  hex.required = true
  hex.spellcheck = false
  picker.oninput = () => {
    hex.value = picker.value
    edit({[key]:picker.value.toUpperCase()})
  }
  hex.oninput = () => {
    if (!hex.validity.valid) return
    picker.value = '#' + hex.value.replace('#','')
    edit({[key]:picker.value.toUpperCase()})
  }
  hex.onchange = () => { hex.value = scene[key] }
  const row = node('div',null,'color')
  const title = node('label',label)
  title.htmlFor = picker.id = key
  row.append(picker, title, hex)
  return row
}
function choices(title, values, active, action) {
  const row = node('div',null,'choices')
  row.setAttribute('role','group')
  row.setAttribute('aria-label',title)
  values.forEach((value,i) => {
    row.append(button(value, event => {
      for (const b of row.children) b.setAttribute('aria-pressed', b === event.currentTarget)
      action(i)
    }, i === active))
  })
  const block = node('div',null,'group')
  block.append(node('span',title),row)
  return block
}
function select(title,key,values) {
  return choices(title,values,scene[key]-1,i => edit({[key]:i+1}))
}

const colors = ['ink','glow','bg','accent','starColor','moonColor']
function paletteOf(source) {
  return Object.fromEntries(colors.filter(key => key in source).map(key => [key,source[key]]))
}
function settings() {
  const panel = $('settings')
  panel.replaceChildren()
  const {group,controls} = model()
  const animal = group === 'Animals', jupiter = scene.id === 'jupiter', picture = scene.id === 'image'
  const add = (...items) => panel.append(...items)
  const control = c => slider(c.label,c.key,c.min,c.max,['motes','shoal','plankton','planets'].includes(c.key) ? '' : '%')
  const refreshAfter = key => { settings(); $(key)?.focus({preventScroll:true}) }
  if (tab === 'Image') {
    add(color(animal ? 'Markings' : 'Text','ink'), color(animal ? 'Fur' : 'Glow','glow'), color('Background','bg'), node('hr'))
    add(slider('Glow level','glowLevel',0,200), slider('Scale','size',25,200))
    if (picture) add(toggle('Invert image','invert'))
    add(select('Detail','detail',['Coarse','Classic','Fine','Ultra']))
    add(button('Original colors', () => {
      edit(paletteOf(defaults(scene.id)))
      settings()
    }))
  } else if (tab === 'Motion') {
    if (jupiter) {
      const row = node('label','Orbit speed')
      const rate = node('select')
      for (const n of orbitSpeeds) rate.add(new Option(n+'×', n))
      rate.value = scene.orbitSpeed
      rate.onchange = () => edit({orbitSpeed:Number(rate.value)})
      row.append(rate)
      add(row, node('p','Choose 1× to follow the system clock.'))
    } else if (!picture) {
      add(toggle(animal ? 'Run' : group === 'Ocean' ? 'Swim' : 'Animate scene','motion'))
    }
    if (group === 'Space' && !jupiter) add(control(controls.at(-1)))
    add(toggle('Shimmer','shimmer'))
    if (scene.stars) add(toggle('Star twinkle','starTwinkle'), toggle('Star drift','starDrift'))
    add(slider(jupiter ? 'FX speed' : 'Speed','motionSpeed',1,200), node('hr'), slider('FPS limit','fps',5,120,''))
    add(node('p','The FPS limit applies to the wallpaper. The preview runs at up to 9 fps.'))
  } else if (tab === 'Scene') {
    if (animal) {
      const options = scene.id === 'hamster' ? coats : [{...defaults(scene.id),name:'Original'},...coats.slice(1)]
      const selected = options.findIndex(item => ['ink','glow','accent'].every(key => item[key] === scene[key]))
      add(choices('Coat', options.map(o=>o.name), selected, i => {
        const {ink,glow,accent} = options[i]
        edit({ink,glow,accent})
        refreshAfter('accent')
      }))
      add(color('Paws and ears','accent'),node('hr'),toggle('Paw prints','tracks'))
      if (state.backend === 'wayland') {
        add(toggle('Mouse interaction','interact'),node('p','Hold the right mouse button on the desktop to lead your pet. Hold the left button and stroke its back to pet it.'))
      } else add(node('p','Mouse interaction is available with direct Wayland output.'))
    } else {
      if (jupiter) {
        add(toggle('Moons and shadows','moons',() => refreshAfter('moons')))
        if (scene.moons) add(color('Moon color','moonColor'))
      } else {
        add(...controls.slice(0,3).map(control),color('Accent','accent'))
      }
      add(node('hr'))
      if (group === 'Space') {
        add(toggle('Stars','stars',() => refreshAfter('stars')))
        if (scene.stars) add(slider('Amount','starCount',1,600,''), color('Star color','starColor'))
      } else {
        add(...controls.slice(3).map(control),color(scene.id === 'koi' ? 'Mote color' : 'Water life','starColor'))
      }
    }
  } else if (tab === 'Framing') {
    add(choices('Frame',['Fit','Crop','Stretch'], scene.framing-1, i => {
      edit({framing:i+1,size:100})
      refreshAfter('size')
    }))
    add(slider('Scale','size',25,200), node('hr'), slider('Horizontal','alignX',0,100), slider('Vertical','alignY',0,100))
    add(button('Center image', () => { edit({alignX:50,alignY:50}); refreshAfter('alignX') }))
    add(node('p','An axis moves when the picture and screen sizes differ.'))
  } else if (tab === 'Seasons') {
    const types = ['Snow','Petals','Seeds','Leaves']
    const keys = ['snowColor','petalColor','seedColor','leafColor']
    add(choices('Particles', types, scene.season-1, i => {
      edit({season:i+1, snow:scene.snow || 44})
      refreshAfter('snow')
    }))
    add(slider('Amount','snow',0,240,''), slider('Fall speed','speed',1,200))
    add(color(types[scene.season-1] + ' color',keys[scene.season-1]))
    add(node('p','Set the amount to zero to turn particles off.'))
  } else {
    palettePanel(panel)
  }
}

function listed(text, use, remove) {
  const row = node('div',null,'row')
  const apply = button(text,use)
  row.append(apply)
  if (remove) {
    const trash = button('Delete', () => {
      if (confirm('Delete “' + text + '”?')) remove()
    })
    trash.setAttribute('aria-label','Delete ' + text)
    row.append(trash)
  }
  return row
}
function palettePanel(panel) {
  const form = node('form')
  const field = input('text','Palette name')
  field.placeholder = 'Palette name'
  field.maxLength = 40
  field.required = true
  const save = node('button','Save colors','primary')
  form.append(field,save)
  form.onsubmit = event => {
    event.preventDefault()
    const name = field.value.trim()
    if (!name) return field.focus()
    const items = state.palettes.slice()
    const i = items.findIndex(p => p.name === name)
    const item = {name,...paletteOf(scene)}
    if (i === -1) items.unshift(item)
    else if (confirm('Replace palette “' + name + '”?')) items[i] = item
    else return
    commit({palettes:items}, () => { field.value = '' })
  }
  const list = node('div',null,'palettes')
  for (const p of [...state.palettes,...palettes]) {
    const fields = colors.filter(key => key in scene && key in p)
    const row = listed(p.name, () => {
      const selected = Object.fromEntries(fields.map(key => [key,p[key]]))
      if (scene.stars !== undefined && !p.starColor) selected.starColor = p.ink
      if (scene.moons !== undefined && !p.moonColor) selected.moonColor = p.ink
      edit(selected)
      settings()
    }, palettes.includes(p) ? null : () => commit({palettes:state.palettes.filter(item => item.name !== p.name)}))
    const swatches = node('span',null,'swatches')
    for (const key of colors.slice(0,4)) {
      const swatch = node('span')
      swatch.style.backgroundColor = p[key]
      swatches.append(swatch)
    }
    const apply = row.firstElementChild
    apply.prepend(swatches)
    apply.setAttribute('aria-pressed', fields.every(key => scene[key].toUpperCase() === p[key].toUpperCase()))
    list.append(row)
  }
  panel.append(form,list)
}

function templates() {
  const list = $('template-list')
  list.replaceChildren(...state.templates.map(name => listed(name, () => commit({load:name}, () => {
    $('library').close()
    showScene()
  }), () => commit({remove:name}))))
  if (!state.templates.length) list.append(node('p','Save the current scene and its settings to use them again.'))
}
$('templates').onclick = () => {
  $('template-error').hidden = true
  templates()
  $('library').showModal()
}
$('close').onclick = () => $('library').close()
$('template-form').onsubmit = event => {
  event.preventDefault()
  const name = $('template-name').value.trim()
  if (!name) return $('template-name').focus()
  if (state.templates.includes(name) && !confirm('Replace template “' + name + '”?')) return
  commit({save:name}, () => {
    $('template-error').hidden = true
    $('template-name').value = ''
    templates()
    $('status').textContent = 'Saved template ' + name
  })
}

document.addEventListener('visibilitychange', () => {
  if (document.hidden) {
    clearTimeout(frameTimer)
    if (dirty) saveDraft()
  } else {
    last = performance.now()
    refresh()
    preview()
  }
})
window.addEventListener('beforeunload', event => {
  if (dirty || working) {
    if (dirty) saveDraft()
    event.preventDefault()
    event.returnValue = true
  }
})
setInterval(async () => {
  if (expired) return
  try {
    await request('ping')
    if (!document.hidden) refresh()
  } catch (error) { message(error.message) }
}, 30000)
refresh()
