local scenes=require("./scenes.luau")
local state=noctalia.state
local s=table.clone(state.get("scene") or scenes.presets[1])
local opened=false
local files=require("./files.luau")
local selecting=false
local render
local preview=require("./preview.luau")
local palettes=require("./palettes.luau")
local tab=if s.shape==scenes.jupiter then "Orbit" else "Image"
local editing,dateDraft
local collections={"Shapes","Live scenes","Cosmos","Nature"}
local members={{1,2,3,4,5,6},{8,9,10,11,13},{14,16,17,scenes.jupiter},{21,22,23,24,25}}
local function collection(shape)
    for i,ids in ipairs(members) do
        if table.find(ids,shape) then return i end
    end
    return 1
end
local group=collection(s.shape)
local function sync()
    local previous=s.shape
    s=table.clone(state.get("scene") or s)
    if previous~=s.shape then group=collection(s.shape) end
    if s.shape==scenes.jupiter and previous~=s.shape then tab="Orbit" end
    if s.shape~=scenes.jupiter and tab=="Orbit" then tab="Image" end
    s.glowLevel=scenes.glowLevel(s)
    s.motionSpeed=s.motionSpeed or s.speed
    s.detail=s.detail or 3
end
local function submit()
    state.set("edit",table.clone(s))
end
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
    render()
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
        if selecting then files.close() end
        selecting=false
        editing=nil
        tab="Image"
        if opened then preview.start(render) end
        group=1
        s.shape=7
        s.detail=s.detail or 3
        s.imageVersion=(s.imageVersion or 0)+1
        submit()
    end)
    if not ok then failure("failed to start ffmpeg") end
end
local function edit(key,value)
    s[key]=value
    submit()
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
local function slider(title,value,minimum,maximum,step,suffix,change)
    return ui.row({gap=10,align="center"},{
        ui.row({minWidth=94},{ui.label({text=title})}),
        ui.slider({min=minimum,max=maximum,step=step,value=value,flexGrow=1,
            onChange=function(v) change(math.floor(tonumber(v)+.5)) end}),
        ui.row({minWidth=54,justify="end"},{ui.label({text=tostring(value)..suffix})}),
    })
end
local function adjust(title,key,minimum,maximum,step,suffix)
    return slider(title,s[key],minimum,maximum,step,suffix,function(v) edit(key,v) end)
end
local browsing=false
local confirm=nil
local draft=""
local revision=0
local page=1
local perPage=5
local function browse(value)
    page=1
    if selecting then files.close() end
    selecting=false
    editing=nil
    browsing=value
    if value then preview.stop() else preview.start(render);preview.change(s) end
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

local function title(text)
    return ui.label({text=text,fontWeight="bold",fontSize=16,flexGrow=1})
end
local function toggle(text,checked,change)
    return ui.row({align="center",gap=10,height=32},{
        ui.label({text=text,flexGrow=1}),
        ui.toggle({checked=checked==true,onChange=function(v) change(v=="true") end}),
    })
end
local function swatch(hex)
    return ui.box({fill=hex,width=25,height=25,radius=5,border="on_surface/0.4",borderWidth=1})
end
local colors={ink=scenes.ink,glow=scenes.glow,bg=function(v) return v.bg end,snowColor=scenes.snowColor}
local function color(name,key)
    local hex=colors[key](s)
    return ui.row({gap=12,align="center",height=40,onClick=function()
        editing={name=name,key=key,original=hex}
        render()
    end},{
        swatch(hex),ui.label({text=name,flexGrow=1}),label(hex),ui.glyph({name="chevron-right",size=17}),
    })
