local scenes = {jupiter=26}
-- Stable one-based IDs, including the image slot at 7. Removed shapes
-- leave gaps so existing templates always select the same drawing.
scenes.names = {"Rift", "Moth", "Star", "Quill", "Moon", "Thorn", "Image",
    "Luna", "Saturn", "Jelly", "Bloom", [13]="Tide", [14]="Abyss", [16]="Eclipse", [17]="Galaxy",
    [21]="Aurora", [22]="Sakura", [23]="Manta", [24]="Eye", [25]="Peaks", [26]="Jupiter"}
scenes.motions = {"Split","Flap wings","Spin","Bend","Orbit","Unfurl",
    [8]="Rotate",[9]="Orbit",[10]="Swim",[11]="Open petals",[13]="Ripples",
    [14]="Swirl",[16]="Move shadow",[17]="Revolve",[21]="Drift",
    [22]="Fall",[23]="Glide",[24]="Blink",[25]="Move fog",[26]="Orbit"}
local retired={[12]=true,[15]=true,[18]=true,[19]=true,[20]=true}
function scenes.restore(s)
    if type(s)=="table" and retired[s.shape] then
        local copy=table.clone(s)
        copy.shape=8
        return copy
    end
    return s
end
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
    {name="Triple transit",shape=scenes.jupiter,color=5,size=100,detail=2,breathe=false,shimmer=false,
        snow=0,speed=100,fps=24,bg="#05070F",ink="#FEDEA5",glow="#A15549",motion=true,motionSpeed=100},
}
local function hex(s)
    return type(s)=="string" and string.match(s,"^#%x%x%x%x%x%x$")~=nil
end
scenes.hex=hex
function scenes.utc(date)
    if type(date)~="string" then return end
    local y,m,d,h,n=date:match("^(20%d%d)%-(%d%d)%-(%d%d) (%d%d):(%d%d)$")
    if not y then return end
    local epoch=os.time({year=tonumber(y),month=tonumber(m),day=tonumber(d),
        hour=tonumber(h),min=tonumber(n),sec=0})
    if epoch and os.date("!%Y-%m-%d %H:%M",epoch)==date then return epoch end
end
function scenes.wide(s)
    return if s.wide~=nil then s.wide else s.orbitDate=="now"
end
function scenes.encode(s)
    local line=string.format("%d %d %d %d %d %d %d %d %s %d %s %s %s %d %d %d %d",
        s.shape-1,s.color-1,s.size,if s.breathe then 1 else 0,if s.shimmer then 1 else 0,
        s.snow,s.speed,s.fps,s.bg:sub(2),s.detail or 3,scenes.ink(s):sub(2),scenes.glow(s):sub(2),
        scenes.snowColor(s):sub(2),scenes.glowLevel(s),if s.invert then 1 else 0,
        if s.motion then 1 else 0,s.motionSpeed or s.speed)
    if s.shape==scenes.jupiter then
        local clock=noctalia.state.get("orbitClock")
        line..=string.format(" %.0f %d %.9f %.9f",clock.epoch,if scenes.wide(s) then 1 else 0,clock.at,clock.phase)
    end
    return line
end
function scenes.valid(s)
    local function between(x,a,b)
        return type(x)=="number" and x%1==0 and x>=a and x<=b
    end
    return type(s)=="table" and scenes.names[s.shape]~=nil and between(s.color,1,6)
        and between(s.size,25,200) and between(s.snow,0,240)
        and between(s.speed,1,200) and between(s.fps,4,120)
        and type(s.shimmer)=="boolean" and type(s.breathe)=="boolean"
        and hex(s.bg) and (s.ink==nil or hex(s.ink)) and (s.glow==nil or hex(s.glow))
        and (s.snowColor==nil or hex(s.snowColor))
        and (s.glowLevel==nil or between(s.glowLevel,0,200))
        and (s.invert==nil or type(s.invert)=="boolean")
        and (s.motion==nil or type(s.motion)=="boolean")
        and (s.motionSpeed==nil or between(s.motionSpeed,1,200))
        and (s.detail==nil or between(s.detail,1,4))
        and (s.wide==nil or type(s.wide)=="boolean")
        and (s.hold==nil or (type(s.hold)=="table" and type(s.hold.phase)=="number"
            and s.hold.phase>=0 and s.hold.phase<1e10
            and (s.hold.epoch==0 or between(s.hold.epoch,946684800,4102444799))))
        and (s.orbitDate==nil or s.orbitDate=="now" or scenes.utc(s.orbitDate)~=nil)
end
return scenes
