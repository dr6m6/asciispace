const {sin, cos, abs, floor, max, min, PI} = Math
const tau = PI * 2
const sat = x => min(1, max(0, x))
const smooth = t => t*t*(3-2*t)
const mix = (a,b,t) => a+(b-a)*t

export function random(seed) {
  return () => {
    seed = (seed + 0x6d2b79f5) | 0
    let a = Math.imul(seed ^ seed >>> 15, seed | 1)
    a ^= a + Math.imul(a ^ a >>> 7, a | 61)
    return ((a ^ a >>> 14) >>> 0) / 4294967296
  }
}

export function noiseTable(rand) {
  const values = Float32Array.from({length:65536}, () => rand()*2-1)
  return (x,y) => {
    const ix = floor(x), iy = floor(y)
    const p = (ix+iy*256)&65535
    const u = smooth(x-ix), v = smooth(y-iy)
    return mix(mix(values[p], values[(p+1)&65535], u),
               mix(values[(p+256)&65535], values[(p+257)&65535], u), v)
  }
}

export const W = 1600, H = 900, pad = 200
const stride = W+2*pad
function sample(data, x, y, w) {
  const i = floor(x), j = floor(y), p = j*w+i
  return mix(mix(data[p],data[p+1],x-i),mix(data[p+w],data[p+w+1],x-i),y-j)
}

