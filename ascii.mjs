import {W,H,blur,random,noiseTable} from './art.mjs'
import {silhouette} from './silhouettes.mjs'
import {glyphs} from './glyphs.mjs'

const {min,max,abs,floor,exp} = Math
const sat = x => min(1,max(0,x))
export const colors = {
  wine: [[255,222,230],[134,24,44]],
  ice: [[219,245,255],[34,106,210]],
  jade: [[214,255,219],[25,170,102]],
  lilac: [[248,230,255],[129,54,220]],
  amber: [[255,241,199],[222,83,12]],
  silver: [[244,247,255],[113,129,160]],
}
const ramp = [" .,'",'.:;','-:+!', '+/x*','xo<V>', 'YXVZK','0AHNM','WB8%#','@#&$']
const pick = (str,rand) => str[floor(rand()*str.length)]

export function typeset(mask,seed,cols) {
  const rand = random(seed+27), noise = noiseTable(rand)
  const rows = cols*3/8, dx = W/cols, dy = H/rows
  const lines = []
  const values = new Float32Array(cols*rows)
  const threads = Array.from({length:24}, () => [
    (rand()-.5)*760, rand()*.32, (rand()-.5)*390, rand()**2, rand()*100
  ])
  const near = blur(Float32Array.from(mask),9)
  const far = blur(Float32Array.from(mask),46)
  for(let j=0;j<rows;j++){
    let line=''
    for(let i=0;i<cols;i++){
      const x = (i+.5)*dx-W/2, y = (j+.5)*dy-H/2
      const p = floor(y+H/2)*W+floor(x+W/2)
      const n = noise(x/68,y/55)
      const f = far[p]
      const radial = exp(-((x/462)**2+(y/372)**2))
      let cover = 0
      for(let v=0;v<4;v++)for(let u=0;u<4;u++){
        cover += mask[floor((j+(v+.5)/4)*dy)*W+floor((i+(u+.5)/4)*dx)]/16
      }
      let light = 0
      if(cover>0) {
        const edge = 1-near[p]
        light = (.59+.56*edge+.24*n+.22*rand())*Math.sqrt(cover)
      } else {
        for(const [offset,slope,center,alpha,phase] of threads){
          const d = x-offset*(1+(y+280)*slope/270)-3*noise(y/80,phase)
          if(abs(d)<9) light += alpha*sat(1-abs(d)/9)*sat(1-abs(y-center)/530)*.57
        }
        light *= .4+.6*rand()
        if(rand()<radial*(.022+f*.42+near[p]*.22)) light+=rand()**3*.47
        if(light<.025) light=0
      }
      const level = min(ramp.length-1, floor(light*ramp.length))
      line += light===0 ? ' ' : pick(ramp[level],rand)
      values[j*cols+i] = light
    }
    lines.push(line)
  }
  return {lines,values,near,far}
}

// Antialias the bitmap font at the exact output pitch, including fractional cells.
function atlas(pitch) {
  const atlas = {}
  const w = Math.ceil(pitch), h = Math.ceil(pitch*1.5)
  for(const [char,bits] of Object.entries(glyphs)){
    const alpha = new Float32Array(w*h)
    for(let j=0;j<h;j++)for(let i=0;i<w;i++){
      for(let sy=0;sy<4;sy++)for(let sx=0;sx<4;sx++){
        const x = floor((i+(sx+.5)/4)*6/w)
        const y = floor((j+(sy+.5)/4)*9/h)-1
        if(bits[y] & (16>>x)) alpha[j*w+i]+=1/16
      }
    }
    atlas[char]=alpha
  }
  return {atlas,w,h}
}

export function printArt(style,seed,color,width,cols=384,zoom=1) {
  const mask = silhouette(style,seed,zoom)
  const {lines,values,near,far} = typeset(mask,seed,cols)
  const height = width*9/16, scale=W/width, pitch=width/cols
  const [ink,halo] = colors[color]
  const {atlas:font,w} = atlas(pitch)
  const rgb = new Uint8ClampedArray(width*height*3)
  const rand = random(seed+382)
  const noise = noiseTable(rand)
  for(let j=0,p=0;j<height;j++){
    const row = floor(j*lines.length/height)
    const yy = j-Math.ceil(row*height/lines.length)
    for(let i=0;i<width;i++){
      const col = floor(i*cols/width)
      const xx = i-Math.ceil(col*width/cols)
      const level = values[row*cols+col]
      const alpha = font[lines[row][col]][yy*w+xx]
      const x=i*scale, y=j*scale
      const k=floor(y)*W+floor(x)
      const dust = rand()+rand()-1
      const glow = (near[k]*.22+far[k]*.75)*(.98+noise(x/39,y/41)*.32+dust*.42)
      const mark = alpha*min(1,level*1.4+.12)*(1+dust*.14)
      for(let c=0;c<3;c++){
        rgb[p++] = 1+mark*ink[c]+(halo[c]*glow+ink[c]*near[k]*.23*(level+.22))*(1-.93*mark)
      }
    }
  }
  return {rgb,text:lines.join('\n')+'\n'}
}
