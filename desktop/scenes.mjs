// Shared by the native studio and CLI. Keep the renderer IDs stable, including
// gaps left by retired scenes. Only the encoder needs to know those numbers.
export const orbitSpeeds = [1,5,10,30,60,120,300,600,1200,1800,3600]
export const palettes = [
  {name:'Mono',bg:'#000000',ink:'#FFFFFF',glow:'#777777',accent:'#A6A6A6'},
  {name:'Graphite',bg:'#292929',ink:'#000000',glow:'#000000',accent:'#858585'},
  {name:'Paper',bg:'#F4F4F4',ink:'#151515',glow:'#858585',accent:'#686868'},
  {name:'Dusk',bg:'#090410',ink:'#F8E6FF',glow:'#8136DC',accent:'#FF8DAD'},
  {name:'Frost',bg:'#020308',ink:'#DBF5FF',glow:'#226AD2',accent:'#62FFCD'},
]
export const coats = [
  {name:'Golden',bg:'#07080C',ink:'#FFF2D6',glow:'#FFAE52',accent:'#FF9D87'},
  {name:'Winter',bg:'#07080C',ink:'#FFFFFF',glow:'#D2D3E2',accent:'#FFACA6'},
  {name:'Smoky',bg:'#07080C',ink:'#FFF1D7',glow:'#807C9E',accent:'#F1A298'},
]

const common = {
  size:100,glowLevel:100,detail:3,fps:24,motion:true,motionSpeed:100,shimmer:false,
  speed:100,season:1,snow:0,snowColor:'#F4F7FF',petalColor:'#FFAACA',seedColor:'#F5EDBD',leafColor:'#FF9834',
}
export const bounds = {
  size:[25,200],glowLevel:[0,200],detail:[1,4],fps:[5,120],motionSpeed:[1,200],
  speed:[1,200],season:[1,4],snow:[0,240],starCount:[1,600],framing:[1,3],alignX:[0,100],alignY:[0,100],
}
const sky = {stars:true,starCount:220,starTwinkle:true,starDrift:true,starColor:'#BCD3FF'}
const control = (key,label,min=0,max=200,value=100)=>({key,label,min,max,value})
export const scenes = []

function add(shape,name,group,colors,options={},controls=[]) {
  const id = name.toLowerCase().replaceAll(' ','-')
  const [bg,ink,glow,accent] = colors.split(' ').map(value=>'#'+value)
  const defaults = {id,...common,bg,ink,glow,accent,...options}
  for (const c of controls) defaults[c.key] = c.value
  scenes.push({shape,id,name,group,defaults,controls})
}

const wine = '060103 FFDEE6 86182C FF8DAD', ice = '020308 DBF5FF 226AD2 62FFCD'
const amber = '080401 FFF1C7 DE530C FF8DAD', silver = '020308 F4F7FF 7181A0 BCD3FF'
const lilac = '090410 F8E6FF 8136DC FF8DAD', jade = '020704 D6FFDB 19AA66 62FFCD'
for (const [shape,name,colors] of [
  [0,'Rift',wine],[1,'Moth',lilac],[2,'Star',amber],[3,'Quill',silver],[4,'Moon',ice],[5,'Thorn',jade],
  [7,'Luna',silver],[8,'Saturn',amber],[9,'Jelly',ice],[10,'Bloom',wine],[12,'Tide',amber],
  [13,'Abyss',ice],[15,'Eclipse',wine],[16,'Galaxy',lilac],[20,'Aurora',jade],[21,'Sakura',wine],
  [23,'Eye',ice],[24,'Peaks',silver],
]) add(shape,name,'Classics',colors,shape===1 ? {size:94,glowLevel:135,motionSpeed:70} : {})

add(25,'Jupiter','Space','05070F FEDEA5 A15549 FEDEA5',
  {...sky,detail:2,moons:true,moonColor:'#FEDEA5',starColor:'#FEDEA5',orbitSpeed:1})
const wave = (key,label)=>control(key,label,0,100)
add(26,'Whirlpool','Space','030711 C0EFFF 4169CF FFDB9C',sky,[
  control('arms','Arm density'),control('companion','Companion'),control('spiralTilt','Tilt'),wave('armWave','Arm wave')])
add(27,'Nursery','Space','080712 FFCB98 B85A43 CFEEFF',sky,[
  control('planets','Planets',1,4,4),control('diskDensity','Disk density'),control('diskTilt','Tilt'),wave('spiralLight','Spiral light')])
