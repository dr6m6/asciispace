import test from 'node:test'
import assert from 'node:assert/strict'
import {printArt} from './ascii.mjs'
import {glyphs} from './glyphs.mjs'
import {silhouette} from './silhouettes.mjs'
import {W,H} from './art.mjs'

test('palette changes keep glyphs in place and the text uses printable ascii', () => {
  const wine = printArt('rift',6,'wine',1280,320)
  const ice = printArt('rift',6,'ice',1280,320)
  assert.equal(wine.text,ice.text)
  assert.ok(wine.rgb.some((v,i)=>v!==ice.rgb[i]))
  const lines=wine.text.trimEnd().split('\n')
  assert.equal(wine.text.split('\n').length,121)
  assert.ok(lines.length>100)
  assert.ok(wine.text.split('\n').slice(0,-1).every(row=>row.length===320))
  assert.match(wine.text,/^[ -~\n]+$/)
  assert.ok(new Set(wine.text).size>20)
  for(const char of wine.text.replaceAll('\n','')) assert.ok(glyphs[char])
})

test('all silhouettes have a dark margin and respond to scale and seed', () => {
  for(const style of ['rift','moth','nova','quill','lunar','thorn']){
    const mask=silhouette(style,6)
    const area=mask.reduce((sum,v)=>sum+v,0)
    assert.ok(area>9000 && area<W*H*.15,style)
    assert.ok(mask.every((v,p)=>!v || (p%W>180 && p%W<W-180 && p>W*55 && p<W*(H-55))))
    assert.ok(silhouette(style,6,.55).reduce((sum,v)=>sum+v,0)<area*.5)
    const other=silhouette(style,42)
    assert.ok(mask.some((v,i)=>v!==other[i]))
  }
})

test('characters stay inside the silhouette, including the halo region', async () => {
  const {typeset}=await import('./ascii.mjs')
  const mask=new Uint8Array(W*H)
  for(let y=H/4;y<3*H/4;y++) mask.fill(1,y*W+W/4,y*W+3*W/4)
  const {lines}=typeset(mask,6,320)
  for(const [j,row] of lines.entries()){
    if(j<30 || j>=90) assert.equal(row.trim(),'')
    else {
      assert.equal(row.slice(0,80).trim(),'')
      assert.equal(row.slice(240).trim(),'')
      assert.ok(row.trim().length>0)
    }
  }
})
