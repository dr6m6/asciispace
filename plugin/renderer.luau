-- Local installs include the Wayland executable. The community package
-- depends on a separate pixel producer and uses only Noctalia surfaces.
local path=noctalia.pluginDir().."/asciispace"
local bundled=noctalia.fileExists(path)
return {bundled=bundled,binary=if bundled then path else "asciispace-render"}
