local scenes = require("./scenes.luau")
local state = noctalia.state
local dir = noctalia.pluginDataDir()
local file = dir .. "/session.json"
local scene = scenes.presets[1]
local library = require("./library.luau")
local legacy=nil
local enabled, running, stopping = false, false, false
local hidden = {}

local function replace(path, text)
    return noctalia.writeFile(path .. ".tmp",text) and noctalia.renameFile(path .. ".tmp",path)
end
local function save()
    if not replace(file,noctalia.json.encode({scene=scene, enabled=enabled, favorite=legacy})) then
        noctalia.notifyError("asciispace","Could not save the scene")
    end
end
local function restore()
    for name in pairs(hidden) do noctalia.setWallpaperEnabled(name,true) end
    hidden={}
end
local function hide()
    for _,out in ipairs(noctalia.outputs()) do
        if hidden[out.name]==nil then
            hidden[out.name]=noctalia.wallpaperPath(out.name) or ""
            noctalia.setWallpaperEnabled(out.name,false)
        end
    end
end
local function quote(s)
    return "'" .. string.gsub(s,"'","'\\''") .. "'"
end
local function publish()
    state.set("scene",scene)
    state.set("active",enabled)
    noctalia.setUpdateInterval(if enabled then 1200 else 60000)
    save()
end
local function apply()
    if not enabled then
        restore()
        if running then
            stopping=true
            if not replace(dir.."/scene","off") then noctalia.removeFile(dir.."/scene") end
        end
        publish()
        return
    end
    if stopping then publish(); return end
    local text=string.format("%d %d %d %d %d %d %d %d %s %d %s %s %s %d",scene.shape-1,scene.color-1,scene.size,
        if scene.breathe then 1 else 0,if scene.shimmer then 1 else 0,scene.snow,scene.speed,scene.fps,scene.bg:sub(2),
        scene.detail or 3, scenes.ink(scene):sub(2), scenes.glow(scene):sub(2),
        scenes.snowColor(scene):sub(2), scenes.glowLevel(scene))
    if not replace(dir.."/scene",text) then
        enabled=false
        noctalia.notifyError("asciispace","Could not write settings")
        apply()
        return
    end
    if not running then
        local cmd=quote(noctalia.pluginDir().."/asciispace").." "..quote(dir).." ; echo exited"
        running=noctalia.runStream(cmd,function(line)
            if line=="ready" and enabled and not stopping then hide() end
            if line=="exited" then
                running=false
                restore()
                if stopping then
                    stopping=false
                    if enabled then apply() end
                elseif enabled then
                    enabled=false
                    publish()
                    noctalia.notifyError("asciispace","Renderer stopped. Restored the system wallpaper.")
                end
            end
        end)
        if not running then
            enabled=false
            noctalia.notifyError("asciispace","Could not start the renderer")
        end
    end
    publish()
end

state.watch("switch",function(value)
    if type(value)=="boolean" and enabled~=value then enabled=value; apply() end
end)
state.watch("edit",function(value)
    if scenes.valid(value) then scene=value; apply() end
end)
state.watch("store",function(value)
    if type(value)=="table" then library.add(value.name,value.scene) end
end)
state.watch("remove",library.remove)
state.watch("restore",library.restore)
state.watch("load",function(id)
    local value=library.load(id)
    if scenes.valid(value) then scene=value; apply() end
end)
function onIpc(event,payload)
    if event=="toggle" then enabled=not enabled
    elseif event=="on" then enabled=true
    elseif event=="off" then enabled=false
    elseif event=="preset" and scenes.presets[tonumber(payload)] then scene=scenes.presets[tonumber(payload)]
    else return end
    apply()
end
function update()
    if not enabled or stopping then return end
    for _,out in ipairs(noctalia.outputs()) do
        local before=hidden[out.name]
        if before~=nil and before~=(noctalia.wallpaperPath(out.name) or "") then
            enabled=false
            apply()
            return
        end
    end
end
function onOutputsChanged()
    if enabled and next(hidden)~=nil then hide() end
end
function onExit(_,reason)
    if reason=="disable" or reason=="uninstall" then enabled=false;save() end
    restore()
    replace(dir.."/scene","off")
end

local data=noctalia.readFile(file)
if data then
    local ok,s=pcall(noctalia.json.decode,data)
    if ok and type(s)=="table" then
        if scenes.valid(s.scene) then
            scene=s.scene
            enabled=s.enabled==true
        end
        if scenes.valid(s.favorite) then legacy=s.favorite end
    end
end
if library.init(legacy) then legacy=nil end
apply()
