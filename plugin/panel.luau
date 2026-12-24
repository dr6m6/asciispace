local scenes=require("./scenes.luau")
local state=noctalia.state
local s=table.clone(state.get("scene") or scenes.presets[1])
local opened=false
local imagePath=""
local pending=false
local function import(path)
    if pending then return end
    local dir=noctalia.pluginDataDir()
    local function failure(reason)
        noctalia.log("image import: "..reason)
        pending=false
        noctalia.notifyError("asciispace","нужен локальный файл png, jpg или webp и установленный ffmpeg")
    end
    if not path or path=="" then
        local outputs=noctalia.outputs()
        local first=outputs[1] and outputs[1].name or ""
        path=noctalia.wallpaperPath(noctalia.focusedOutputName() or "") or noctalia.wallpaperPath(first) or ""
    end
    path=noctalia.expandPath(path)
    local ext=path:lower():match("%.([^%.]+)$")
    if path:sub(1,1)~="/" or not ({png=true,jpg=true,jpeg=true,webp=true})[ext] or not noctalia.fileExists(path) then
        failure("no supported local image")
        return
    end
    pending=true
    local temp=dir.."/incoming.gray"
    local ok=noctalia.runAsync({"ffmpeg","-v","error","-nostdin","-y","-protocol_whitelist","file",
        "-f","image2","-pattern_type","none","-i",path,"-frames:v","1","-vf",
        "scale=210:156:force_original_aspect_ratio=decrease,scale=iw:ih*2/3,pad=320:120:(ow-iw)/2:(oh-ih)/2,format=gray",
        "-f","rawvideo",temp},function(result)
        local info=noctalia.fileInfo(temp)
        if result.exitCode~=0 or not info or info.size~=38400 or not noctalia.renameFile(temp,dir.."/image.gray") then
            failure("converter exit "..tostring(result.exitCode)..", bytes "..tostring(info and info.size))
            return
        end
        pending=false
        s.shape=7
        s.imageVersion=(s.imageVersion or 0)+1
        state.set("edit",table.clone(s))
    end)
    if not ok then failure("failed to start ffmpeg") end
end
local function edit(key,value)
    s[key]=value
    state.set("edit",table.clone(s))
end
local function button(text,action,selected)
    return ui.button({text=text,onClick=action,variant=if selected then "primary" else "outline",
        fontSize=13,controlSize="sm",flexGrow=1})
end
local function label(text)
    return ui.label({text=text,color="on_surface_variant",fontSize=13})
end
local function choices(key,names)
    local items={}
    for i,name in ipairs(names) do
        table.insert(items,button(name,function() edit(key,i) end,s[key]==i))
    end
    return ui.row({gap=5},items)
end
local function adjust(title,key,minimum,maximum,step,suffix)
    return ui.row({gap=10,align="center"},{
        ui.row({minWidth=94},{ui.label({text=title})}),
        ui.slider({min=minimum,max=maximum,step=step,value=s[key],flexGrow=1,
            onChange=function(v) edit(key,math.floor(tonumber(v)+.5)) end}),
        ui.row({minWidth=54,justify="end"},{ui.label({text=tostring(s[key])..suffix})}),
    })
end
local function render()
    if not opened then return end
    s=table.clone(state.get("scene") or s)
    local active=state.get("active")==true
    local presets={}
    for i,scene in ipairs(scenes.presets) do
        table.insert(presets,button(scene.name,function() state.set("edit",scene) end))
    end
    local favorite=state.get("saved")
    if favorite then table.insert(presets,button("моя",function() state.set("edit",favorite) end)) end
    table.insert(presets,ui.button({glyph="star",tooltip="сохранить в «моя»",controlSize="sm",
        onClick=function() state.set("store",s) end}))
    panel.render(ui.column({gap=11}, {
        ui.row({gap=12,align="center"},{
            ui.label({text="asciispace",fontSize=21,fontWeight="bold",flexGrow=1}),
            label(if active then "включено" else "выключено"),
            ui.toggle({checked=active,onChange=function(v) state.set("switch",v=="true") end}),
        }),
        ui.row({gap=6},presets),
        label("фигура"),
        choices("shape",scenes.names),
        ui.row({gap=8,align="center"},{
            ui.input({placeholder="путь к файлу или текущие обои",value=imagePath,
                controlSize="sm",flexGrow=1,onChange=function(v) imagePath=v end,onSubmit=import}),
            ui.button({text="в ascii",controlSize="sm",variant=if s.shape==7 then "primary" else "outline",onClick=function() import(imagePath) end}),
        }),
        label("свечение"),
        choices("color",scenes.colors),
        ui.row({gap=10,align="center"},{
            ui.button({text="фон  "..s.bg,glyph="palette",controlSize="sm",onClick=function()
                noctalia.openColorPicker(s.bg,function(hex) if hex then edit("bg",hex) end end)
            end}),
            ui.label({text="дыхание",flexGrow=1,textAlign="end"}),
            ui.toggle({checked=s.breathe,onChange=function(v) edit("breathe",v=="true") end}),
            ui.label({text="мерцание"}),
            ui.toggle({checked=s.shimmer,onChange=function(v) edit("shimmer",v=="true") end}),
        }),
        adjust("размер","size",40,100,2,"%"),
        adjust("снег","snow",0,160,2,""),
        adjust("скорость","speed",30,200,5,"%"),
        adjust("кадры/с","fps",5,30,1,""),
        ui.row({gap=8},{
            button(if s.snow>0 then "убрать снег" else "добавить снег",function() edit("snow",if s.snow>0 then 0 else 44) end),
            button("обычные обои",function()
                state.set("switch",false)
                panel.close()
                noctalia.runAsync({"noctalia","msg","panel-open","wallpaper"})
            end),
        }),
    }))
end
function onOpen() opened=true;render() end
function onClose() opened=false end
state.watch("scene",render)
state.watch("active",render)
state.watch("saved",render)
