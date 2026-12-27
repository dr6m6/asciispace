import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {updateCatalogue} from '../scripts/catalogue.mjs'

const read=path=>readFileSync(new URL('../'+path,import.meta.url))
const readme=read('README.md').toString()

test('README follows the desktop catalogue',()=>{
  assert.equal(updateCatalogue(readme),readme,'Run node scripts/catalogue.mjs')
})

test('the generated block handles additions and removals, excluding imported images',()=>{
  const shell='intro\n<!-- scenes:start -->\nold\n<!-- scenes:end -->\nnotes'
  const entries=[{name:'One',group:'Space'},{name:'Two',group:'Space'},{id:'image'}]
  const page=updateCatalogue(shell,entries)
  assert.match(page,/browse all 2 animated scenes/)
  assert.match(page,/\[space\]\(#space\) · 2 \| one, two/)
  assert.ok(page.startsWith('intro\n') && page.endsWith('\nnotes'))
  assert.equal(updateCatalogue(page,entries),page)
  const crlf=page.replaceAll('\n','\r\n')
  assert.equal(updateCatalogue(crlf,entries),crlf)
  assert.doesNotMatch(updateCatalogue(page,entries.slice(1)),/one/)
  for(const broken of ['',shell+shell,'<!-- scenes:end --><!-- scenes:start -->'])
    assert.throws(()=>updateCatalogue(broken,entries),/scenes block/)
})

test('platform buttons link to installation instructions and the gallery has local looping GIFs',()=>{
  for(const platform of ['macos','windows','linux']){
    const href=platform==='linux' ? 'docs/packages.md' : 'docs/portable.md#'+platform
    const path='docs/platforms/'+platform+'.svg'
    assert.ok(readme.includes(`href="${href}"><img src="${path}"`))
    assert.match(read(path).toString(),/<svg /)
    const [page,section]=href.split('#')
    const guide=read(page).toString()
    if (section) assert.ok(guide.toLowerCase().split(/\r?\n/).includes('### '+section))
  }
  for(const scene of ['moth','jelly','helix','koi','hamster']){
    const path='docs/demos/'+scene+'.gif'
    assert.ok(readme.includes(path))
    const gif=read(path)
    assert.equal(gif.subarray(0,6).toString(),'GIF89a')
    assert.ok(gif.includes('NETSCAPE2.0'))
    assert.equal(gif.at(-1),0x3b)
  }
})
