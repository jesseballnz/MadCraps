"""Run inside Unreal with rendering enabled; expects verified local Poly Haven scans."""
import unreal as u
from pathlib import Path
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve().parents[1]/'build'/'pbr'
e=u.EditorAssetLibrary;m=u.MaterialEditingLibrary;t=u.AssetToolsHelpers.get_asset_tools();folder='/Game/Table/'
def image(asset,key):
 name=asset+'_'+key
 if not e.does_asset_exist(folder+name):
  j=u.AssetImportTask(); j.filename=str(base/(name+'.jpg'));j.destination_path='/Game/Table';j.automated=True;j.save=True;t.import_asset_tasks([j])
 tex=e.load_asset(folder+name);assert tex,name
 if key!='Diffuse':
  tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if key=='nor_dx' else u.TextureCompressionSettings.TC_MASKS);tex.set_editor_property('srgb',False);e.save_loaded_asset(tex,False)
 return tex
for asset,name,scale in [('brown_leather','M_Rail',(6.,.35)),('american_walnut_veneer','M_Walnut',(3.,.4)),('velour_velvet','M_CasinoCloth',(8.,4.))]:
 mat=e.load_asset(folder+name) if e.does_asset_exist(folder+name) else t.create_asset(name,'/Game/Table',u.Material,u.MaterialFactoryNew());m.delete_all_material_expressions(mat)
 def node(cls,x,y):return m.create_material_expression(mat,cls,x,y)
 uv=node(u.MaterialExpressionTextureCoordinate,-1000,0);uv.set_editor_property('u_tiling',scale[0]);uv.set_editor_property('v_tiling',scale[1]);cloth=name=='M_CasinoCloth'
 for i,(key,kind,prop) in enumerate([('Diffuse',u.MaterialSamplerType.SAMPLERTYPE_COLOR,u.MaterialProperty.MP_BASE_COLOR),('nor_dx',u.MaterialSamplerType.SAMPLERTYPE_NORMAL,u.MaterialProperty.MP_NORMAL),('Rough',u.MaterialSamplerType.SAMPLERTYPE_MASKS,u.MaterialProperty.MP_ROUGHNESS)]):
  tex=image(asset,key);tap=node(u.MaterialExpressionTextureSample,-700,i*350);tap.set_editor_property('texture',tex);tap.set_editor_property('sampler_type',kind);m.connect_material_expressions(uv,'',tap,'UVs');out=tap;channel='R' if i==2 else 'RGB'
  if cloth and i==0:
   printmap=node(u.MaterialExpressionTextureSample,-740,-300);printmap.set_editor_property('texture',e.load_asset(folder+'CasinoCloth'))
   add=node(u.MaterialExpressionAdd,-430,0);add.set_editor_property('const_b',.86);m.connect_material_expressions(tap,'R',add,'A');out=node(u.MaterialExpressionMultiply,-210,0);m.connect_material_expressions(printmap,'RGB',out,'A');m.connect_material_expressions(add,'',out,'B');channel=''
  if i==2 and not cloth:
   out=node(u.MaterialExpressionMultiply,-220,660);out.set_editor_property('const_b',.66 if name=='M_Walnut' else .85);m.connect_material_expressions(tap,'R',out,'A');channel=''
  assert m.connect_material_property(out,channel,prop)
 m.recompile_material(mat);e.save_loaded_asset(mat,False);print('SURFACE_READY',name)
