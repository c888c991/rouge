import unreal as u
lib=u.MaterialEditingLibrary
m=u.load_asset("/Game/Environment/Shopping/Materials/M_ShoppingSurface")
assert m
if not u.EditorAssetLibrary.does_asset_exist("/Game/Environment/Shopping/Materials/MI_Shopping_00"):
    raise RuntimeError("Instances missing")
p=lib.create_material_expression(m,u.MaterialExpressionVectorParameter,-600,600)
p.set_editor_property("parameter_name","Tint")
p.set_editor_property("default_value",u.LinearColor(.3,.3,.3,1))
n=lib.create_material_expression(m,u.MaterialExpressionMultiply,-300,600)
n.set_editor_property("const_b",.38)
assert lib.connect_material_expressions(p,"",n,"A")
assert lib.connect_material_property(n,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
lib.recompile_material(m)
assert u.EditorAssetLibrary.save_loaded_asset(m)
print("M61_EMISSIVE_SAVED")
