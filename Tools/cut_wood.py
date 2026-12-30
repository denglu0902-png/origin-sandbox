# SPDX-License-Identifier: MPL-2.0
"""Construct the lighter cut face from the project's existing wood textures."""
import unreal as ue

lib = ue.MaterialEditingLibrary
root = '/Game/Surfaces'
name = 'M_cut_wood'
path = root + '/' + name
assets = ue.AssetToolsHelpers.get_asset_tools()
mat = (ue.load_asset(path) if ue.EditorAssetLibrary.does_asset_exist(path)
       else assets.create_asset(name, root, ue.Material, ue.MaterialFactoryNew()))
lib.delete_all_material_expressions(mat)

def node(cls, x, y):
    return lib.create_material_expression(mat, cls, x, y)

def wire(a, b, pin):
    assert lib.connect_material_expressions(a, '', b, pin)

def output(a, prop):
    assert lib.connect_material_property(a, '', prop)

grain = node(ue.MaterialExpressionTextureSample, -1150, 0)
grain.set_editor_property('texture', ue.load_asset(root + '/fine_grained_wood_Diffuse'))
gain = node(ue.MaterialExpressionMultiply, -895, 0)
gain.set_editor_property('const_b', 5.2)
wire(grain, gain, 'A')
sap = node(ue.MaterialExpressionConstant3Vector, -885, 165)
sap.set_editor_property('constant', ue.LinearColor(.19, .093, .036, 1.))
mix = node(ue.MaterialExpressionAdd, -680, 0)
wire(gain, mix, 'A')
wire(sap, mix, 'B')
tint = node(ue.MaterialExpressionMultiply, -448, 0)
wire(mix, tint, 'A')
wire(node(ue.MaterialExpressionVertexColor, -646, 231), tint, 'B')
output(tint, ue.MaterialProperty.MP_BASE_COLOR)
bounce = node(ue.MaterialExpressionMultiply, -212, 153)
bounce.set_editor_property('const_b', .20)
wire(tint, bounce, 'A')
output(bounce, ue.MaterialProperty.MP_EMISSIVE_COLOR)
normal = node(ue.MaterialExpressionTextureSample, -508, 410)
normal.set_editor_property('texture', ue.load_asset(root + '/fine_grained_wood_nor_dx'))
normal.set_editor_property('sampler_type', ue.MaterialSamplerType.SAMPLERTYPE_NORMAL)
output(normal, ue.MaterialProperty.MP_NORMAL)
rough = node(ue.MaterialExpressionConstant, -208, 319)
rough.set_editor_property('r', .76)
output(rough, ue.MaterialProperty.MP_ROUGHNESS)
lib.recompile_material(mat)
assert ue.EditorAssetLibrary.save_loaded_asset(mat, False)
