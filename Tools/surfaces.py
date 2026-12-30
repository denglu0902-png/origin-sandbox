# SPDX-License-Identifier: MPL-2.0
import unreal as ue
from pathlib import Path
lib=ue.MaterialEditingLibrary
assets=ue.AssetToolsHelpers.get_asset_tools()
root='/Game/Surfaces'
for name in ('pine_bark','forest_ground_04','dark_rock_02','fine_grained_wood','brown_leather','mossy_rock'):
    path=root+'/M_'+name
    mat=ue.load_asset(path) if ue.EditorAssetLibrary.does_asset_exist(path) else assets.create_asset('M_'+name,root,ue.Material,ue.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    def node(cls,x,y):
        return lib.create_material_expression(mat,cls,x,y)
    def wire(a,b,pin):
        assert lib.connect_material_expressions(a,'',b,pin)
    def output(a,p):
        assert lib.connect_material_property(a,'',p)
    for normal in [False,True]:
        file=name+('_nor_dx' if normal else '_Diffuse')
        task=ue.AssetImportTask()
        task.filename=str(Path(__file__).resolve().parents[1]/'Art'/(file+'.jpg'))
        task.destination_path=root
        task.automated=True
        task.replace_existing=True
        task.save=True
        assets.import_asset_tasks([task])
        texture=ue.load_asset(task.imported_object_paths[0])
        texture.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_NORMALMAP if normal else ue.TextureCompressionSettings.TC_DEFAULT)
        texture.set_editor_property('srgb',not normal)
        ue.EditorAssetLibrary.save_loaded_asset(texture,False)
        sample=node(ue.MaterialExpressionTextureSample,-900,460 if normal else 0)
        sample.set_editor_property('texture',texture)
        if normal:
            sample.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            output(sample,ue.MaterialProperty.MP_NORMAL)
        else:
            tint=node(ue.MaterialExpressionMultiply,-490,0)
            wire(sample,tint,'A')
            wire(node(ue.MaterialExpressionVertexColor,-720,230),tint,'B')
            output(tint,ue.MaterialProperty.MP_BASE_COLOR)
            bounce=node(ue.MaterialExpressionMultiply,-250,130)
            bounce.set_editor_property('const_b',0.19)
            wire(tint,bounce,'A')
            output(bounce,ue.MaterialProperty.MP_EMISSIVE_COLOR)
    rough=node(ue.MaterialExpressionConstant,-230,350)
    rough.set_editor_property('r',.48 if name=='dark_rock_02' else .82)
    output(rough,ue.MaterialProperty.MP_ROUGHNESS)
    mat.set_editor_property('two_sided',True)
    lib.recompile_material(mat)
    assert ue.EditorAssetLibrary.save_loaded_asset(mat,False)
