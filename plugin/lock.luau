-- Noctalia owns the lock surface, input and widget lifetime. Only supply pixels.
local function quote(s)
    return "'" .. string.gsub(s,"'","'\\''") .. "'"
end

local monitor=noctalia.getConfig("monitor") or ""
local lift=tonumber(noctalia.getConfig("raise_shape")) or 0
local width,height=1920,1080
for _,out in ipairs(noctalia.outputs()) do
    if out.width>0 and out.height>0 then
        width,height=out.width,out.height
        if out.name==monitor or (monitor=="" and out.focused) then break end
    end
end
local command=table.concat({"exec",quote(noctalia.pluginDir().."/asciispace"),"--lock",
    quote(noctalia.pluginDataDir()),tostring(width),tostring(height),tostring(lift)}," ")
local state=noctalia.state
local started=false
local lastHeight
local function clear()
    lastHeight=nil
    desktopWidget.render(ui.column({},{}))
end
local function frame(line)
    if line=="off" then clear();return end
    local path,heightFraction=line:match("^(/proc/%d+/fd/%d+) ([%d.]+)$")
    if path and state.get("active")==true then
        lastHeight=heightFraction
        desktopWidget.render(ui.image({path=path,width=width,height=height,fit="contain"}))
    end
end

function onExit()
    if lastHeight then noctalia.writeFile(noctalia.pluginDataDir().."/return",lastHeight) end
end

-- A scene file can outlive a service crash. Only display an active session.
local function sync(active)
    if active~=true then
        clear()
    elseif not started then
        started=noctalia.runStream(command,frame)
    end
end
state.watch("active",sync)
sync(state.get("active"))
