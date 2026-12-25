// Build-time only. Each cell stores the character, intensity and two glow levels.
import {typeset, colors} from '../ascii.mjs'
import {silhouette} from '../silhouettes.mjs'
import {glyphs} from '../glyphs.mjs'
import {W,H,random,noiseTable} from '../art.mjs'

const cols=320, rows=120
const shapes=[['rift',6],['moth',3],['nova',7],['quill',6],['lunar',5],['thorn',6]]
const emit = console.log
emit('#define COLS',cols,'\n#define ROWS',rows)
emit('static const unsigned char font[128][7]={')
for(const [char,bits] of Object.entries(glyphs)) emit('['+char.charCodeAt(0)+']={'+bits.join(',')+'},')
emit('};\nstatic const unsigned char palettes[][2][3]={')
for(const [a,b] of Object.values(colors)) emit('{{'+a+'},{'+b+'}},')
emit('};\nstatic const unsigned char grids[][ROWS*COLS*4]={')
for(const [name,seed] of shapes){
  const {lines,values,near,far}=typeset(silhouette(name,seed),seed,cols)
  const byte=v=>Math.min(255,Math.round(v*255))
  emit('{')
  for(let y=0;y<rows;y++){
    const row=[]
    for(let x=0;x<cols;x++){
      const i=y*cols+x, k=Math.floor((y+.5)*H/rows)*W+Math.floor((x+.5)*W/cols)
      row.push(lines[y].charCodeAt(x),byte(values[i]),byte(near[k]),byte(far[k]))
    }
    emit(row.join(',')+',')
  }
  emit('},')
}
emit('};')

// A small cylindrical albedo map. Sample the noise on a closed sphere and
// stamp craters by chord distance so both the seam and the poles stay smooth.
const rand=random(805), noise=noiseTable(rand)
const craters=Array.from({length:260},()=>{
  const a=rand()*2*Math.PI, y=2*rand()-1, r=Math.sqrt(1-y*y)
  return [r*Math.sin(a),y,r*Math.cos(a),.018+.12*rand()**4]
})
emit('static const unsigned char lunar[161][512]={')
for(let j=0;j<=160;j++){
  const y=j/80-1, r=Math.sqrt(1-y*y)
  const band=craters.filter(([,cy,,radius])=>Math.abs(y-cy)<1.3*radius)
  const row=Array.from({length:512},(_,i)=>{
    const a=i*Math.PI/256,x=r*Math.sin(a),z=r*Math.cos(a)
    const n=f=>noise(x*f,y*f)+noise(z*f+24,y*f)+noise(x*f,z*f+35)
    const sea=n(3)+.45*n(8)+.22*n(18)
    let v=186+48*Math.tanh(3*sea)+15*n(25)+18*n(60)
    for(const [cx,cy,cz,radius] of band){
      const d=((x-cx)**2+(y-cy)**2+(z-cz)**2)/radius**2
      if(d<1.6) v+=d<.78 ? -86+50*(y-cy)/radius : 82*(1.6-d)
    }
    return Math.max(20,Math.min(255,Math.round(v)))
  })
  emit('{'+row.join(',')+'},')
}
emit('};')

// A cylindrical cloud map for Jupiter. Wrap the noise across the far
// meridian and keep the vortex on the same rotating surface as the belts.
const gas=noiseTable(random(15))
const bell=x=>Math.exp(-x*x)
emit('static const unsigned char jovian[193][512]={')
for(let j=0;j<=192;j++){
  const v=j/96-1
  const row=Array.from({length:512},(_,i)=>{
    const u=(i-256)*Math.PI/256
    const n=(f,y)=>gas(f*Math.sin(u),y+f*(1-Math.cos(u))*.18)
    const r=Math.hypot((u-.39)/.19,(v-.36)/.086)
    const angle=Math.atan2((v-.36)*2,u-.39)
    const a=v+.018*n(4,13*v)+.009*n(13,23*v)+.003*n(45,65*v)+.049*bell((r-1.08)*1.58)*Math.sin(angle)
    const bands=.47+.12*Math.cos(a*44)+.05*Math.cos(a*128)+.09*n(10,107*a)+.06*n(55,155*a)
      -.26*bell((Math.abs(a)-.235)/.077)-.17*bell((Math.abs(a)-.57)/.05)
      +.25*bell((Math.abs(a)-.35)/.035)+.15*bell(a/.118)-.19*Math.abs(a)
    const storm=.18+.06*Math.sin(21*r+3*angle)+.49*bell((r-1.06)/.18)
    const mix=Math.min(1,Math.max(0,(1.36-r)*4))
    return Math.max(0,Math.min(255,Math.round((bands+(storm-bands)*mix)*255)))
  })
  emit('{'+row.join(',')+'},')
}
emit('};')
