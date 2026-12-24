"""Run in Unreal with rendering: imports the printed poker felt and layers it over scanned velvet."""
import unreal as u
from pathlib import Path
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve().parents[1]/'build'
e=u.EditorAssetLibrary;m=u.MaterialEditingLibrary;t=u.AssetToolsHelpers.get_asset_tools();f='/Game/Table/'
j=u.AssetImportTask();j.filename=str(base/'PokerCloth.png');j.destination_path='/Game/Table';j.automated=True;j.save=True;j.replace_existing=True;j.replace_existing_settings=True;t.import_asset_tasks([j])
print.__self__ if False else None
printed=e.load_asset(f+'PokerCloth');assert printed
printed.set_editor_property('srgb',True);e.save_loaded_asset(printed,False)
name='M_PokerCloth'
mat=e.load_asset(f+name) if e.does_asset_exist(f+name) else t.create_asset(name,'/Game/Table',u.Material,u.MaterialFactoryNew())
m.delete_all_material_expressions(mat)
def node(c,x,y):return m.create_material_expression(mat,c,x,y)
vel=e.load_asset(f+'velour_velvet_Diffuse');nor=e.load_asset(f+'velour_velvet_nor_dx');rough=e.load_asset(f+'velour_velvet_Rough')
uv=node(u.MaterialExpressionTextureCoordinate,-1100,300);uv.set_editor_property('u_tiling',14.);uv.set_editor_property('v_tiling',8.)
puv=node(u.MaterialExpressionTextureCoordinate,-1100,-200)
def tap(tex,kind,x,y,coords):
 n=node(u.MaterialExpressionTextureSample,x,y);n.set_editor_property('texture',tex);n.set_editor_property('sampler_type',kind);m.connect_material_expressions(coords,'',n,'UVs');return n
pr=tap(printed,u.MaterialSamplerType.SAMPLERTYPE_COLOR,-760,-200,puv)
vd=tap(vel,u.MaterialSamplerType.SAMPLERTYPE_COLOR,-760,100,uv)
vn=tap(nor,u.MaterialSamplerType.SAMPLERTYPE_NORMAL,-760,400,uv)
vr=tap(rough,u.MaterialSamplerType.SAMPLERTYPE_MASKS,-760,700,uv)
add=node(u.MaterialExpressionAdd,-480,100);add.set_editor_property('const_b',.78);m.connect_material_expressions(vd,'R',add,'A')
mul=node(u.MaterialExpressionMultiply,-250,0);m.connect_material_expressions(pr,'RGB',mul,'A');m.connect_material_expressions(add,'',mul,'B')
assert m.connect_material_property(mul,'',u.MaterialProperty.MP_BASE_COLOR)
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED);assert m.connect_material_property(pr,'A',u.MaterialProperty.MP_OPACITY_MASK)
assert m.connect_material_property(vn,'RGB',u.MaterialProperty.MP_NORMAL)
r=node(u.MaterialExpressionMultiply,-250,700);r.set_editor_property('const_b',.9);m.connect_material_expressions(vr,'R',r,'A')
assert m.connect_material_property(r,'',u.MaterialProperty.MP_ROUGHNESS)
m.recompile_material(mat);e.save_loaded_asset(mat,False);print('SURFACE_READY',name)
