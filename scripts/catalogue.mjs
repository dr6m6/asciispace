import {readFileSync, writeFileSync} from 'node:fs'
import {pathToFileURL} from 'node:url'
import {scenes} from '../desktop/scenes.mjs'

const start='<!-- scenes:start -->', end='<!-- scenes:end -->'

export function updateCatalogue(readme, entries=scenes) {
  const before=readme.split(start)
  const after=readme.split(end)
  if(before.length!==2 || after.length!==2 || before[0].includes(end))
    throw new Error('Expected one scenes block in README.md')
  const builtins=entries.filter(s=>s.id!=='image')
  const groups=Object.groupBy(builtins,s=>s.group.toLowerCase())
  const rows=Object.entries(groups).map(([group,items])=>
    `| [${group}](#${group}) · ${items.length} | ${items.map(s=>s.name.toLowerCase()).join(', ')} |`)
  const block=[
    start,'<details>',`<summary>browse all ${builtins.length} animated scenes</summary>`,'',
    '| collection | scenes |','| --- | --- |',...rows,'','</details>',end,
  ]
  return before[0]+block.join(readme.includes('\r\n')?'\r\n':'\n')+after[1]
}

if (process.argv[1] && import.meta.url===pathToFileURL(process.argv[1]).href) {
  const readme=readFileSync('README.md','utf8')
  const updated=updateCatalogue(readme)
  if (updated!==readme) writeFileSync('README.md',updated)
}
