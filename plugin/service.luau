local scenes = require("./scenes.luau")
local state = noctalia.state
local dir = noctalia.pluginDataDir()
local file = dir .. "/session.json"
local scene = scenes.presets[1]
local library = require("./library.luau")
local legacy=nil
local enabled, running, stopping = false, false, false
local wallpapers = {}
local native = noctalia.layer~=nil and noctalia.getConfig("native_layer")==true
local shown=false
local layerStart,layout=0,""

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
    if shown then
        shown=false
        noctalia.layer.hide("background")
        running=false
    end
    if backdrop then noctalia.removeFile(backdrop) end
    setBackdrop(nil)
    wallpapers={}
end
local function remember(output)
    for _,out in ipairs(noctalia.outputs()) do
        if (not output or output==out.name) and wallpapers[out.name]==nil then
            wallpapers[out.name]=noctalia.wallpaperPath(out.name) or ""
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

local function outputs()
    local names={}
    for _,out in ipairs(noctalia.outputs()) do
        table.insert(names,out.name.."@"..out.width.."x"..out.height)
    end
    return table.concat(names,";")
end
local function showLayer()
    layerStart,layout=os.clock(),outputs()
    shown,running=true,true
    noctalia.layer.hide("background")
    noctalia.layer.show("background")
end

-- The orbit has its own clock so a paused observation stays at the same
-- UTC instant, even with shimmer running or the desktop switched off.
local orbit
local function orbitClock(restart)
    if scene.shape~=scenes.jupiter then orbit=nil;return end
    local t=os.clock()
    if restart or not orbit or orbit.date~=scene.orbitDate then
        local epoch=if scene.orbitDate=="now" then os.time() else scenes.utc(scene.orbitDate) or 0
        local saved=not orbit and not restart and not scene.motion and scene.hold
        orbit={date=scene.orbitDate,epoch=if saved then saved.epoch else epoch,
            phase=if saved then saved.phase else 0}
    else
        orbit.phase+=(t-orbit.at)*orbit.rate
    end
    orbit.at=t
    orbit.rate=if scene.motion then (scene.motionSpeed or scene.speed)/100 else 0
    -- Store the paused instant with the template, never the running clock
    -- or the monotonic timestamp from this particular boot.
    scene=table.clone(scene)
    scene.hold=if scene.motion then nil else {epoch=orbit.epoch,phase=orbit.phase}
    state.set("orbitClock",table.clone(orbit))
end
local function apply(startup,restart)
    orbitClock(restart)
    if not enabled then
        if running then
            stopping=not shown
            if not replace(dir.."/scene","off") then noctalia.removeFile(dir.."/scene") end
        end
        restore()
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
    if native and not shown then
        showLayer()
    elseif not running then
        -- During startup the shell still has to map its own background.
        -- Map ours last so disabling the plugin always reveals that surface.
        local defer=if startup then "sleep 0.65; " else ""
        local cmd=defer..quote(noctalia.pluginDir().."/asciispace").." "..quote(dir).." ; echo exited"
        running=noctalia.runStream(cmd,function(line)
            local path=line:match("^backdrop (/.*%.bmp)$")
            if path and enabled and not stopping then setBackdrop(path) end
            if line=="ready" and enabled and not stopping then remember() end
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

state.watch("layerStatus",function(event)
    if not shown or type(event)~="table" or (event.started or 0)<layerStart then return end
    if event.status=="ready" then
        if type(event.path)=="string" and event.path:match("^/[^%c]+/asciispace%-lock%-%w+%.bmp$") then
            setBackdrop(event.path)
        end
        remember(event.output)
    elseif event.status=="failed" then
        enabled=false
        apply()
        noctalia.notifyError("asciispace","Background layer stopped. Restored the system wallpaper.")
    end
end)
state.watch("switch",function(value)
    if type(value)=="boolean" and enabled~=value then enabled=value; apply() end
end)
state.watch("edit",function(value)
    if scenes.valid(value) then scene=value; apply() end
end)
state.watch("restartOrbit",function()
    if scene.shape==scenes.jupiter then apply(false,true) end
end)
state.watch("store",function(value)
    if type(value)=="table" then library.add(value.name,value.scene) end
end)
state.watch("remove",library.remove)
state.watch("restore",library.restore)
state.watch("load",function(id)
    local value=library.load(id)
    if scenes.valid(value) then orbit=nil;scene=value;apply() end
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
        local before=wallpapers[out.name]
        if before~=nil and before~=(noctalia.wallpaperPath(out.name) or "") then
            enabled=false
            apply()
            return
        end
    end
end
function onOutputsChanged()
    if not enabled then return end
    if shown and layout~=outputs() then
        -- A retained layer runtime can have stale geometry or lose the primary mirror.
        restore()
        showLayer()
    elseif not shown and next(wallpapers)~=nil then
        remember()
    end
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
        s.scene=scenes.restore(s.scene)
        s.favorite=scenes.restore(s.favorite)
        if scenes.valid(s.scene) then
            scene=s.scene
            enabled=s.enabled==true
        end
        if scenes.valid(s.favorite) then legacy=s.favorite end
    end
end
if library.init(legacy) then legacy=nil end
apply(true)
