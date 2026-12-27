import * as zlib from 'node:zlib'

// The Ubuntu 24.04 system Node predates zlib.crc32. Keep PNG export
// available in the packaged studio without installing a second runtime.
const table=Uint32Array.from({length:256},(_,c)=>{
  for(let i=0;i<8;i++) c=(c>>>1)^((c&1)?0xedb88320:0)
  return c
})
const crc32=zlib.crc32 ?? (bytes=>{
  let crc=-1
  for(const byte of bytes) crc=(crc>>>8)^table[(crc^byte)&255]
  return ~crc>>>0
})

function chunk(id,data) {
  const block=Buffer.alloc(12+data.length)
  block.writeUInt32BE(data.length)
  block.write(id,4)
  block.set(data,8)
  block.writeUInt32BE(crc32(block.subarray(4,-4)),block.length-4)
  return block
}

export function png(rgb,width) {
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
    chunk('IDAT',zlib.deflateSync(rows,{level:3})),chunk('IEND',Buffer.alloc(0))])
}
