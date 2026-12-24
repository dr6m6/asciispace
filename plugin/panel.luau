local scenes=require("./scenes.luau")
local state=noctalia.state
local s=table.clone(state.get("scene") or scenes.presets[1])
local opened=false
local files=require("./files.luau")
local selecting=false
local render
local function wallpaper()
    local outputs=noctalia.outputs()
    local first=outputs[1] and outputs[1].name or ""
    return noctalia.wallpaperPath(noctalia.focusedOutputName() or "") or noctalia.wallpaperPath(first) or ""
end
local pending=false
local function import(path)
    if pending then return end
    local dir=noctalia.pluginDataDir()
    local function failure(reason)
        noctalia.log("image import: "..reason)
        pending=false
        render()
        noctalia.notifyError("asciispace","Could not import image. Check the file and FFmpeg installation.")
    end
    path=noctalia.expandPath(path)
    if path:sub(1,1)~="/" or not files.supported(path) or not noctalia.fileExists(path) then
        failure("no supported local image")
        return
    end
    pending=true
    local temp=dir.."/incoming.gray"
    local ok=noctalia.runAsync({"ffmpeg","-v","error","-nostdin","-y","-protocol_whitelist","file",
        "-f","image2","-pattern_type","none","-i",path,"-frames:v","1","-vf",
        "scale=1280:720:force_original_aspect_ratio=decrease:flags=lanczos,format=gray",
        "-c:v","pgm","-f","image2","-update","1",temp},function(result)
        local info=noctalia.fileInfo(temp)
        if result.exitCode~=0 or not info or info.size<12 or info.size>921632 or not noctalia.renameFile(temp,dir.."/image.gray") then
            failure("converter exit "..tostring(result.exitCode)..", bytes "..tostring(info and info.size))
            return
        end
        pending=false
        selecting=false
        s.shape=7
        s.size=100
        s.detail=s.detail or 3
        s.imageVersion=(s.imageVersion or 0)+1
        state.set("edit",table.clone(s))
    end)
    if not ok then failure("failed to start ffmpeg") end
end
local function edit(key,value)
    if key=="shape" then s.size=math.min(s.size,100) end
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
    return ui.row({gap=5,flexGrow=1},items)
end
local function adjust(title,key,minimum,maximum,step,suffix)
    return ui.row({gap=10,align="center"},{
        ui.row({minWidth=94},{ui.label({text=title})}),
        ui.slider({min=minimum,max=maximum,step=step,value=s[key],flexGrow=1,
            onChange=function(v) edit(key,math.floor(tonumber(v)+.5)) end}),
        ui.row({minWidth=54,justify="end"},{ui.label({text=tostring(s[key])..suffix})}),
    })
end
local browsing=false
local confirm=nil
local draft=""
local revision=0
local page=1
local perPage=5
local function browse(value)
    page=1
    selecting=false
    browsing=value
    confirm=nil
    render()
end
local function choose(id)
    state.set("load",id)
    browse(false)
end
local function saveTemplate()
    state.set("store",{name=draft,scene=s})
    draft=""
    revision+=1
    page=1
    confirm=nil
    render()
