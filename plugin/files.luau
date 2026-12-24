local files={}
local folder
local entries={}
local page=1
local perPage=9
local function parent(path)
    local up=path:match("^(.*)/[^/]+$")
    return if up and up~="" then up else "/"
end
local function join(path,name)
    return (if path=="/" then "" else path).."/"..name
end
function files.supported(path)
    local ext=path:lower():match("%.([^%.]+)$")
    return ext and ({png=true,jpg=true,jpeg=true,webp=true})[ext]
end
local function read(path)
    path=noctalia.expandPath(path):gsub("/+$","")
    if path=="" then path="/" end
    local names=noctalia.listDir(path)
    if not names then return false end
    folder=path
    page=1
    entries={}
    for _,name in ipairs(names) do
        if name:sub(1,1)~="." then
            local full=join(folder,name)
            local info=noctalia.fileInfo(full)
            if info and (info.isDir or files.supported(name)) then
                table.insert(entries,{name=name,path=full,dir=info.isDir})
            end
        end
    end
    table.sort(entries,function(a,b)
        if a.dir~=b.dir then return a.dir end
        return a.name:lower()<b.name:lower()
    end)
    return true
end
function files.start(path)
    if folder and read(folder) then return end
    if path and path:sub(1,1)=="/" and read(parent(path)) then return end
    local dir=noctalia.wallpaperDirectory()
    if dir and dir~="" and read(dir) then return end
    read("~")
end
function files.view(back,select,render)
    local function open(path)
        path=noctalia.expandPath(path)
        local info=noctalia.fileInfo(path)
        if info and info.isDir and read(path) then render()
        elseif info and not info.isDir and files.supported(path) then select(path)
        else noctalia.notifyError("asciispace","Choose a folder or a PNG, JPEG or WebP image") end
    end
    local pages=math.max(1,math.ceil(#entries/perPage))
    local function move(n)
        page=math.clamp(page+n,1,pages)
        render()
    end
    local body={
        ui.row({align="center",gap=10},{
            ui.button({text="Back",glyph="arrow-left",variant="ghost",onClick=back}),
            ui.label({text="Choose image",fontWeight="bold",fontSize=20,flexGrow=1}),
            ui.button({text="Home",glyph="home",variant="outline",onClick=function() open("~") end}),
            ui.button({text="Up",glyph="arrow-up",enabled=folder~="/",variant="outline",
                onClick=function() open(parent(folder)) end}),
        }),
        ui.input({key=folder,value=folder,placeholder="Folder or image path",onSubmit=open}),
    }
    local start=(page-1)*perPage+1
    for i=start,math.min(#entries,start+perPage-1),3 do
        local row={}
        for j=i,math.min(i+2,#entries) do
            local entry=entries[j]
            local function pick() open(entry.path) end
            local icon=if entry.dir then ui.glyph({name="folder",size=36,color="primary"})
                else ui.image({path=entry.path,width=176,height=88,fit="contain",radius=5})
            table.insert(row,ui.column({width=184,gap=5,align="center",onClick=pick},{
                ui.row({height=88,align="center",justify="center"},{icon}),
                ui.label({text=entry.name,maxWidth=178,maxLines=1,fontSize=12}),
            }))
        end
        table.insert(body,ui.row({gap=10},row))
    end
    if #entries==0 then table.insert(body,ui.label({text="No images or folders here"})) end
    if pages>1 then
        table.insert(body,ui.row({gap=16,align="center",justify="center"},{
            ui.button({text="Previous",variant="outline",enabled=page>1,onClick=function() move(-1) end}),
            ui.label({text=page.." / "..pages}),
            ui.button({text="Next",variant="outline",enabled=page<pages,onClick=function() move(1) end}),
        }))
    end
    panel.render(ui.column({key="files",gap=12},body))
end
return files
