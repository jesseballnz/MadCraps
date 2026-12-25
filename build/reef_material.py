import unreal

lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

def fresh(name):
    path = "/Game/Table/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    return tools.create_asset(name, "/Game/Table", unreal.Material, unreal.MaterialFactoryNew())

def node(mat, cls, x, y):
    return lib.create_material_expression(mat, cls, x, y)

# Solid reef: vertex colour, wet sheen, self-lit water light and rippling caustics (weighted by vertex alpha).
mat = fresh("M_Reef")
mat.set_editor_property("two_sided", True)
vc = node(mat, unreal.MaterialExpressionVertexColor, -900, 0)
wp = node(mat, unreal.MaterialExpressionWorldPosition, -900, 300)
tm = node(mat, unreal.MaterialExpressionTime, -900, 450)
code = node(mat, unreal.MaterialExpressionCustom, -500, 200)
code.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
inputs = []
for n in ("C", "A", "P", "T"):
    i = unreal.CustomInput()
    i.set_editor_property("input_name", n)
    inputs.append(i)
code.set_editor_property("inputs", inputs)
code.set_editor_property("code", """
float2 q = float2(P.x + P.y*0.7, P.z + P.y*1.3) * 0.13;
float a = sin(q.x*1.3 + T*1.1 + 1.7*sin(q.y*0.9 - T*0.6));
float b = sin(q.y*1.6 - T*0.9 + 1.5*sin(q.x*1.1 + T*0.7));
float c = sin((q.x+q.y)*0.8 + T*0.5 + sin(q.x*0.7));
float k = pow(saturate(1.0 - abs(a+b+c*0.6)*0.55), 4.0);
return C * (0.34 + A*k*1.3) * float3(0.86, 0.96, 1.08);
""")
lib.connect_material_expressions(vc, "", code, "C")
lib.connect_material_expressions(vc, "A", code, "A")
lib.connect_material_expressions(wp, "", code, "P")
lib.connect_material_expressions(tm, "", code, "T")
lib.connect_material_property(code, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
dim = node(mat, unreal.MaterialExpressionMultiply, -500, -100)
dim.set_editor_property("const_b", 0.55)
lib.connect_material_expressions(vc, "", dim, "A")
lib.connect_material_property(dim, "", unreal.MaterialProperty.MP_BASE_COLOR)
rough = node(mat, unreal.MaterialExpressionConstant, -500, 450)
rough.set_editor_property("r", 0.32)
lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
lib.recompile_material(mat)
unreal.EditorAssetLibrary.save_loaded_asset(mat)

# Thin see-through parts: fins, weed, bubbles, water surface, glass glints.
mat = fresh("M_ReefFin")
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("two_sided", True)
vc = node(mat, unreal.MaterialExpressionVertexColor, -500, 0)
mul = node(mat, unreal.MaterialExpressionMultiply, -250, 0)
mul.set_editor_property("const_b", 0.55)
lib.connect_material_expressions(vc, "", mul, "A")
lib.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.connect_material_property(vc, "A", unreal.MaterialProperty.MP_OPACITY)
lib.recompile_material(mat)
unreal.EditorAssetLibrary.save_loaded_asset(mat)
unreal.log("REEF_MATERIALS_DONE")
