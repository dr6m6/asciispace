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
-- Only manage the optional include inside our own data directory.
local lockConfig=dir.."/lockscreen.toml"
local backdrop
local function setBackdrop(path)
    if not noctalia.fileExists(lockConfig) then return end
    local text=if path then [[
[lockscreen]
transition = []
blurred_desktop = false
blur_intensity = 0.0
tint_intensity = 0.0
wallpaper = ]]..noctalia.json.encode(path)..'\n' else ""
    if noctalia.readFile(lockConfig)~=text and not replace(lockConfig,text) then
        noctalia.notifyError("asciispace","Could not update the lock screen background")
    end
    backdrop=path
end
local function restore()
    if backdrop then noctalia.removeFile(backdrop) end
    setBackdrop(nil)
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
-- Both processes need the same phase even when the lock widget starts
-- hours later or the user has changed either speed in the meantime.
local at,motion,snow,motionSpeed,snowSpeed=0,0,0,0,0
local function timedScene()
    local t=os.clock()
    if running then
        motion+=(t-at)*motionSpeed/100
        snow+=(t-at)*snowSpeed/100
    else
        motion,snow=0,0
    end
    at,motionSpeed,snowSpeed=t,scene.motionSpeed or scene.speed,scene.speed
    return scenes.encode(scene)..string.format("\nclock %.9f %.9f %.9f",at,motion,snow)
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
    local text=timedScene()
    if not replace(dir.."/scene",text) then
        enabled=false
        noctalia.notifyError("asciispace","Could not write settings")
        apply()
        return
    end
    if not running then
        local cmd=quote(noctalia.pluginDir().."/asciispace").." "..quote(dir).." ; echo exited"
        running=noctalia.runStream(cmd,function(line)
            local path=line:match("^backdrop (/.*%.bmp)$")
            if path and enabled and not stopping then setBackdrop(path) end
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
