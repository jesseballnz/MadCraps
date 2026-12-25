"""Creates /Game/Table/M_PoolSurface (lit texture * tint). Run with -run=pythonscript -script=<this file>."""
import unreal as u
e=u.EditorAssetLibrary;m=u.MaterialEditingLibrary;t=u.AssetToolsHelpers.get_asset_tools();name='M_PoolSurface'
mat=e.load_asset('/Game/Table/'+name) if e.does_asset_exist('/Game/Table/'+name) else t.create_asset(name,'/Game/Table',u.Material,u.MaterialFactoryNew())
m.delete_all_material_expressions(mat)
def node(c,x,y):return m.create_material_expression(mat,c,x,y)
tex=node(u.MaterialExpressionTextureSampleParameter2D,-700,0);tex.set_editor_property('parameter_name','Texture')
tex.set_editor_property('texture',u.load_asset('/Engine/EngineResources/WhiteSquareTexture'))
tint=node(u.MaterialExpressionVectorParameter,-700,250);tint.set_editor_property('parameter_name','Tint');tint.set_editor_property('default_value',u.LinearColor(1,1,1,1))
mul=node(u.MaterialExpressionMultiply,-350,100);m.connect_material_expressions(tex,'RGB',mul,'A');m.connect_material_expressions(tint,'',mul,'B')
assert m.connect_material_property(mul,'',u.MaterialProperty.MP_BASE_COLOR)
for i,(p,d,prop) in enumerate([('Roughness',.5,u.MaterialProperty.MP_ROUGHNESS),('Specular',.5,u.MaterialProperty.MP_SPECULAR)]):
    s=node(u.MaterialExpressionScalarParameter,-350,350+i*120);s.set_editor_property('parameter_name',p);s.set_editor_property('default_value',d)
    assert m.connect_material_property(s,'',prop)
m.recompile_material(mat);e.save_loaded_asset(mat,False);print('SURFACE_READY',name)
