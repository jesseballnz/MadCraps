import unreal as u
e=u.EditorAssetLibrary;m=u.MaterialEditingLibrary;t=u.AssetToolsHelpers.get_asset_tools()
for masked in (False,True):
 name='M_GolfLeaf' if masked else 'M_GolfSurface'
 mat=e.load_asset('/Game/Golf/'+name) if e.does_asset_exist('/Game/Golf/'+name) else t.create_asset(name,'/Game/Golf',u.Material,u.MaterialFactoryNew())
 m.delete_all_material_expressions(mat)
 mat.set_editor_property('two_sided',True); mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT); mat.set_editor_property('used_with_instanced_static_meshes',True)
 if masked: mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
 def node(c,x,y):return m.create_material_expression(mat,c,x,y)
 def param(n,y):
  a=node(u.MaterialExpressionTextureSampleParameter2D,-850,y); a.set_editor_property('parameter_name',n);a.set_editor_property('texture',u.load_asset('/Engine/EngineResources/WhiteSquareTexture'));return a
 tex=param('Base',0); vc=node(u.MaterialExpressionVertexColor,-850,270)
 def scalar(n,y):
  a=node(u.MaterialExpressionScalarParameter,-850,y); a.set_editor_property('parameter_name',n);a.set_editor_property('default_value',1.0);return a
 lerp=node(u.MaterialExpressionLinearInterpolate,-550,250);lerp.set_editor_property('const_a',1.0)
 def link(a,o,b,i):assert m.connect_material_expressions(a,o,b,i),(o,i)
 link(vc,'',lerp,'B');link(scalar('UseVC',460),'',lerp,'Alpha');a=node(u.MaterialExpressionMultiply,-320,0);b=node(u.MaterialExpressionMultiply,-100,0);link(tex,'RGB',a,'A');link(lerp,'',a,'B');link(a,'',b,'A');link(scalar('Gain',610),'',b,'B');assert m.connect_material_property(b,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
 if masked:assert m.connect_material_property(param('Mask',-260),'R',u.MaterialProperty.MP_OPACITY_MASK)
 m.recompile_material(mat);assert e.save_loaded_asset(mat,False);print('GOLF_READY',name)