// Each stroke deposits a tapered trail. Overlapping trails fuse into a membrane.
function compose(style, rand, noise) {
  const field = new Float32Array(stride*(H+2*pad))
  const threads = []
  const jitter = amount => amount*(rand()*2-1)
  function stamp(x,y,r,weight) {
    x += pad
    y += pad
    const k = 1/(r*r)
    for(let j=max(0,Math.ceil(y-r));j<=min(H+2*pad-1,y+r);j++){
      const dy = (y-j)*(y-j)*k
      for(let i=max(0,Math.ceil(x-r));i<=min(stride-1,x+r);i++){
        const d = 1-dy-(x-i)*(x-i)*k
        if(d>0) field[j*stride+i] += weight*d*d
      }
    }
  }

  function trail(curve, width, opacity, phase) {
    let last = curve(0)
    for(let i=1;i<=640;i++){
      const t=i/640, [x,y]=curve(t)
      const dist = Math.hypot(x-last[0],y-last[1])
      const r = max(2,width(t)*(1+.34*noise(phase,t*6)+.13*noise(phase,t*17)))
      const steps = max(1, Math.ceil(3*dist/r))
      for(let j=1;j<=steps;j++){
        stamp(mix(last[0],x,j/steps),mix(last[1],y,j/steps),r,opacity*dist/(r*steps))
      }
      last = [x,y]
    }
  }

  function braid(curve, radius, count, spread, opacity=1) {
    const phase = rand()*100
    trail(curve, t=>radius*(.07+.93*sin(PI*t)**.7), opacity,phase)
    for(let n=0;n<count;n++){
      const start = rand()*.82
      const length = min(1-start, .12+rand()*.48)
      const arc = (rand()<.5?-1:1)*spread*(.17+rand()*.97)
      const r = radius*(.045+.53*rand()**2)
      const turn = jitter(1)
      const twist = jitter(.67)
      const offset = rand()*200
      const branch = t => {
        const a = start+t*length
        const [x,y] = curve(a), [x1,y1] = curve(a+.001)
        const angle = Math.atan2(y1-y,x1-x)+PI/2+turn*(t-.5)
        const h = arc*sin(PI*t)*(1+twist*cos(PI*t)+.18*noise(t*4,offset))
        return [x+cos(angle)*h,y+sin(angle)*h]
      }
      trail(branch,t=>r*(.8+.35*cos(t*tau)),opacity*(.34+rand()*.67),offset)
    }
  }

  function bezier(x0,y0,x1,y1,x2,y2,x3,y3){
    return t => {
      const s=1-t
      return [s**3*x0+3*s*s*t*x1+3*s*t*t*x2+t**3*x3,
              s**3*y0+3*s*s*t*y1+3*s*t*t*y2+t**3*y3]
    }
  }
  const tilt = jitter(.2)
  if(style==='veil'){
    // A suspended net. Adjacent spans share anchors and sag under their own weight.
    const slope = jitter(.42), center = 760+jitter(290)
    let prev
    for(let i=0; i<=12; i++){
      const x=-230+i*170+jitter(66)
      const focus = Math.exp(-(((x-center)/465)**2))
      const y=390+slope*(x-800)+jitter(180)-focus*140
      const top=[x,y], bottom=[x+jitter(170),y+100+rand()*380]
      function span(a,b,r,sag,alpha){
        const dx=b[0]-a[0], dy=b[1]-a[1]
        const curve=bezier(...a,a[0]+dx*.22,a[1]+dy*.6+sag,
                           b[0]-dx*.24,b[1]-dy*.28+sag,...b)
        const skew=jitter(.65)
        trail(curve,t=>r*(1+skew*(t*2-1)-.62*sin(t*PI)),alpha,rand()*100)
      }
      const size=(.28+focus)*(.94+.59*rand())
      span(top,bottom,66*size,jitter(53),.97)
      if(prev){
        span(prev.top,top,57*size,rand()*166,.95)
        span(prev.bottom,bottom,48*size,rand()*196,.9)
        if(rand()<.85) span(prev.top,bottom,41*size,jitter(160),.86)
        if(rand()<.6) span(prev.bottom,top,34*size,rand()*150,.82)
        if(rand()<.7) span(prev.bottom,bottom,13*size,rand()*265,.6)
      }
      const tip=rand()<.52 ? top : bottom
      const s=tip===top?-1:1
      const end=[tip[0]-s*(63+jitter(40)),tip[1]+s*(75+rand()*305)]
      trail(t=>[mix(tip[0],end[0],t),mix(tip[1],end[1],t)],
            t=>size*(55*(1-t)**3+4),.84,rand()*100)
      for(let j=0;j<4;j++) threads.push([end[0]+jitter(60),end[1]+jitter(120),130+rand()*510,rand()*.83,rand()*30])
      prev={top,bottom}
    }
  } else if(style==='lace'){
    const a=700+jitter(170), b=435+jitter(110)
    braid(bezier(-200,750+jitter(240),a*.7,1060,a-330,50,a+250,-200),108,22,195)
    braid(bezier(a-220,b, a+230,b-190,a+110,1050,a+940,640+jitter(170)),89,18,162)
    braid(bezier(a-130,b+30,a+140,b+250,a+430,b-290,a+645,b-260),52,12,105,.83)
    braid(bezier(a-110,b-220,a-245,b+150,a+120,800,a-125,1100),69,12,132,.83)
    for(let i=0;i<33;i++){
      const x=rand()*W, y=rand()*H
      threads.push([x,y,rand()*700+100,rand()**2,rand()*30])
    }
  } else if(style==='orbit'){
    const radius = 282+jitter(39), start = rand()*tau
    const cx=800+jitter(110), cy=450+jitter(60)
    const ring = t=>{
      const a=start+t*tau
      const r=radius*(1+.11*sin(3*a+start)+.05*cos(5*a))
      return [cx+1.12*r*cos(a)+tilt*2*r*sin(a),cy+r*sin(a)]
    }
    braid(ring,63,29,116)
    for(let k=0;k<2;k++){
      const s=k*2-1
      braid(bezier(cx-s*240,cy+s*170,cx+s*50,cy+s*470,cx+s*695,cy-s*(250+jitter(170)),cx+s*1120,cy-s*225),27,10,78,.8)
    }
  } else {
    const a = 225+jitter(80), phase=jitter(1)
    const wave = t => [-200+2000*t,450+a*sin(t*tau+phase)+tilt*(2000*t-1000)]
    braid(wave,71,16,145)
    braid(bezier(-220,110+jitter(120),600,1100,990,-390,1820,875+jitter(240)),26,12,126,.86)
    for(let n=0;n<42;n++){
      const off=jitter(296)
      trail(t=>{const [x,y]=wave(t);return [x,y+off*sin(t*5+phase)]},t=>2+2*sin(PI*t),.25+rand()*.32,rand()*55)
    }
  }
  return {field,threads}
}

