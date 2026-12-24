// Build-time only. Each cell stores the character, intensity and two glow levels.
import {typeset, colors} from '../ascii.mjs'
import {silhouette} from '../silhouettes.mjs'
import {glyphs} from '../glyphs.mjs'
import {W,H} from '../art.mjs'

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
