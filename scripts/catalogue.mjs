import {readFileSync, writeFileSync} from 'node:fs'
import {pathToFileURL} from 'node:url'
import {scenes} from '../desktop/scenes.mjs'

const start='<!-- scenes:start -->', end='<!-- scenes:end -->'
export const demoFile=({id})=>id==='moth'?'moth-loop.gif':id+'.gif'

function catalogue(entries) {
  const builtins=entries.filter(s=>s.id!=='image')
  const groups=Object.groupBy(builtins,s=>s.group.toLowerCase())
  return {count:builtins.length,groups:Object.entries(groups)}
}

export function updateCatalogue(readme, entries=scenes) {
  const before=readme.split(start)
  const after=readme.split(end)
  if(before.length!==2 || after.length!==2 || before[0].includes(end))
    throw new Error('Expected one scenes block in README.md')
  const {count,groups}=catalogue(entries)
  const links=groups.map(([group,items])=>`[${group} · ${items.length}](docs/gallery.md#${group})`)
  const block=[
    start,`**[watch all ${count} scenes in motion](docs/gallery.md)**`,'',links.join(' · '),end,
  ]
  return before[0]+block.join(readme.includes('\r\n')?'\r\n':'\n')+after[1]
}

export function gallery(entries=scenes) {
  const {count,groups}=catalogue(entries)
  const nav=groups.map(([group])=>`[${group}](#${group})`).join(' · ')
  const lines=[
    '# animated gallery','',nav,'',
    `all ${count} scenes run in the [studio](../README.md#standalone-studio). select a name to open the animation on its own.`,
    'some recordings speed up slow movements, including the orbits of jupiter’s moons.',
  ]
  for(const [group,items] of groups) {
    lines.push('','## '+group,'',`[scene settings](../README.md#${group}) · [back to top](#animated-gallery)`)
    // Use pairs like the README, with a final trio for odd collections.
    for(let i=0;i<items.length;){
      const row=items.slice(i,i+(items.length-i===3?3:2))
      const columns=fn=>'| '+row.map(fn).join(' | ')+' |'
      lines.push('',columns(s=>`[${s.name.toLowerCase()}](demos/${demoFile(s)})`),
        columns(()=>':---:'),columns(s=>`![${s.name.toLowerCase()} in motion](demos/${demoFile(s)})`))
      i+=row.length
    }
  }
  return lines.join('\n')+'\n'
}

if (process.argv[1] && import.meta.url===pathToFileURL(process.argv[1]).href) {
  const readme=readFileSync('README.md','utf8')
  const updated=updateCatalogue(readme)
  if (updated!==readme) writeFileSync('README.md',updated)
  writeFileSync('docs/gallery.md',gallery())
}