// Sliding box filters approximate a Gaussian at two different scales.
export function blur(data,r) {
  let a = data.slice(), b = new Float32Array(data.length)
  function pass(w,h){
    for(let j=0;j<h;j++){
      const row=j*w
      let sum=a[row]*r
      for(let i=0;i<=r;i++) sum+=a[row+i]
      for(let i=0;i<w;i++){
        b[i*h+j]=sum/(2*r+1)
        sum+=a[row+min(w-1,i+r+1)]-a[row+max(0,i-r)]
      }
    }
    ;[a,b]=[b,a]
  }
  for(let i=0;i<3;i++){pass(W,H);pass(H,W)}
  return a
}

function lighting(style,seed){
  const rand=random(seed), noise=noiseTable(rand)
  const {field,threads}=compose(style,rand,noise)
  const ink=new Float32Array(W*H), haze=new Float32Array(W*H)
  const flip=rand()<.5
  const warp=style==='veil' ? .51 : style==='wave' ? .62 : .92
  for(let j=0;j<H;j++)for(let i=0;i<W;i++){
    const x=flip?W-1-i:i,y=j
    const u=x+pad+warp*(75*noise(x/240,y/255)+22*noise(x/92,y/86)+5*noise(x/30,y/28)+1.4*noise(x/10,y/11))
    const v=y+pad+warp*(93*noise(x/270,y/270+35)+25*noise(x/100,y/77+39)+5*noise(x/27,y/28+19)+1.7*noise(x/9,y/10+43))
    const d=sample(field,u,v,stride)
    const k=j*W+i
    if(d>.01){
      const slope=(sample(field,u-2,v-3,stride)-sample(field,u+2,v+3,stride))*4
      const ridge=1/(1+((d-.34)*7)**2)
      const fold=.5+.5*cos(d*6+noise(x/48,y/43)*2)
      const shade=.26+.25*fold+.23*ridge+.26*sat(.44+slope)+.15*noise(u/19,v/20)
                  +.17*noise(x/123,y/111+23)+.09*noise(x/6,y/6)
      const fleck=noise(u/3,v/3)*.07+noise(x/7,y/9)*.055
      ink[k]=smooth(sat((d-.045+fleck)*3.95))*max(0,shade)
      haze[k]=min(1.4,d*1.9)*(.65+.35*fold)
    }
  }
  for(const [x,y,length,alpha,offset] of threads){
    for(let j=0;j<H;j++){
      const tx=x-.16*(j-y)+noise(offset,j/300)*8
      const u=flip?W-1-tx:tx
      const strength=alpha*sat(1-abs(j-y)/length)*(.83+.24*noise(offset,j/30))
      for(let i=floor(u)-2;i<=u+2;i++){
        if(i>=0&&i<W) ink[j*W+i]+=strength*sat(1-abs(i-u)/2)
      }
    }
  }
  return {ink,near:blur(haze,17),far:blur(haze,56)}
}

export function render(style,seed,width,spacing=4) {
  const height=width*9/16, scale=W/width
  const {ink,near,far}=lighting(style,seed)
  const rand=random(seed+571)
  const rgb=new Uint8ClampedArray(width*height*3)
  const angle=-.60, fx=tau*cos(angle)/spacing, fy=tau*sin(angle)/spacing
  for(let j=0,p=0;j<height;j++)for(let i=0;i<width;i++){
    const x=min(W-1.001,i*scale),y=min(H-1.001,j*scale)
    const a=sample(ink,x,y,W)
    const glow=sample(near,x,y,W)*.78+sample(far,x,y,W)*.52
    const grain=(rand()+rand()-1)
    const sx=x+.44*grain,sy=y+.5*(rand()-.5)
    const screen=.17*cos(fx*sx+fy*sy)+.28*cos(fx*sy-fy*sx)
    const dot=smooth(sat(.5+(a*.87-.53+screen+grain*.155)*2.1))*sat(a*5)
    const light=dot*200+a*25
    const red=glow*(67+grain*14)
    rgb[p++]=light+red*(1-dot*.72)+2
    rgb[p++]=light*.99+red*.265+1
    rgb[p++]=light*1.02+red*.4+4
  }
  return rgb
}
