import {mkdirSync, writeFileSync} from 'node:fs'
import {deflateSync, crc32} from 'node:zlib'
import {render} from './art.mjs'

function chunk(id,data) {
  const block=Buffer.alloc(12+data.length)
  block.writeUInt32BE(data.length)
  block.write(id,4)
  block.set(data,8)
  block.writeUInt32BE(crc32(block.subarray(4,-4)),block.length-4)
  return block
}

function png(rgb,width) {
  const height=rgb.length/(3*width)
  const header=Buffer.alloc(13)
  header.writeUInt32BE(width)
  header.writeUInt32BE(height,4)
  header[8]=8
  header[9]=2
  const rows=Buffer.alloc(rgb.length+height)
  const size=width*3
  for(let i=0;i<height;i++) rows.set(rgb.subarray(i*size,(i+1)*size),i*(size+1)+1)
  return Buffer.concat([Buffer.from('89504e470d0a1a0a','hex'),chunk('IHDR',header),
    chunk('IDAT',deflateSync(rows,{level:3})),chunk('IEND',Buffer.alloc(0))])
}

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
