// Run via make demos. Intermediate files stay in out/ until every GIF encodes.
import {mkdirSync, mkdtempSync, copyFileSync, writeFileSync, rmSync} from 'node:fs'
import {spawn} from 'node:child_process'
import {pipeline} from 'node:stream/promises'
import {once} from 'node:events'
import {random} from '../art.mjs'
import {png} from '../png.mjs'
import {encode,defaults} from '../desktop/scenes.mjs'

const clips = [
  // id, frames, fps, seconds on the scene clock, studio settings
  ['moth',38,16,2*Math.PI/3.8/.7,{size:112,detail:2}],
  ['jelly',48,12,4,{detail:2,glowLevel:130}],
  ['helix',72,12,12,{detail:2}],
  ['koi',90,15,12,{detail:2}],
  ['hamster',72,15,4.8,{size:145,detail:3,motionSpeed:48}],
]

function wordmark() {
  const bg = Buffer.from(defaults('moth').bg.slice(1),'hex')
  const width=1040, height=336
  const pixels=Buffer.alloc(width*height*3,bg)
  function square(x,y,n,rgb) {
    for(let j=0;j<n;j++) for(let i=0;i<n;i++) pixels.writeUIntBE(rgb,((y+j)*width+x+i)*3,3)
  }
  const rand=random(72)
  for(let i=0;i<215;i++){
    const x=Math.floor(1038*rand()),y=Math.floor(334*rand())
    if((y<85 || y>265 || x<42 || x>496) && Math.hypot(x-790,y-165)>190)
      square(x,y,2,rand()<.25?0xac88d7:0x563e7d)
  }
  for(const [x,y,s] of [[81,59,3],[468,260,2],[402,32,1],[43,215,1],[611,270,2],[971,86,2],[664,36,1]]){
    for(let i=-4;i<=4;i++) for(let j=-4;j<=4;j++)
      if(!i || !j || Math.abs(i)+Math.abs(j)<3) square(x+s*i,y+s*j,s,0xd4b1ff)
  }
  const letters={
    a:[0,0,14,1,15,17,15], s:[0,0,15,16,14,1,30], c:[0,0,15,16,16,16,15],
    i:[4,0,12,4,4,4,14], p:[0,0,30,17,17,17,30,16,16], e:[0,0,14,17,31,16,15],
  }
  for(const [k,ch] of [...'asciispace'].entries()){
    letters[ch].forEach((bits,y)=>{
      for(let x=0;x<5;x++) if(bits&(16>>x)) square(62+7*(6*k+x),91+y*7,7,0xf8e6ff)
    })
  }
  return png(pixels,width)
}

const label=(text,size,x,y,color)=>
  `drawtext=font='DejaVu Sans Mono':text='${text}':fontsize=${size}:x=${x}:y=${y}:fontcolor=0x${color}`

async function check(child) {
  const [code,signal]=await once(child,'close')
  if(code!==0) throw new Error(`${child.spawnfile} failed (${signal??code})`)
}

mkdirSync('out',{recursive:true})
const dir=mkdtempSync('out/demos-')
try {
  writeFileSync(dir+'/title.png',wordmark())
  for(const [id,count,fps,period,settings] of clips){
    const hero=id==='moth'
    const scene=encode({id,...settings})
    const layout=hero
      ? '[0:v]crop=1000:672,scale=500:336:flags=area,pad=1040:336:540:0,format=gbrp[art];[art][1:v]blend=all_mode=lighten,'+
        label('live ascii wallpapers',26,62,171,'e2cbff')+','+label('macos  /  windows  /  linux',20,63,222,'b192db')
      : '[0:v]crop=1152:720,scale=416:260:flags=area'
    const filter=layout+',split[a][b];[a]palettegen=max_colors=80[p];[b][p]paletteuse=dither=none:diff_mode=rectangle'
    console.log('rendering',id)
    const renderer=spawn('build/readme-demos',[scene,count,period],{stdio:['ignore','pipe','inherit']})
    const gif=spawn('ffmpeg',['-v','error','-f','rawvideo','-pix_fmt','bgr0','-s:v','1280x720','-framerate',fps,
      '-i','pipe:0',...(hero?['-i',dir+'/title.png']:[]),'-filter_complex',filter,'-loop','0',dir+'/'+id+'.gif'],
      {stdio:['pipe','ignore','inherit']})
    await Promise.all([check(renderer),check(gif),pipeline(renderer.stdout,gif.stdin)])
  }
  for(const [id] of clips) copyFileSync(dir+'/'+id+'.gif','docs/demos/'+id+'.gif')
} finally {
  rmSync(dir,{recursive:true,force:true})
}
