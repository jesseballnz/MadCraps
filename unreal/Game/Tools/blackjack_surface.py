"""Run in Unreal with the Python plugin: imports the blackjack print (from build/, see
blackjack_art.swift) and builds M_BlackjackCloth (print over scanned velvet) and M_BlackjackPrint
(masked card and chip faces)."""
import unreal as u
from pathlib import Path
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve().parents[1]/'build'
e=u.EditorAssetLibrary;m=u.MaterialEditingLibrary;t=u.AssetToolsHelpers.get_asset_tools();f='/Game/Table/'
def image(name):
 j=u.AssetImportTask();j.filename=str(base/(name+'.png'));j.destination_path='/Game/Table';j.automated=True;j.save=True;j.replace_existing=True;j.replace_existing_settings=True
 t.import_asset_tasks([j]);tex=e.load_asset(f+name);assert tex,name
 tex.set_editor_property('srgb',True);tex.set_editor_property('never_stream',True);e.save_loaded_asset(tex,False);return tex
def material(name):
 mat=e.load_asset(f+name) if e.does_asset_exist(f+name) else t.create_asset(name,'/Game/Table',u.Material,u.MaterialFactoryNew())
 m.delete_all_material_expressions(mat);return mat
def node(mat,c,x,y):return m.create_material_expression(mat,c,x,y)
def tap(mat,tex,kind,x,y,coords=None):
 n=node(mat,u.MaterialExpressionTextureSample,x,y);n.set_editor_property('texture',tex);n.set_editor_property('sampler_type',kind)
 if coords:m.connect_material_expressions(coords,'',n,'UVs')
 return n
felt=image('BlackjackFelt');atlas=image('BlackjackAtlas')
# Cloth
mat=material('M_BlackjackCloth')
vel=e.load_asset(f+'velour_velvet_Diffuse');nor=e.load_asset(f+'velour_velvet_nor_dx');rough=e.load_asset(f+'velour_velvet_Rough')
uv=node(mat,u.MaterialExpressionTextureCoordinate,-1100,300);uv.set_editor_property('u_tiling',16.);uv.set_editor_property('v_tiling',7.)
pr=tap(mat,felt,u.MaterialSamplerType.SAMPLERTYPE_COLOR,-760,-200)
vd=tap(mat,vel,u.MaterialSamplerType.SAMPLERTYPE_COLOR,-760,100,uv)
vn=tap(mat,nor,u.MaterialSamplerType.SAMPLERTYPE_NORMAL,-760,400,uv)
vr=tap(mat,rough,u.MaterialSamplerType.SAMPLERTYPE_MASKS,-760,700,uv)
add=node(mat,u.MaterialExpressionAdd,-480,100);add.set_editor_property('const_b',.74);m.connect_material_expressions(vd,'R',add,'A')
mul=node(mat,u.MaterialExpressionMultiply,-250,0);m.connect_material_expressions(pr,'RGB',mul,'A');m.connect_material_expressions(add,'',mul,'B')
assert m.connect_material_property(mul,'',u.MaterialProperty.MP_BASE_COLOR)
assert m.connect_material_property(vn,'RGB',u.MaterialProperty.MP_NORMAL)
r=node(mat,u.MaterialExpressionMultiply,-250,700);r.set_editor_property('const_b',.95);m.connect_material_expressions(vr,'R',r,'A')
assert m.connect_material_property(r,'',u.MaterialProperty.MP_ROUGHNESS)
sp=node(mat,u.MaterialExpressionConstant,-250,900);sp.set_editor_property('r',.12)
assert m.connect_material_property(sp,'',u.MaterialProperty.MP_SPECULAR)
m.recompile_material(mat);e.save_loaded_asset(mat,False);print('SURFACE_READY M_BlackjackCloth')
# Cards and chip faces
mat=material('M_BlackjackPrint')
a=tap(mat,atlas,u.MaterialSamplerType.SAMPLERTYPE_COLOR,-600,0)
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
dim=node(mat,u.MaterialExpressionMultiply,-300,0);dim.set_editor_property('const_b',.82);m.connect_material_expressions(a,'RGB',dim,'A')
assert m.connect_material_property(dim,'',u.MaterialProperty.MP_BASE_COLOR)
assert m.connect_material_property(a,'A',u.MaterialProperty.MP_OPACITY_MASK)
for val,prop,y in [(.5,u.MaterialProperty.MP_ROUGHNESS,300),(.25,u.MaterialProperty.MP_SPECULAR,450)]:
 c=node(mat,u.MaterialExpressionConstant,-300,y);c.set_editor_property('r',val);assert m.connect_material_property(c,'',prop)
# A touch of self-light keeps the indices legible in the table shadow.
glow=node(mat,u.MaterialExpressionMultiply,-300,600);glow.set_editor_property('const_b',.06);m.connect_material_expressions(a,'RGB',glow,'A')
assert m.connect_material_property(glow,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
m.recompile_material(mat);e.save_loaded_asset(mat,False);print('SURFACE_READY M_BlackjackPrint')
