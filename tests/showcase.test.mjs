import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {scenes} from '../desktop/scenes.mjs'
import {demoFile,gallery,galleryButton,updateCatalogue} from '../scripts/catalogue.mjs'

const read=path=>readFileSync(new URL('../'+path,import.meta.url))
const readme=read('README.md').toString()
const page=read('docs/gallery.md').toString()
const builtins=scenes.filter(s=>s.id!=='image')

test('README and animated gallery follow the desktop catalogue',()=>{
  assert.equal(updateCatalogue(readme),readme,'Run node scripts/catalogue.mjs')
  assert.equal(read('docs/gallery.svg').toString(),galleryButton())
  assert.equal(gallery(),page,'Run node scripts/catalogue.mjs')
  assert.equal(new Set(builtins.map(demoFile)).size,builtins.length)
  const featured=readme.split('<!-- scenes:end -->')[1].split('## installation')[0]
  for(const [group,items] of Object.entries(Object.groupBy(builtins,s=>s.group.toLowerCase()))){
    const link=`gallery/${group}.md`,collection=read('docs/'+link).toString()
    assert.equal(collection,gallery(scenes,group),'Run node scripts/catalogue.mjs')
    assert.equal(collection.match(/!\[/g).length,items.length)
    assert.ok(page.includes(`[${group}](${link})`))
    assert.ok(readme.includes(`[${group} · ${items.length}](docs/${link})`))
    assert.ok(featured.includes(`[${group}](docs/${link})`))
    assert.ok(items.some(s=>featured.includes('docs/demos/'+demoFile(s))),group)
    assert.ok(readme.includes('\n### '+group+'\n'))
    const section=page.split('\n## '+group+'\n')[1].split('\n## ')[0]
    for(const s of items){
      const name=s.name.toLowerCase(),path='demos/'+demoFile(s)
      assert.ok(section.includes(`[${name}](${path})`),name)
      assert.ok(section.includes(`![${name} in motion](${path})`),name)
      assert.ok(collection.includes(`![${name} in motion](../${path})`),name)
    }
  }
})

test('the generated block handles additions and removals, excluding imported images',()=>{
  const shell='intro\n<!-- scenes:start -->\nold\n<!-- scenes:end -->\nnotes'
  const entries=[{id:'one',name:'One',group:'Space'},{id:'two',name:'Two',group:'Space'},{id:'image'}]
  const page=updateCatalogue(shell,entries)
  assert.ok(page.includes('<a href="docs/gallery.md"><img src="docs/gallery.svg" width="100%" alt="watch all 2 scenes in motion">'))
  assert.ok(page.includes('[space · 2](docs/gallery/space.md)'))
  assert.match(gallery(entries),/one\.gif.*two\.gif/)
  assert.doesNotMatch(gallery(entries),/image\.gif/)
  assert.ok(page.startsWith('intro\n') && page.endsWith('\nnotes'))
  assert.equal(updateCatalogue(page,entries),page)
  const crlf=page.replaceAll('\n','\r\n')
  assert.equal(updateCatalogue(crlf,entries),crlf)
  assert.match(updateCatalogue(page,entries.slice(1)),/space · 1/)
  assert.doesNotMatch(gallery(entries.slice(1)),/one\.gif/)
  for(const broken of ['',shell+shell,'<!-- scenes:end --><!-- scenes:start -->'])
    assert.throws(()=>updateCatalogue(broken,entries),/scenes block/)
})

test('platform buttons link to installation instructions',()=>{
  for(const platform of ['macos','windows','linux']){
    const href=platform==='linux' ? 'docs/packages.md' : 'docs/portable.md#'+platform
    const path='docs/platforms/'+platform+'.svg'
    assert.ok(readme.includes(`href="${href}"><img src="${path}"`))
    assert.match(read(path).toString(),/<svg /)
    const [page,section]=href.split('#')
    const guide=read(page).toString()
    if (section) assert.ok(guide.toLowerCase().split(/\r?\n/).includes('### '+section))
  }
})

test('install links match the stable packages offered by the studio',()=>{
  const version=read('VERSION').toString().trim()
  const updates=read('desktop/native/updates.h').toString()
  for(const suffix of ['macos-universal.dmg','windows-x64.msi','linux-amd64.deb','linux-x86_64.tar.gz']){
    const url=`https://github.com/dr6m6/asciispace/releases/download/v${version}/asciispace-${version}-${suffix}`
    assert.ok(readme.includes(`(${url})`),suffix)
    assert.ok(updates.includes(`"${suffix}"`),suffix)
  }
})

test('the cover, featured examples and full gallery have local looping GIFs',()=>{
  for(const scene of ['moth','jelly','helix','koi','hamster','willow','lighthouse'])
    assert.ok(readme.includes('docs/demos/'+scene+'.gif'),scene)
  for(const file of ['moth.gif',...builtins.map(demoFile)]){
    const gif=read('docs/demos/'+file)
    assert.equal(gif.subarray(0,6).toString(),'GIF89a',file)
    assert.ok(gif.includes('NETSCAPE2.0'),file)
    assert.equal(gif.at(-1),0x3b,file)
  }
})