end
local function catalog(lib)
    local rows={}
    local pages=math.max(1,math.ceil(#lib.items/perPage))
    page=math.min(page,pages)
    for i=(page-1)*perPage+1,math.min(#lib.items,page*perPage) do
        local item=lib.items[i]
        local scene=item.scene
        local desc=(scenes.names[scene.shape] or "Image").." · "..scenes.ink(scene).." · "..scene.fps.." fps"
        local buttons={
            ui.column({gap=3,flexGrow=1},{
                ui.label({text=item.name,fontWeight="bold",maxWidth=265,maxLines=1}),
                label(desc),
            }),
        }
        if confirm==item.id then
            table.insert(buttons,ui.button({text="Cancel",controlSize="sm",variant="outline",
                onClick=function() confirm=nil;render() end}))
            table.insert(buttons,ui.button({text="Delete",variant="destructive",controlSize="sm",
                onClick=function() confirm=nil;state.set("remove",item.id) end}))
        else
            table.insert(buttons,ui.button({text="Apply",controlSize="sm",variant="outline",
                onClick=function() choose(item.id) end}))
            table.insert(buttons,ui.button({glyph="trash",controlSize="sm",tooltip="Delete template",
                onClick=function() confirm=item.id;render() end}))
        end
        table.insert(rows,ui.row({gap=8,padding=7,align="center"},buttons))
    end
    if #rows==0 then table.insert(rows,label("No templates yet")) end
    local body={
        ui.row({align="center",gap=12},{
            ui.button({text="Back",glyph="arrow-left",variant="ghost",onClick=function() browse(false) end}),
            ui.label({text="Templates",fontSize=20,fontWeight="bold",flexGrow=1}),
            label(tostring(#lib.items)),
        }),
        ui.row({gap=8},{
            ui.input({key="name"..revision,value=draft,placeholder="Name this scene",flexGrow=1,
                onChange=function(v) draft=v end,onSubmit=function(v) draft=v;saveTemplate() end}),
            ui.button({text="Save current",glyph="plus",variant="primary",onClick=saveTemplate}),
        }),
        ui.column({gap=5},rows),
    }
    if pages>1 then
        local function move(delta)
            page=math.clamp(page+delta,1,pages)
            confirm=nil
            render()
        end
        table.insert(body,ui.row({gap=12,align="center",justify="center"},{
            ui.button({text="Previous",variant="outline",enabled=page>1,onClick=function() move(-1) end}),
            label(page.." / "..pages),
            ui.button({text="Next",variant="outline",enabled=page<pages,onClick=function() move(1) end}),
        }))
    end
    if lib.hidden>0 then
        table.insert(body,ui.button({text="Restore built-in templates",variant="outline",
            onClick=function() state.set("restore",true) end}))
    end
    panel.render(ui.column({key="templates",gap=14},body))
end

render=function()
    if not opened then return end
    s=table.clone(state.get("scene") or s)
    local active=state.get("active")==true
    local lib=state.get("library") or {items={},hidden=0}
    if selecting then files.view(function() browse(false) end,import,render);return end
    if browsing then catalog(lib);return end
    local presets={}
    for i,item in ipairs(lib.items) do
        if i>3 then break end
        local name=item.name
        if utf8.len(name)>10 then name=name:sub(1,utf8.offset(name,10)-1).."…" end
        table.insert(presets,button(name,function() choose(item.id) end))
    end
    table.insert(presets,ui.button({text="Templates",glyph="folders",variant="secondary",controlSize="sm",
        onClick=function() browse(true) end}))
    local function color(title,key,hex)
        return ui.button({text=title.."  "..hex,glyph="palette",variant="outline",
            controlSize="sm",flexGrow=1,onClick=function()
                noctalia.openColorPicker(hex,function(value)
                    if value then edit(key,value) end
                end)
            end})
    end
    local picture=s.shape==7
    s.glowLevel=scenes.glowLevel(s)
    local body={
        ui.row({gap=12,align="center"},{
            ui.label({text="asciispace",fontSize=21,fontWeight="bold",flexGrow=1}),
            label(if active then "On" else "Off"),
            ui.toggle({checked=active,onChange=function(v) state.set("switch",v=="true") end}),
        }),
        ui.row({gap=6},presets),
        ui.row({gap=8},{
            ui.button({key="choose",enabled=true,text="Choose image",glyph="folder",
                variant=if picture then "primary" else "secondary",flexGrow=1,
                onClick=function()
                    files.start(wallpaper())
                    selecting=true
                    render()
                end}),
            ui.button({key="current",enabled=true,text="Use current wallpaper",glyph="photo",variant="outline",flexGrow=1,
                onClick=function() import(wallpaper()) end}),
        }),
        choices("shape",scenes.names),
        ui.row({gap=6},{
            color("Text","ink",scenes.ink(s)),
            color("Glow","glow",scenes.glow(s)),
            color("Background","bg",s.bg),
        }),
    }
    if picture then
        s.detail=s.detail or 3
        table.insert(body,ui.row({align="center",gap=10},{
            ui.row({minWidth=94},{ui.label({text="Detail"})}),
            choices("detail",scenes.details),
        }))
    end
    table.insert(body,adjust("Glow level","glowLevel",0,200,1,"%"))
    table.insert(body,adjust("Scale","size",25,if picture then 200 else 100,1,"%"))
    table.insert(body,ui.row({gap=10,align="center"},{
        ui.label({text="Breathe"}),
        ui.toggle({checked=s.breathe,onChange=function(v) edit("breathe",v=="true") end}),
        ui.label({text="Shimmer",flexGrow=1,textAlign="end"}),
        ui.toggle({checked=s.shimmer,onChange=function(v) edit("shimmer",v=="true") end}),
        color("Snow","snowColor",scenes.snowColor(s)),
        ui.button({text=if s.snow>0 then "Disable snow" else "Enable snow",controlSize="sm",variant="outline",
            onClick=function() edit("snow",if s.snow>0 then 0 else 44) end}),
    }))
    table.insert(body,adjust("Snow","snow",0,160,2,""))
    table.insert(body,adjust("Speed","speed",30,200,5,"%"))
    table.insert(body,adjust("FPS limit","fps",5,120,1,""))
    table.insert(body,ui.row({gap=8},{
        button("System wallpapers",function()
            state.set("switch",false)
            panel.close()
            noctalia.runAsync({"noctalia","msg","panel-open","wallpaper"})
        end),
    }))
    panel.render(ui.column({key="studio",gap=9},body))
end
function onOpen() opened=true;browse(false) end
function onClose() opened=false end
state.watch("scene",render)
state.watch("active",render)
state.watch("library",render)
