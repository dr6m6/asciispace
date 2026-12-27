import {bounds, scenes, encode, orbitSpeeds} from '../desktop/scenes.mjs'

const examples = []
for (const {defaults, controls} of scenes) {
  function add(scene) {
    examples.push({scene, line:encode(scene,{at:42,utc:1422083400})})
  }
  add(defaults)
  for (const i of [0,1]) {
    const scene = {...defaults}
    for (const [k,v] of Object.entries(scene)) {
      if (typeof v==='boolean') scene[k] = !v
      if (typeof v==='string' && k!=='id') scene[k]='#a123Ef'
      if (bounds[k]) scene[k] = bounds[k][i]
    }
    for (const {key,min,max} of controls) scene[key] = i ? max : min
    if (scene.orbitSpeed) scene.orbitSpeed=orbitSpeeds.at(-1)
    add(scene)
  }
}
console.log(JSON.stringify(examples))
