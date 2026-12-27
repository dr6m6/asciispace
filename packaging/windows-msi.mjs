// The Windows runner includes WiX 3. Stage the same directory that passed
// --smoke. Keep the product family and per-user location across upgrades.
import {readdirSync,readFileSync} from 'node:fs'
import {join} from 'node:path'
import {randomUUID} from 'node:crypto'

const version=readFileSync('VERSION','utf8').trim()
if(!/^\d+\.\d+\.\d+$/.test(version)) throw Error('Invalid VERSION')
const xml=s=>s.replaceAll('&','&amp;').replaceAll('"','&quot;').replaceAll('<','&lt;')
let n=0
const components=[]
function tree(dir,relative='') {
  const id='Files'+n++
  const entries=readdirSync(dir,{withFileTypes:true})
  const files=entries.filter(e=>e.isFile())
  const children=entries.filter(e=>e.isDirectory())
  if(files.length+children.length!==entries.length) throw Error('Unexpected package entry in '+dir)
  components.push(id)
  const blocks=[`<Component Id="${id}" Guid="${randomUUID()}" Win64="yes">
    <RegistryValue Root="HKCU" Key="Software\\dr6m6\\asciispace\\Installer" Name="${xml(relative)||'root'}" Type="string" Value="[ProductCode]" KeyPath="yes"/>
    <RemoveFolder Id="Remove${id}" On="uninstall"/>`]
  for(const entry of files) {
    const file=entry.name==='asciispace.exe'?'Studio':'File'+n++
    blocks.push(`<File Id="${file}" Source="${xml(join(dir,entry.name))}"/>`)
  }
  blocks.push('</Component>')
  for(const {name} of children) {
    blocks.push(`<Directory Id="Dir${n++}" Name="${xml(name)}">`,
      tree(join(dir,name),join(relative,name)),'</Directory>')
  }
  return blocks.join('\n')
}
const contents=tree(process.argv[2])
console.log(`<?xml version="1.0" encoding="utf-8"?>
<Wix xmlns="http://schemas.microsoft.com/wix/2006/wi">
  <Product Id="*" Name="asciispace" Manufacturer="dr6m6" Language="1033" Version="${version}"
      UpgradeCode="F51E42CD-EAD2-4827-9EF0-833EADCF36FB">
    <Package InstallerVersion="500" Compressed="yes" InstallScope="perUser" InstallPrivileges="limited"/>
    <MajorUpgrade DowngradeErrorMessage="A newer version of asciispace is already installed."/>
    <MediaTemplate EmbedCab="yes"/>
    <Directory Id="TARGETDIR" Name="SourceDir">
      <Directory Id="LocalAppDataFolder">
        <Directory Id="INSTALLDIR" Name="asciispace-studio">
          ${contents}
        </Directory>
      </Directory>
      <Directory Id="ProgramMenuFolder">
        <Component Id="StartMenu" Guid="16EF7988-999E-47D9-8305-B4B6419A14B2" Win64="yes">
          <Shortcut Id="LaunchStudio" Name="asciispace" Target="[#Studio]" WorkingDirectory="INSTALLDIR"/>
          <RegistryValue Root="HKCU" Key="Software\\dr6m6\\asciispace\\Installer" Name="Shortcut" Type="integer" Value="1" KeyPath="yes"/>
        </Component>
      </Directory>
    </Directory>
    <Feature Id="StudioFiles" Title="asciispace" Level="1">
      <ComponentRef Id="StartMenu"/>
      ${components.map(id=>`<ComponentRef Id="${id}"/>`).join('\n      ')}
    </Feature>
  </Product>
</Wix>`)
