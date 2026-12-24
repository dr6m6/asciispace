import test from 'node:test'
import assert from 'node:assert/strict'
import {readPage} from '../plugin/browse.mjs'
import {mkdtempSync, mkdirSync, rmSync, symlinkSync, writeFileSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {pathToFileURL} from 'node:url'

function browser(t) {
  const root=mkdtempSync(join(tmpdir(),'asciispace-'))
  t.after(()=>rmSync(root,{recursive:true,force:true}))
  const folder=join(root,'art')
  mkdirSync(folder)
  const env={HOME:root,XDG_CONFIG_HOME:join(root,'config'),XDG_CACHE_HOME:join(root,'cache')}
  function open(path=folder,page=1,hidden='no',mode='grid') {
    return readPage([path,String(page),mode==='grid'?'12':'80',hidden,mode],env)
  }
  return {folder,root,open}
}

test('browser returns a bounded page in natural order without loading images in list mode',t=>{
  const {folder,open}=browser(t)
  for(let i=1;i<=1025;i++) writeFileSync(join(folder,'photo '+i+'.PNG'),'')
  const page=open(folder,2,'no','list')
  assert.equal(page.total,1025)
  assert.equal(page.items.length,80)
  assert.deepEqual(page.items[0],{name:'photo 81.PNG',dir:false})
  const last=open(folder,500)
  assert.equal(last.page,86)
  assert.equal(last.items.length,5)
  assert.equal(last.items.at(-1).name,'photo 1025.PNG')
})

test('browser supports local paths, file URIs, symlinks, hidden folders and missing files',t=>{
  const {folder,root,open}=browser(t)
  const image=join(folder,"a 'б' #1.webp")
  writeFileSync(image,'')
  writeFileSync(join(folder,'note.txt'),'')
  mkdirSync(join(folder,'.hidden'))
  symlinkSync(root,join(folder,'other'))
  symlinkSync('missing',join(folder,'broken'))
  assert.deepEqual(open(image),{image})
  assert.deepEqual(open(pathToFileURL(image).href),{image})
  assert.ok(open(join(folder,'note.txt')).error)
  assert.ok(open(join(folder,'missing')).error)
  assert.deepEqual(open().items.map(i=>i.name),['other',"a 'б' #1.webp"])
  assert.equal(open(folder,1,'yes').total,3)
})

test('browser only reuses thumbnails while the source metadata matches',t=>{
  const {folder,open}=browser(t)
  const image=join(folder,'photo.jpg')
  writeFileSync(image,'one')
  const thumb=open().items[0]
  assert.equal(thumb.ready,false)
  writeFileSync(thumb.thumb,'cached')
  assert.equal(open().items[0].ready,true)
  writeFileSync(image,'replacement')
  assert.equal(open().items[0].ready,false)
})
