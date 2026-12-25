import unreal as u,os
m=u.MaterialEditingLibrary;e=u.EditorAssetLibrary;tools=u.AssetToolsHelpers.get_asset_tools();p=u.MaterialProperty
folder='/Game/Table/'
a=u.AssetImportTask()
for k,v in dict(filename=os.path.abspath(os.path.join(u.Paths.project_saved_dir(),'HeritageKit.png')),destination_path='/Game/Table',automated=True,save=True,replace_existing=True).items():a.set_editor_property(k,v)
tools.import_asset_tasks([a])
def node(cls,x,y,**kw):
 n=m.create_material_expression(mat,cls,x,y)
 for k,v in kw.items():n.set_editor_property(k,v)
 return n
def plug(n,pin,out=''):assert m.connect_material_property(n,out,pin)
for name in ['M_HeritageKit','M_RingHide']:
 mat=e.load_asset(folder+name) if e.does_asset_exist(folder+name) else tools.create_asset(name,'/Game/Table',u.Material,u.MaterialFactoryNew());m.delete_all_material_expressions(mat)
 if name=='M_HeritageKit':
  mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED);mat.set_editor_property('two_sided',True)
  t=node(u.MaterialExpressionTextureSample,-440,0,texture=e.load_asset(folder+'HeritageKit'));plug(t,p.MP_BASE_COLOR,'RGB');plug(t,p.MP_OPACITY_MASK,'A');rough=.84
 else:
  plug(node(u.MaterialExpressionConstant3Vector,-450,0,constant=u.LinearColor(.51,.012,.018,1)),p.MP_BASE_COLOR);rough=.32
  t=node(u.MaterialExpressionTextureSample,-500,290,texture=e.load_asset(folder+'brown_leather_nor_dx'),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL);plug(t,p.MP_NORMAL,'RGB')
 plug(node(u.MaterialExpressionConstant,-260,220,r=rough),p.MP_ROUGHNESS);m.recompile_material(mat);assert e.save_loaded_asset(mat,False)
print('HERITAGE_READY')
