local scenes = {}
scenes.names = {"излом", "мотылёк", "звезда", "перо", "месяц", "шип"}
scenes.colors = {"вино", "лёд", "нефрит", "сирень", "янтарь", "серебро"}
scenes.presets = {
    {name="иней", shape=1, color=6, size=94, breathe=true, shimmer=true, snow=44, speed=80, fps=15, bg="#020308"},
    {name="сумерки", shape=2, color=4, size=82, breathe=true, shimmer=true, snow=18, speed=60, fps=12, bg="#090410"},
    {name="затмение", shape=5, color=1, size=90, breathe=false, shimmer=true, snow=0, speed=100, fps=10, bg="#060103"},
}
function scenes.valid(s)
    local function between(x,a,b)
        return type(x)=="number" and x%1==0 and x>=a and x<=b
    end
    return type(s)=="table" and between(s.shape,1,7) and between(s.color,1,6)
        and between(s.size,40,100) and between(s.snow,0,240)
        and between(s.speed,25,200) and between(s.fps,4,120)
        and type(s.shimmer)=="boolean" and type(s.breathe)=="boolean"
        and type(s.bg)=="string" and string.match(s.bg,"^#%x%x%x%x%x%x$")~=nil
end
return scenes
