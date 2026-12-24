local scenes = {}
scenes.names = {"Rift", "Moth", "Star", "Quill", "Moon", "Thorn"}
scenes.details = {"Coarse","Classic","Fine","Ultra"}
-- The original palette indices remain readable in saved scenes.
local inks = {"#FFDEE6","#DBF5FF","#D6FFDB","#F8E6FF","#FFF1C7","#F4F7FF"}
local glows = {"#86182C","#226AD2","#19AA66","#8136DC","#DE530C","#7181A0"}
function scenes.ink(s) return s.ink or inks[s.color] end
function scenes.glow(s) return s.glow or glows[s.color] end
function scenes.snowColor(s) return s.snowColor or "#F4F7FF" end
function scenes.glowLevel(s) return s.glowLevel or 100 end
scenes.presets = {
    {name="Frost", shape=1, color=6, size=94, breathe=true, shimmer=true, snow=44, speed=80, fps=15, bg="#020308"},
    {name="Dusk", shape=2, color=4, size=82, breathe=true, shimmer=true, snow=18, speed=60, fps=12, bg="#090410"},
    {name="Eclipse", shape=5, color=1, size=90, breathe=false, shimmer=true, snow=0, speed=100, fps=10, bg="#060103"},
}
local function hex(s)
    return type(s)=="string" and string.match(s,"^#%x%x%x%x%x%x$")~=nil
end
scenes.hex=hex
function scenes.encode(s)
    return string.format("%d %d %d %d %d %d %d %d %s %d %s %s %s %d %d %d %d",
        s.shape-1,s.color-1,s.size,if s.breathe then 1 else 0,if s.shimmer then 1 else 0,
        s.snow,s.speed,s.fps,s.bg:sub(2),s.detail or 3,scenes.ink(s):sub(2),scenes.glow(s):sub(2),
        scenes.snowColor(s):sub(2),scenes.glowLevel(s),if s.invert then 1 else 0,
        if s.motion then 1 else 0,s.motionSpeed or s.speed)
end
function scenes.valid(s)
    local function between(x,a,b)
        return type(x)=="number" and x%1==0 and x>=a and x<=b
    end
    return type(s)=="table" and between(s.shape,1,7) and between(s.color,1,6)
        and between(s.size,25,if s.shape==7 then 200 else 100) and between(s.snow,0,240)
        and between(s.speed,25,200) and between(s.fps,4,120)
        and type(s.shimmer)=="boolean" and type(s.breathe)=="boolean"
        and hex(s.bg) and (s.ink==nil or hex(s.ink)) and (s.glow==nil or hex(s.glow))
        and (s.snowColor==nil or hex(s.snowColor))
        and (s.glowLevel==nil or between(s.glowLevel,0,200))
        and (s.invert==nil or type(s.invert)=="boolean")
        and (s.motion==nil or type(s.motion)=="boolean")
        and (s.motionSpeed==nil or between(s.motionSpeed,25,200))
        and (s.detail==nil or between(s.detail,1,4))
end
return scenes
