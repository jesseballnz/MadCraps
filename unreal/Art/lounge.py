"""Run with Unreal Python, AllowCommandletRendering. No changes to stream assets."""
import unreal as u, math, random, os, struct, zlib
m=u.MaterialEditingLibrary; e=u.EditorAssetLibrary; tools=u.AssetToolsHelpers.get_asset_tools(); prop=u.MaterialProperty
folder='/Game/Table/'
def node(c,x,y,**attrs):
 n=m.create_material_expression(mat,c,x,y)
 for k,v in attrs.items():n.set_editor_property(k,v)
 return n
def output(n,p,out=''):assert m.connect_material_property(n,out,p)
def asset(name,base,rough,metal=0):
 global mat
 mat=e.load_asset(folder+name) if e.does_asset_exist(folder+name) else tools.create_asset(name,folder.rstrip('/'),u.Material,u.MaterialFactoryNew())
 m.delete_all_material_expressions(mat)
 if base:output(node(u.MaterialExpressionConstant3Vector,-360,0,constant=u.LinearColor(*base,1)),prop.MP_BASE_COLOR)
 for i,(p,v) in enumerate([(prop.MP_ROUGHNESS,rough),(prop.MP_METALLIC,metal)]):output(node(u.MaterialExpressionConstant,-250,260+i*130,r=v),p)
def save():
 m.recompile_material(mat);assert e.save_loaded_asset(mat,False)
asset('M_AgedBrass',(.68,.37,.115),.25,.91);save()
asset('M_Gunmetal',(.038,.045,.059),.29,.76);save()
asset('M_Panel',(.009,.012,.018),.105,.08)
t=node(u.MaterialExpressionTextureSampleParameter2D,-600,120,parameter_name='Texture',texture=e.load_asset('/Engine/EngineResources/Black'))
output(t,prop.MP_EMISSIVE_COLOR,'RGB');save()
# Seamless low-contrast art deco weave. One tile = 120cm.
def chunk(t,d):return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)&0xffffffff)
r=random.Random(147); raw=bytearray(); n=512
for y in range(n):
 raw.append(0)
 for x in range(n):
  a,b=abs(x%256-128),abs(y%256-128); d=a+b
  c=(46,27,39) if d<128 else (31,27,39)
  if abs(d-128)<3 or abs(d-99)<2:c=(126,84,51)
  elif abs(d-112)<7 or abs(d-151)<6:c=(79,36,43)
  elif min(d,256-d)<18:c=(149,103,61)
  elif abs(a-b)<2:c=(70,46,47)
  v=r.randint(-10,10)+(4 if (x+y)%3==0 else 0);raw.extend(i+v for i in c)
p=os.path.join(u.Paths.project_saved_dir(),'ClubWeave.png');open(p,'wb').write(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',n,n,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))
a=u.AssetImportTask()
for k,v in dict(filename=os.path.abspath(p),destination_path='/Game/Table',automated=True,save=True,replace_existing=True).items():a.set_editor_property(k,v)
tools.import_asset_tasks([a]);tex=e.load_asset(folder+'ClubWeave');assert tex
asset('M_ClubWeave',None,.96);uv=node(u.MaterialExpressionTextureCoordinate,-860,0,u_tiling=12.,v_tiling=8.);t=node(u.MaterialExpressionTextureSample,-500,0,texture=tex);assert m.connect_material_expressions(uv,'',t,'UVs');output(t,prop.MP_BASE_COLOR,'RGB');save();print('LOUNGE_READY')