end
local function editor()
    local key=editing.key
    local hex=colors[key](s)
    local function apply(v)
        if v:sub(1,1)~="#" then v="#"..v end
        if scenes.hex(v) then edit(key,v:upper()) end
    end
    local rows={
        ui.row({gap=10,align="center"},{
            title(editing.name),ui.button({text="Reset",controlSize="sm",variant="outline",
                onClick=function() edit(key,editing.original) end}),
            ui.button({text="Done",controlSize="sm",variant="primary",
                onClick=function() editing=nil;render() end}),
        }),
        ui.box({height=66,fill=hex,radius=6,border="on_surface/0.3",borderWidth=1}),
        ui.row({gap=8,align="center"},{
            title(hex),
            ui.input({key="hex-"..key,placeholder="Paste hex",width=134,controlSize="sm",onChange=apply}),
            ui.button({text="Picker",glyph="palette",variant="outline",controlSize="sm",onClick=function()
                noctalia.openColorPicker(hex,function(v) if v then apply(v) end end)
            end}),
        }),
    }
    for i,name in ipairs({"Red","Green","Blue"}) do
        local pos=2*i
        local value=tonumber(hex:sub(pos,pos+1),16)
        table.insert(rows,slider(name,value,0,255,1,"",function(v)
            local current=colors[key](s)
            edit(key,current:sub(1,pos-1)..string.format("%02X",v)..current:sub(pos+2))
        end))
    end
    local grays={}
    for i=0,9 do
        local gray="#"..string.rep(string.format("%02X",math.floor(255*i/9)),3)
        table.insert(grays,ui.box({fill=gray,height=30,flexGrow=1,radius=4,tooltip=gray,
            border="on_surface/0.3",borderWidth=1,onClick=function() apply(gray) end}))
    end
    table.insert(rows,ui.row({gap=6},grays))
    return ui.column({key="editor",gap=18},rows)
end

