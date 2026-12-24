import {mkdirSync, writeFileSync} from 'node:fs'
import {png} from './png.mjs'
import {render} from './art.mjs'

const [style='veil',seed=12,count=1,width=3840,spacing=4] = process.argv.slice(2).map((arg,i)=>i?Number(arg):arg)
if(process.argv.length>7 || !['veil','lace','orbit','wave'].includes(style) || !Number.isInteger(seed) || seed<0 || seed+count>2**32 ||
   !Number.isInteger(count) || count<1 || count>100 || !Number.isInteger(width) || width%16 || width<800 ||
   width>7680 || !(spacing>=2 && spacing<=12)){
  console.error('node make.mjs [veil|lace|orbit|wave] [seed] [count 1..100] [width 800..7680 divisible by 16] [spacing 2..12]')
  process.exit(1)
}
mkdirSync('out',{recursive:true})
for(let n=seed;n<seed+count;n++){
  const path='out/'+[style,n,width,spacing].join('-')+'.png'
  writeFileSync(path,png(render(style,n,width,spacing),width))
  console.log(path)
}
