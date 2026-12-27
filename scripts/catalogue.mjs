import {mkdirSync, readFileSync, writeFileSync} from 'node:fs'
import {pathToFileURL} from 'node:url'
import {scenes} from '../desktop/scenes.mjs'

const start='<!-- scenes:start -->', end='<!-- scenes:end -->'
export const demoFile=({id})=>id==='moth'?'moth-loop.gif':id+'.gif'

function catalogue(entries) {
  const builtins=entries.filter(s=>s.id!=='image')
  const groups=Object.groupBy(builtins,s=>s.group.toLowerCase())
  return {count:builtins.length,groups:Object.entries(groups)}
}

export function galleryButton(entries=scenes) {
  const {count}=catalogue(entries)
  return `<svg xmlns="http://www.w3.org/2000/svg" width="760" height="82" viewBox="0 0 760 82">
  <title>watch all ${count} scenes in motion</title>
  <rect x="1" y="1" width="758" height="80" rx="12" fill="#d2adff" stroke="#996ae2" stroke-width="2"/>
  <rect x="22" y="17" width="48" height="48" rx="8" fill="#231437"/>
  <path fill="#f3e7ff" d="M40 29h4v3h5v3h5v4h5v4h-5v4h-5v3h-5v3h-4z"/>
  <text x="96" y="51" fill="#1e112f" font-family="monospace" font-size="31" font-weight="bold">watch all ${count} scenes in motion</text>
  <path fill="#231437" d="M687 38h32l-11-11 5-5 19 19-19 19-5-5 11-11h-32z"/>
</svg>\n`
}

export function updateCatalogue(readme, entries=scenes) {
  const before=readme.split(start)
  const after=readme.split(end)
  if(before.length!==2 || after.length!==2 || before[0].includes(end))
    throw new Error('Expected one scenes block in README.md')
  const {count,groups}=catalogue(entries)
  const links=groups.map(([group,items])=>`[${group} · ${items.length}](docs/gallery/${group}.md)`)
  const block=[
    start,`<a href="docs/gallery.md"><img src="docs/gallery.svg" width="100%" alt="watch all ${count} scenes in motion"></a>`,'',links.join(' · '),end,
  ]
  return before[0]+block.join(readme.includes('\r\n')?'\r\n':'\n')+after[1]
}

// Link to short collection pages. Loading earlier GIFs can shift an anchor
// in the full gallery by several screens after GitHub has scrolled to it.
export function gallery(entries=scenes,collection) {
  const {count,groups}=catalogue(entries)
  const base=collection?'../':''
  const nav=groups.map(([group])=>group===collection ? `**${group}**` :
    `[${group}](${collection?'':'gallery/'}${group}.md)`).join(' · ')
  const lines=collection ? [
    '# '+collection,'',`[all ${count} scenes](../gallery.md) · ${nav}`,
  ] : [
    '# animated gallery','',nav,'',
    `all ${count} scenes run in the [studio](../README.md#standalone-studio). select a name to open the animation on its own.`,
    'some recordings speed up slow movements, including the orbits of jupiter’s moons.',
  ]
  for(const [group,items] of groups) {
    if(collection && collection!==group) continue
    const settings=`[scene settings](${base}../README.md#${group})`
    if(!collection) lines.push('','## '+group,'',settings+' · [back to top](#animated-gallery)')
    // Use pairs like the README, with a final trio for odd collections.
    for(let i=0;i<items.length;){
      const row=items.slice(i,i+(items.length-i===3?3:2))
      const columns=fn=>'| '+row.map(fn).join(' | ')+' |'
      lines.push('',columns(s=>`[${s.name.toLowerCase()}](${base}demos/${demoFile(s)})`),
        columns(()=>':---:'),columns(s=>`![${s.name.toLowerCase()} in motion](${base}demos/${demoFile(s)})`))
      i+=row.length
    }
    if(collection) lines.push('',settings)
  }
  return lines.join('\n')+'\n'
}

if (process.argv[1] && import.meta.url===pathToFileURL(process.argv[1]).href) {
  const readme=readFileSync('README.md','utf8')
  const updated=updateCatalogue(readme)
  if (updated!==readme) writeFileSync('README.md',updated)
  writeFileSync('docs/gallery.svg',galleryButton())
  writeFileSync('docs/gallery.md',gallery())
  mkdirSync('docs/gallery',{recursive:true})
  for(const [group] of catalogue(scenes).groups)
    writeFileSync(`docs/gallery/${group}.md`,gallery(scenes,group))
}