local paletteName=""
local palettePage=1
local paletteRev=0
local deleting
local function paletteList()
    local data=palettes.get()
    local pages=math.max(1,math.ceil(#data.items/5))
    palettePage=math.min(pages,palettePage)
    local function add()
        if palettes.add(s,paletteName) then
            paletteName=""
            palettePage=1
            paletteRev+=1
            deleting=nil
            render()
        end
    end
    local body={
        ui.row({gap=8},{
            ui.input({key="palette"..paletteRev,value=paletteName,placeholder="Palette name",flexGrow=1,
                controlSize="sm",onChange=function(v) paletteName=v end,onSubmit=function(v) paletteName=v;add() end}),
            ui.button({text="Save colors",controlSize="sm",variant="primary",onClick=add}),
        }),
        label("Star a palette to mark it and apply its colors."),
    }
    for index=(palettePage-1)*5+1,math.min(palettePage*5,#data.items) do
        local p=data.items[index]
        local function apply()
            palettes.apply(s,index)
            submit()
        end
        local row={
            ui.row({gap=6,align="center",flexGrow=1,onClick=apply,tooltip=p.name},{
                swatch(p.ink),swatch(p.glow),swatch(p.bg),
                ui.label({text=p.name,maxWidth=113,maxLines=1}),
            }),
        }
        if deleting==index then
            table.insert(row,ui.button({text="Cancel",controlSize="sm",variant="outline",
                onClick=function() deleting=nil;render() end}))
            table.insert(row,ui.button({text="Delete",controlSize="sm",variant="destructive",
                onClick=function() palettes.remove(index);deleting=nil;render() end}))
        else
            table.insert(row,ui.button({glyph="star",controlSize="sm",tooltip="Mark as favorite and apply",
                variant=if data.preferred==index then "primary" else "outline",
                onClick=function()
                    if palettes.prefer(index) and palettes.get().preferred==index then apply() end
                    render()
                end}))
            table.insert(row,ui.button({text="Apply",variant="outline",controlSize="sm",onClick=apply}))
            table.insert(row,ui.button({glyph="trash",controlSize="sm",tooltip="Delete palette",
                onClick=function() deleting=index;render() end}))
        end
        table.insert(body,ui.row({gap=6,height=42,align="center"},row))
    end
    local function move(n)
        deleting=nil
        palettePage+=n
        render()
    end
    table.insert(body,ui.row({gap=6,align="center"},{
        ui.button({text="Restore defaults",variant="outline",controlSize="sm",flexGrow=1,
            onClick=function() palettes.restore();render() end}),
        ui.button({glyph="chevron-left",enabled=palettePage>1,controlSize="sm",onClick=function() move(-1) end}),
        label(palettePage.." / "..pages),
        ui.button({glyph="chevron-right",enabled=palettePage<pages,controlSize="sm",onClick=function() move(1) end}),
    }))
    return ui.column({key="palettes",gap=12},body)
end

local function orbitTime()
    local clock=state.get("orbitClock")
    if not clock then return "" end
    local phase=clock.phase+math.max(0,os.clock()-clock.at)*clock.rate
    local utc=if clock.epoch==0 then 1422075420+(phase%12)*1110 else clock.epoch+phase*1110
    return os.date("!%Y-%m-%d %H:%M UTC",math.floor(utc))
end
local function orbitSettings()
    local date=s.orbitDate
    local custom=date and date~="now"
    local function start(value)
        dateDraft=nil
        if value==date then
            state.set("restartOrbit",os.clock())
        else
            edit("orbitDate",value)
        end
    end
    local function applyDate(value)
        if not scenes.utc(value) then
            noctalia.notifyError("asciispace","Enter a UTC date from 2000 to 2099 as YYYY-MM-DD HH:MM.")
            return
        end
        start(value)
    end
    local initial=if custom then date elseif date=="now" then os.date("!%Y-%m-%d %H:%M",state.get("orbitClock").epoch)
        else "2015-01-24 07:10"
    return ui.column({key="orbit",gap=13},{
        title("Jupiter and the Galilean moons"),
        ui.row({gap=6},{
            button("Triple transit",function() start(nil) end,date==nil),
            button("From now",function() start("now") end,date=="now"),
        }),
        label(if not date then "24 Jan 2015 · 04:57–08:39 UTC · repeats"
            elseif custom then "Starting at "..date.." UTC"
            else "Starts at the current time and runs forward."),
        ui.row({gap=8,align="center"},{
            label("UTC"),
            ui.input({key="utc-"..tostring(date),value=dateDraft or initial,flexGrow=1,
                placeholder="YYYY-MM-DD HH:MM",onChange=function(v) dateDraft=v end,onSubmit=applyDate}),
            button("Set date",function() applyDate(dateDraft or initial) end,custom==true),
        }),
        ui.separator({color="on_surface/0.18"}),
        toggle("Wide view · compressed distances",scenes.wide(s),function(v) edit("wide",v) end),
        toggle("Orbit",s.motion,function(v) edit("motion",v) end),
        adjust("Speed","motionSpeed",1,200,1,"%"),
        ui.row({justify="space_between"},{
            label(if s.motion then string.format("%.1f min / sec",s.motionSpeed*.185) else "Paused"),
            label(orbitTime()),
        }),
        ui.row({gap=6},{
            button("Restart",function() start(date) end,false),
            button("Load demo",function() dateDraft=nil;choose(-4) end,false),
        }),
    })
end
local snowCount=44
local function settings()
    if editing then return editor() end
    if tab=="Orbit" then return orbitSettings() end
    if tab=="Palettes" then return paletteList() end
    local picture=s.shape==7
    local body={}
    local function add(node) table.insert(body,node) end
    if tab=="Snow" then
        add(toggle("Snow",s.snow>0,function(on)
            if not on then snowCount=s.snow end
            edit("snow",if on then snowCount else 0)
        end))
        add(adjust("Amount","snow",0,240,1,""))
        add(adjust("Fall speed","speed",1,200,1,"%"))
        add(color("Snow color","snowColor"))
    elseif tab=="Motion" then
        if not picture then
            add(toggle(scenes.motions[s.shape],s.motion,function(v) edit("motion",v) end))
        end
        add(toggle("Breathe",s.breathe,function(v) edit("breathe",v) end))
        add(toggle("Shimmer",s.shimmer,function(v) edit("shimmer",v) end))
        add(adjust("Speed","motionSpeed",1,200,1,"%"))
        add(ui.separator({color="on_surface/0.18"}))
        add(adjust("FPS limit","fps",5,120,1,""))
        add(label("Frame limit applies to the whole wallpaper."))
    else
        add(ui.column({gap=3},{
            color("Text","ink"),color("Glow","glow"),color("Background","bg"),
        }))
        add(ui.separator({color="on_surface/0.18"}))
        add(adjust("Glow level","glowLevel",0,200,1,"%"))
        add(adjust("Scale","size",25,200,1,"%"))
        if picture then
            add(toggle("Invert image",s.invert,function(v) edit("invert",v) end))
        end
        add(label("Detail"))
        add(choices("detail",scenes.details))
    end
    return ui.column({key=tab,gap=15},body)
end

local function source()
    local shapes={{},{}}
    local tabs={}
    for i,name in ipairs(collections) do
        table.insert(tabs,button(name,function() group=i;render() end,group==i))
    end
    for _,i in ipairs(members[group]) do
        local name=scenes.names[i]
        local row=if #shapes[1]<3 then 1 else 2
        table.insert(shapes[row],button(name,function()
            if i==scenes.jupiter then tab="Orbit";editing=nil end
            edit("shape",i)
        end,s.shape==i))
    end
    local quick={}
    local lib=state.get("library") or {items={}}
    for i,item in ipairs(lib.items) do
        if i>3 then break end
        local name=item.name
        if utf8.len(name)>11 then name=name:sub(1,utf8.offset(name,11)-1).."…" end
        table.insert(quick,ui.button({text=name,variant="outline",tooltip=item.name,enabled=not pending,
            controlSize="sm",fontSize=13,flexGrow=1,onClick=function() choose(item.id) end}))
    end
    local body={
        ui.row({gap=6,height=32,align="center"},{
            title(scenes.names[s.shape]),
            ui.button({text="Fit",variant=if not preview.crop then "primary" else "outline",controlSize="sm",
                onClick=function() preview.crop=false;preview.change(s);render() end}),
            ui.button({text="100%",variant=if preview.crop then "primary" else "outline",controlSize="sm",
                onClick=function() preview.crop=true;preview.change(s);render() end}),
        }),
        ui.row({key="preview",height=225},{preview.view()}),
        ui.row({key="import",gap=8,height=38},{
            ui.button({text=if pending then "Importing…" else "Choose image",glyph="folder",
                enabled=not pending,variant=if s.shape==7 then "primary" else "secondary",flexGrow=1,
                onClick=function()
                    preview.stop()
                    files.start(wallpaper())
                    selecting=true
                    render()
                end}),
            ui.button({text="Use wallpaper",tooltip="Use current system wallpaper",glyph="photo",enabled=not pending,variant="outline",
                flexGrow=1,onClick=function() import(wallpaper()) end}),
        }),
        ui.row({gap=5,height=28},tabs),
        ui.row({key="shapes1",gap=6,height=32},shapes[1]),
        ui.row({key="shapes2",gap=6,height=32},shapes[2]),
    }
    if #quick>0 then
        table.insert(body,label("Quick templates"))
        table.insert(body,ui.row({key="quick",gap=6,height=32},quick))
    end
    return ui.column({width=400,gap=12},body)
end
render=function()
    if not opened then return end
    if selecting then files.view(function() browse(false) end,import,render);return end
    if browsing then catalog(state.get("library") or {items={},hidden=0});return end
    local active=state.get("active")==true
    local tabs={}
    local names={"Image","Motion","Snow","Palettes"}
    if s.shape==scenes.jupiter then table.insert(names,1,"Orbit") end
    for _,name in ipairs(names) do
        table.insert(tabs,button(name,function() tab=name;editing=nil;deleting=nil;render() end,tab==name))
    end
    panel.render(ui.column({key="studio",gap=18},{
        ui.row({gap=12,align="center"},{
            ui.label({text="asciispace",fontSize=21,fontWeight="bold",flexGrow=1}),
            ui.button({text="Templates",glyph="folders",variant="outline",controlSize="sm",
                enabled=not pending,onClick=function() browse(true) end}),
            label(if active then "On" else "Off"),
            ui.toggle({checked=active,onChange=function(v) state.set("switch",v=="true") end}),
        }),
        ui.separator({color="on_surface/0.18"}),
        ui.row({gap=28,align="start"},{
            source(),
            ui.column({flexGrow=1,gap=18},{
                ui.row({gap=5},tabs),
                settings(),
            }),
        }),
    }))
end
function onOpen()
    opened=true
    deleting=nil
    sync()
    browse(false)
end
function onClose()
    opened=false
    dateDraft=nil
    -- Noctalia restores its last tree before onOpen, so drop temporary paths.
    panel.render(ui.column({},{}))
    preview.stop()
    if selecting then files.close();selecting=false end
end
local lastOrbitTick=0
function onFrameTick(delta)
    if opened and not selecting and not browsing then
        preview.tick(s,delta)
        if s.shape==scenes.jupiter and s.motion and tab=="Orbit" and os.clock()-lastOrbitTick>.25 then
            lastOrbitTick=os.clock()
            render()
        end
    end
end
state.watch("scene",function()
    sync()
    if opened and not selecting and not browsing then preview.change(s) end
    render()
end)
state.watch("active",render)
state.watch("library",render)
