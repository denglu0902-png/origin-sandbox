# SPDX-License-Identifier: MPL-2.0
import unreal as ue

path = "/Game/M_Forest"
if not ue.EditorAssetLibrary.does_asset_exist(path):
    mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_Forest", "/Game", ue.Material, ue.MaterialFactoryNew())
    lib = ue.MaterialEditingLibrary
    color = lib.create_material_expression(mat, ue.MaterialExpressionVertexColor, -350, 0)
    if not lib.connect_material_property(color, "", ue.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError("Cannot connect vertex colors to M_Forest")
    ambient = lib.create_material_expression(mat, ue.MaterialExpressionMultiply, -185, 150)
    ambient.set_editor_property("const_b", 0.24)
    if not lib.connect_material_expressions(color, "", ambient, "A") or not lib.connect_material_property(
            ambient, "", ue.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Cannot connect indirect illumination")
    mat.set_editor_property("two_sided", True)
    lib.recompile_material(mat)
    if not ue.EditorAssetLibrary.save_loaded_asset(mat):
        raise RuntimeError("Cannot save M_Forest")
