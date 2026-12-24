# Execute in Unreal's Python commandlet. Tileable woven swatches, 16 cm per repeat.
import unreal as u,struct,zlib,random,os
m=u.MaterialEditingLibrary;e=u.EditorAssetLibrary;t=u.AssetToolsHelpers.get_asset_tools()
def chunk(k,d): return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d))
for style in range(4):
 rng=random.Random(555);data=bytearray();name='Suiting'+str(style)
 for y in range(256):
  data.append(0)
  for x in range(256):
   k=166+((x+(-1 if x//32%2 else 1)*y)%6<3)*21+rng.randrange(-15,16)
   if style==0:k+=61*(x%64 in (0,1,2,3))
   if style==1:k+=24*((x+y)%32<5)
   if style==2:k+=37*(x%64<4)+37*(y%64<4)-20*(x%128<64)
   if style==3:k+=21*((x//16+y//16)%2)
   data.extend([min(k,255)]*3)
 p=os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())+'/'+name+'.png')
 open(p,'wb').write(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',256,256,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(data))+chunk(b'IEND',b''))
 task=u.AssetImportTask()
 for a,b in [('filename',p),('destination_path','/Game/Table'),('automated',True),('save',True),('replace_existing',True)]:task.set_editor_property(a,b)
 t.import_asset_tasks([task]);assert e.load_asset('/Game/Table/'+name)
path='/Game/Table/M_Suiting';mat=e.load_asset(path) if e.does_asset_exist(path) else t.create_asset('M_Suiting','/Game/Table',u.Material,u.MaterialFactoryNew());m.delete_all_material_expressions(mat)
def node(c,x,y):return m.create_material_expression(mat,c,x,y)
a=node(u.MaterialExpressionTextureSampleParameter2D,-600,0);a.set_editor_property('parameter_name','Weave');a.set_editor_property('texture',e.load_asset('/Game/Table/Suiting0'))
b=node(u.MaterialExpressionVectorParameter,-600,300);b.set_editor_property('parameter_name','Color');b.set_editor_property('default_value',u.LinearColor(.2,.2,.2,1))
c=node(u.MaterialExpressionMultiply,-250,0);assert m.connect_material_expressions(a,'RGB',c,'A');assert m.connect_material_expressions(b,'',c,'B');assert m.connect_material_property(c,'',u.MaterialProperty.MP_BASE_COLOR)
r=node(u.MaterialExpressionConstant,-200,350);r.set_editor_property('r',.84);m.connect_material_property(r,'',u.MaterialProperty.MP_ROUGHNESS)
m.recompile_material(mat);e.save_loaded_asset(mat,False);print('SUITING_READY')