add(28,'Comet','Space','020910 83DCFF 1183AC FFDFA7',sky,[
  control('dustTail','Dust tail'),control('ionTail','Ion tail'),control('nucleus','Nucleus'),wave('tailWave','Tail wave')])
add(29,'Binary','Space','080410 ADEDFF 3159E8 FF7846',sky,[
  control('separation','Separation'),control('binaryTilt','Orbit tilt'),control('gasStream','Gas stream'),wave('gasPulses','Gas pulses')])
add(30,'Helix','Space','030610 81FBFF 2349AE FF7397',
  {...sky,size:96,glowLevel:112,starCount:142,starDrift:false,starTwinkle:false},[
    control('shellWidth','Shell width',0,200,110),control('coreGlow','Core glow',0,200,128),
    control('filaments','Filaments',0,200,142),wave('colorWave','Color wave')])
add(31,'Sombrero','Space','060610 97AFFF 684887 FFDC99',sky,[
  control('galaxyTilt','Disk tilt'),control('dustLane','Dust lane'),control('coreLight','Core light'),wave('diskSweep','Disk sweep')])
add(32,'Pulsar','Space','030411 ACFFFF 2479FF CE7CFF',sky,[
  control('axisTilt','Axis tilt'),control('beamWidth','Beam width'),control('fieldLines','Field lines'),wave('beamPulses','Beam pulses')])
add(33,'Sun','Space','0C0305 FF7240 DE3611 FFE6A3',sky,[
  control('flares','Flares'),control('corona','Corona'),control('sunspots','Sunspots'),wave('coronaWave','Corona wave')])

function swimmer(shape,name,colors,...controls) {
  add(shape,name,'Ocean',colors,{starColor:'#276578'},[
    ...controls,control('route','Swim range',25,125),control('shoal','Small fish',0,48,24),control('plankton','Plankton',0,600,135)])
}
swimmer(22,'Manta','020912 4278AA 0D2248 9DFCF8',
  control('wingStroke','Wing stroke'),control('rayTail','Tail sway'),control('raySpots','Spots'))
add(34,'Koi','Ocean','020910 9EFFF4 167BB2 FF8151',{starColor:'#94D1FA',size:103,glowLevel:104},[
  control('tailSweep','Tail sweep'),control('markings','Markings'),control('ripples','Ripples'),control('motes','Motes',0,600,65)])
swimmer(40,'Whale shark','020912 83A6BF 1D3853 C6F4F2',
  control('sharkTail','Tail sweep'),control('sharkSpots','Spots'),control('sharkFins','Fin span'))
swimmer(41,'Clownfish','020912 FF9137 C64114 FFF6DF',
  control('clownTail','Tail sweep'),control('clownBands','Stripe width'),control('clownFins','Fin span'))
swimmer(42,'Blue tang','020912 50CAFF 1432BC FFDA49',
  control('tangTail','Tail sweep'),control('tangMarks','Markings'),control('tangFins','Fin span'))
swimmer(43,'Lionfish','020912 FF9465 80213D FFE6BD',
  control('lionTail','Tail sweep'),control('lionStripes','Stripes'),control('lionFins','Fan spread'))
for (const [shape,name,colors] of [
  [35,'Hamster','07080C FFF2D6 FFAE52 FF9D87'],[36,'Cat','07080C E6DCFA A1A6C4 DD5C64'],
  [37,'Dog','07080C FFF6DF E7A151 45989B'],[38,'Fox','07080C FFF6DF E26428 391F22'],
  [39,'Penguin','030A11 F2FFFF 597AA1 FFAD54'],
]) add(shape,name,'Animals',colors,{detail:4,fps:30,tracks:true,interact:true})
for (const [shape,name,colors,a,b] of [
  [44,'Willow','03090B 69E5B7 AFF699 B9D8BD',['branchLength','Branch length'],['crownDensity','Crown density']],
  [45,'Dandelion','040914 DAF6FF 649DED 73B5C6',['fluff','Fluff'],['seedFlight','Seed flight']],
  [46,'Poppies','0F040A FF614F C3193F 62AD8A',['bloom','Bloom'],['folds','Petal folds']],
  [47,'Spruce forest','070714 A8ADFF E3D3FF 8D69EF',['density','Forest density'],['mist','Mist']],
  [48,'Wheat','0F0903 FFDA8B FB9738 C68A3A',['ears','Ears'],['awns','Awn length']],
]) add(shape,name,'Nature',colors,{starColor:'#FFED87',interact:true},[
  control('wind','Wind',0,100,32),control(...a,25,150),control(...b,20,165),control('fireflies','Fireflies',0,600,120)])
