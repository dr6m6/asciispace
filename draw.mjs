import {mkdirSync,writeFileSync} from 'node:fs'
import {printArt,colors} from './ascii.mjs'
import {png} from './png.mjs'

const args=process.argv.slice(2)
const [style='moth',color='wine']=args
const [seed=1,count=1,width=3840,cols=384,size=100]=args.slice(2).map(Number)
if(args.length>7 || !Number.isInteger(size) || size<40 || size>100 || !['moth','thorn','nova','lunar','rift','quill'].includes(style) || !Object.hasOwn(colors,color) ||
   !Number.isInteger(seed) || seed<0 || seed+count>2**32 || !Number.isInteger(count) || count<1 || count>100 ||
   !Number.isInteger(width) || width%16 || width<1280 || width>7680 ||
   !Number.isInteger(cols) || cols%8 || cols<160 || cols>640 || cols>width/3){
  console.error('node draw.mjs [moth|thorn|nova|lunar|rift|quill] [wine|ice|jade|lilac|amber|silver] [seed] [count] [width] [cols] [size 40..100]')
  process.exit(1)
}
mkdirSync('out/ascii',{recursive:true})
for(let n=seed;n<seed+count;n++){
  const path='out/ascii/'+[style,color,n,width,cols,size].join('-')
  const {rgb,text}=printArt(style,n,color,width,cols,size/100)
  writeFileSync(path+'.png',png(rgb,width))
  writeFileSync(path+'.txt',text)
  console.log(path)
}
