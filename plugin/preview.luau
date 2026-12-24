local scenes=require("./scenes.luau")
local preview={crop=false}
local path,previous
local frame,refresh
local width,height=1920,1080
local busy=false
local elapsed,last=0,-1000
local motion,snow=0,0
local dir=noctalia.pluginDataDir()
local binary=noctalia.pluginDir().."/asciispace"

-- Only one render in flight. Drop intermediate slider positions, never the last.
local function request()
    if busy or not refresh or not frame then return end
    local args={binary,"--preview",dir,frame,tostring(width),tostring(height),
        if preview.crop then "1" else "0",tostring(motion),tostring(snow)}
    frame=nil
    busy=true
    last=elapsed
    local ok=noctalia.runAsync(args,function(result)
        busy=false
        local nextPath=result.stdout:match("^(/[^\n]+%.bmp)\n?$")
        if result.exitCode==0 and nextPath then
            if refresh then
                preview.failed=false
                if previous then noctalia.removeFile(previous) end
                previous,path=path,nextPath
                refresh()
            else
                noctalia.removeFile(nextPath)
            end
        else
            preview.failed=true
            if refresh then refresh() end
        end
        request()
    end)
    if not ok then busy=false;preview.failed=true end
end
function preview.start(render)
    refresh=render
    preview.failed=false
    for _,out in ipairs(noctalia.outputs()) do
        if out.focused or out.name==noctalia.focusedOutputName() then
            width,height=out.width,out.height
            break
        end
    end
end
function preview.change(s)
    if not refresh then return end
    frame=scenes.encode(s)
    preview.failed=false
    panel.setNeedsFrameTick(s.breathe or s.shimmer or s.snow>0 or (s.shape~=7 and s.motion==true))
    request()
end
function preview.tick(s,delta)
    elapsed+=delta
    motion+=delta*s.motionSpeed/100000
    snow+=delta*s.speed/100000
    if not busy and not preview.failed and elapsed-last>=1000/math.min(s.fps,10) then
        frame=scenes.encode(s)
        request()
    end
end
function preview.stop()
    refresh=nil
    frame=nil
    panel.setNeedsFrameTick(false)
    if path then noctalia.removeFile(path);path=nil end
    if previous then noctalia.removeFile(previous);previous=nil end
end
function preview.view()
    if path and not preview.failed then
        return ui.image({path=path,width=400,height=225,fit="contain",radius=6})
    end
    return ui.row({width=400,height=225,align="center",justify="center"},{
        ui.label({text=if preview.failed then "Preview unavailable" else "Rendering…"}),
    })
end
return preview
