"""Warm the grey American walnut scan and add varnish gloss. Run inside Unreal."""
import unreal as u
e=u.EditorAssetLibrary; m=u.MaterialEditingLibrary
mat=e.load_asset('/Game/Table/M_Walnut'); assert mat
base=m.get_material_property_input_node(mat,u.MaterialProperty.MP_BASE_COLOR)
rough=m.get_material_property_input_node(mat,u.MaterialProperty.MP_ROUGHNESS)
print('NODES',base,rough)
tint=m.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-300,-200)
tint.set_editor_property('constant',u.LinearColor(2.6,1.15,.42,1))
mul=m.create_material_expression(mat,u.MaterialExpressionMultiply,-120,-100)
m.connect_material_expressions(base,'',mul,'A'); m.connect_material_expressions(tint,'',mul,'B')
assert m.connect_material_property(mul,'',u.MaterialProperty.MP_BASE_COLOR)
# varnish: lower roughness
r=m.create_material_expression(mat,u.MaterialExpressionMultiply,-120,500)
m.connect_material_expressions(rough,'',r,'A'); r.set_editor_property('const_b',.42)
assert m.connect_material_property(r,'',u.MaterialProperty.MP_ROUGHNESS)
m.recompile_material(mat); e.save_loaded_asset(mat,False); print('WALNUT_TINTED')
