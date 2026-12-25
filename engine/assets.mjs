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