for (const [shape,name,colors,lights,a,b] of [
  [49,'Lighthouse','03080F 92DCFF 3274AF FF513E','#FFDF93',['beamSpan','Beam width'],['surf','Surf']],
  [50,'Pagoda','0D030D FFC1D5 956EE5 F04250','#FFC876',['eaves','Roof curve'],['lanterns','Lanterns']],
  [51,'City','040312 7AF5FF 6078CE F144AE','#FFD39B',['towers','Tower height'],['traffic','Traffic speed']],
]) add(shape,name,'Architecture',colors,{starColor:lights,dayCycle:true},[
  control('timeOfDay','Time of day',0,1439,1215),control(...a,40,125),control(...b,20,165),control('birds','Birds',0,36,18)])
add(6,'Image','Image',silver,{motion:false,framing:1,alignX:50,alignY:50,invert:false,sourceColors:false})

function definition(id) {
  const model = scenes.find(entry=>entry.id===id)
  if (!model) throw new Error('Unknown scene. Use asciispace list for available names.')
  return model
}
export function defaults(id) {
  return {...definition(id).defaults}
}
export function validate(input) {
  const model = definition(input?.id)
  for (const [key,value] of Object.entries(input)) {
    if (!Object.hasOwn(model.defaults,key)) throw new Error('Unknown setting: '+key)
    if (key==='id') continue
    const slider = model.controls.find(c=>c.key===key)
    const range = slider ? [slider.min,slider.max] : bounds[key]
    if (range) {
      if (!Number.isInteger(value) || value<range[0] || value>range[1])
        throw new Error(key+' must be an integer from '+range[0]+' to '+range[1])
    } else if (key==='orbitSpeed') {
      if (!orbitSpeeds.includes(value)) throw new Error('Choose an orbit speed of '+orbitSpeeds.join(', '))
    } else if (typeof model.defaults[key]==='boolean') {
      if (typeof value!=='boolean') throw new Error(key+' must be true or false')
    } else if (typeof value!=='string' || !/^#[0-9a-f]{6}$/i.test(value)) throw new Error(key+' must be a #rrggbb color')
  }
  return {...model.defaults,...input}
}

// Keep field order in sync with engine/render.h and plugin/scenes.luau.
export function encode(scene,orbit) {
  const s = validate(scene)
  const {shape,group,controls} = definition(s.id)
  const tint = [s.snowColor,s.petalColor,s.seedColor,s.leafColor][s.season-1]
  const fields = [shape,0,s.size,s.season===1 ? 0 : s.season,+s.shimmer,s.snow,s.speed,s.fps,
    s.bg.slice(1),s.detail,s.ink.slice(1),s.glow.slice(1),tint.slice(1),s.glowLevel,+!!s.invert,+s.motion,s.motionSpeed]
  if (s.id==='image') fields.push(s.framing,s.alignX,s.alignY,+s.sourceColors)
  if (group==='Animals') fields.push(+s.interact,parseInt(s.accent.slice(1),16),+s.tracks)
  if (group==='Architecture') fields.push(+s.dayCycle,s.timeOfDay,s.birds,s.accent.slice(1),s.starColor.slice(1),
    ...controls.slice(1,3).map(c=>s[c.key]))
  if (group==='Nature') fields.push(+s.interact,s.wind,s.fireflies,s.accent.slice(1),s.starColor.slice(1),
    ...controls.slice(1,3).map(c=>s[c.key]))
  if (group==='Ocean') {
    if (s.id==='koi') fields.push(1,1,s.motes)
    else fields.push(s.shoal,s.route,s.plankton)
    fields.push(s.accent.slice(1),s.starColor.slice(1),...controls.slice(0,3).map(c=>s[c.key]))
  }
  if (group==='Space') {
    fields.push(1+2*s.starTwinkle+4*s.starDrift,+(s.moons??true),s.stars ? s.starCount : 0,
      (s.moonColor??s.accent).slice(1),s.starColor.slice(1),...controls.map(c=>s[c.key]))
    if (s.orbitSpeed>1) {
      if (!Number.isFinite(orbit?.at) || !Number.isFinite(orbit.utc)) throw new Error('The orbit clock is missing')
      fields.push(s.orbitSpeed,orbit.at.toFixed(9),orbit.utc.toFixed(6))
    }
  }
  return fields.join(' ')
}
