local scenes = {jupiter=26}
-- Stable one-based IDs, including the image slot at 7. Removed shapes
-- leave gaps so existing templates always select the same drawing.
scenes.names = {"Rift", "Moth", "Star", "Quill", "Moon", "Thorn", "Image",
    "Luna", "Saturn", "Jelly", "Bloom", [13]="Tide", [14]="Abyss", [16]="Eclipse", [17]="Galaxy",
    [21]="Aurora", [22]="Sakura", [23]="Manta", [24]="Eye", [25]="Peaks", [26]="Jupiter"}
scenes.motions = {"Split","Flap wings","Spin","Bend","Orbit","Unfurl",
    [8]="Rotate",[9]="Orbit",[10]="Swim",[11]="Open petals",[13]="Ripples",
    [14]="Swirl",[16]="Move shadow",[17]="Revolve",[21]="Drift",
    [22]="Fall",[23]="Glide",[24]="Blink",[25]="Move fog"}
local retired={[12]=true,[15]=true,[18]=true,[19]=true,[20]=true}
function scenes.restore(s)
    if type(s)~="table" then return s end
    if retired[s.shape] or s.breathe~=nil or s.wide~=nil or s.orbitDate~=nil or s.hold~=nil or s.name=="Triple transit" then
        local copy=table.clone(s)
        if retired[s.shape] then copy.shape=8 end
        copy.breathe=nil
        copy.wide=nil
        if copy.name=="Triple transit" then copy.name="Jupiter" end
        copy.orbitDate=nil
        copy.hold=nil
        return copy
    end
    return s
end
scenes.orbitSpeeds={1,5,10,30,60,120,300,600,1200,1800,3600}
scenes.details = {"Coarse","Classic","Fine","Ultra"}
-- The original palette indices remain readable in saved scenes.
local inks = {"#FFDEE6","#DBF5FF","#D6FFDB","#F8E6FF","#FFF1C7","#F4F7FF"}
local glows = {"#86182C","#226AD2","#19AA66","#8136DC","#DE530C","#7181A0"}
function scenes.ink(s) return s.ink or inks[s.color] end
function scenes.glow(s) return s.glow or glows[s.color] end
function scenes.moonColor(s) return s.moonColor or scenes.ink(s) end
function scenes.starColor(s) return s.starColor or scenes.ink(s) end
scenes.seasons={"Snow","Petals","Seeds","Leaves"}
scenes.seasonKeys={"snowColor","petalColor","seedColor","leafColor"}
local tints={"#F4F7FF","#FFAACA","#F5EDBD","#FF9834"}
function scenes.fallColor(s)
    local season=s.season or 1
    return s[scenes.seasonKeys[season]] or tints[season]
end
function scenes.glowLevel(s) return s.glowLevel or 100 end
scenes.presets = {
    {name="Frost", shape=1, color=6, size=94, shimmer=true, snow=44, speed=80, fps=15, bg="#020308"},
    {name="Dusk", shape=2, color=4, size=82, shimmer=true, snow=18, speed=60, fps=12, bg="#090410"},
    {name="Eclipse", shape=5, color=1, size=90, shimmer=true, snow=0, speed=100, fps=10, bg="#060103"},
    {name="Jupiter",shape=scenes.jupiter,color=5,size=100,detail=2,shimmer=false,
        snow=0,speed=100,fps=24,bg="#05070F",ink="#FEDEA5",glow="#A15549",motion=true,motionSpeed=100},
}
local function hex(s)
    return type(s)=="string" and string.match(s,"^#%x%x%x%x%x%x$")~=nil
end
scenes.hex=hex
function scenes.encode(s)
    local line=string.format("%d %d %d %d %d %d %d %d %s %d %s %s %s %d %d %d %d",
        s.shape-1,s.color-1,s.size,if (s.season or 1)==1 then 0 else s.season,if s.shimmer then 1 else 0,
        s.snow,s.speed,s.fps,s.bg:sub(2),s.detail or 3,scenes.ink(s):sub(2),scenes.glow(s):sub(2),
        scenes.fallColor(s):sub(2),scenes.glowLevel(s),if s.invert then 1 else 0,
        if s.motion then 1 else 0,s.motionSpeed or s.speed)
    if s.shape==scenes.jupiter then
        -- Bit 0 keeps the wide framing for readers of the old format.
        local sky=1+(if s.starTwinkle~=false then 2 else 0)+(if s.starDrift~=false then 4 else 0)
        line..=string.format(" %d %d %d %s %s",sky,
            if s.moons==false then 0 else 1,if s.stars==false then 0 else s.starCount or 220,
            scenes.moonColor(s):sub(2),scenes.starColor(s):sub(2))
        if (s.orbitSpeed or 1)>1 then
            local orbit=noctalia.state.get("orbitClock")
            line..=string.format(" %d %.9f %.6f",s.orbitSpeed,orbit.at,orbit.utc)
        end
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
        and type(s.shimmer)=="boolean"
        and hex(s.bg) and (s.ink==nil or hex(s.ink)) and (s.glow==nil or hex(s.glow))
        and (s.season==nil or between(s.season,1,#scenes.seasons))
        and (s.petalColor==nil or hex(s.petalColor))
        and (s.seedColor==nil or hex(s.seedColor))
        and (s.leafColor==nil or hex(s.leafColor))
        and (s.snowColor==nil or hex(s.snowColor))
        and (s.glowLevel==nil or between(s.glowLevel,0,200))
        and (s.invert==nil or type(s.invert)=="boolean")
        and (s.motion==nil or type(s.motion)=="boolean")
        and (s.motionSpeed==nil or between(s.motionSpeed,1,200))
        and (s.detail==nil or between(s.detail,1,4))
        and (s.orbitSpeed==nil or table.find(scenes.orbitSpeeds,s.orbitSpeed)~=nil)
        and (s.moons==nil or type(s.moons)=="boolean")
        and (s.stars==nil or type(s.stars)=="boolean")
        and (s.starTwinkle==nil or type(s.starTwinkle)=="boolean")
        and (s.starDrift==nil or type(s.starDrift)=="boolean")
        and (s.starCount==nil or between(s.starCount,1,600))
        and (s.moonColor==nil or hex(s.moonColor))
        and (s.starColor==nil or hex(s.starColor))
end
return scenes
