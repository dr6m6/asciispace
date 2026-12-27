// Feed the standalone scene protocol directly to the C renderer. The native
// menu apps do not need a JS runtime or a per-user copy of the scene catalog.
import {coats, encode, scenes} from '../scenes.mjs'

const groupOrder = ['Animals','Architecture','Classics','Nature','Ocean','Space']
const builtin = scenes.filter(s=>s.id!=='image')
const hamster = builtin.find(s=>s.id==='hamster')
const entries = groupOrder.flatMap(group=>builtin.filter(s=>s.group===group))
if (entries.length!==builtin.length) throw Error('Missing wallpaper menu group')
function preset(group,name,field,value,settings) {
  const values = [JSON.stringify(group),JSON.stringify(name),field,value,JSON.stringify(encode(settings))]
  console.log('    {'+values.join(', ')+'},')
}
for (const s of entries) preset(s.group,s.name,'SHAPE',s.shape,s.defaults)
coats.forEach(({name,...colors},index)=>{
  preset('Hamster coat',name,'COAT',index,{...hamster.defaults,...colors})
})
