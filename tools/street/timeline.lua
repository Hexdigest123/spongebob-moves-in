-- bake.py prepends the source paths, registration order, layer and tag names.
-- Use Aseprite's batch mode. Export from the actual layered cels so edits can
-- be re-exported without rebuilding the drawings.
local firstPack = tonumber(app.params["pack"] or pack or 0)
local lastPack = tonumber(app.params["pack"] or pack or 9)
for group=firstPack,lastPack do
  local count=math.min(5,#cast-5*group)
  local path=output..group
  local filename=path..'.aseprite'
  local w,h=112,160
  local s
  if app.params["export"] then
    s=app.open(filename)
  else
    s=Sprite(w,h,ColorMode.RGB)
    for n=2,72*count do s:newEmptyFrame() end
    for i,label in ipairs(layers) do
      local layer=i==1 and s.layers[1] or s:newLayer()
      layer.name=label
      for look=0,count-1 do
        local key=cast[5*group+look+1]
        local page=Image{fromFile=folder..'/'..key..'/'..(i-1)..'.png'}
        for n=0,71 do
          local cell=Image(page,Rectangle(n%18*w,math.floor(n/18)*h,w,h))
          local rect=cell:shrinkBounds()
          if not rect.isEmpty then
            s:newCel(layer,look*72+n+1,Image(cell,rect),Point(rect.x,rect.y))
          end
        end
      end
    end
    for look=0,count-1 do
      local key=cast[5*group+look+1]
      for t,name in ipairs(tags) do
        local base=look*72+(t-1)*18
        local tag=s:newTag(base+1,base+18)
        tag.name=key..' '..name
        for j=1,18 do
          local ms=math.floor(j*times[t]/18+.5)-math.floor((j-1)*times[t]/18+.5)
          s.frames[base+j].duration=ms/1000
        end
      end
    end
    s:saveAs(filename)
  end
  assert(#s.frames==count*72 and #s.tags==count*4)
  local atlas=Image(w*18,h*count*4,ColorMode.RGB)
  for j=0,#s.frames-1 do
    atlas:drawSprite(s,j+1,Point(j%18*w,math.floor(j/18)*h))
  end
  atlas:saveAs(path..'.png')
  print(path,#s.frames,#s.tags,#s.layers)
  s:close()
  collectgarbage()
end
