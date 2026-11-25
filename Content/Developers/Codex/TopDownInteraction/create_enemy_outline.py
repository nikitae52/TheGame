import unreal
from pathlib import Path

assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
path = '/Game/Prototype/Interaction/M_EnemyHoverOutline'
mat = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_EnemyHoverOutline', '/Game/Prototype/Interaction', unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('material_domain', unreal.MaterialDomain.MD_POST_PROCESS)
mat.set_editor_property('blendable_location', unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
lib = unreal.MaterialEditingLibrary
lib.delete_all_material_expressions(mat)
custom = lib.create_material_expression(mat, unreal.MaterialExpressionCustom, 0, 0)
custom.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
names = ['SceneColor', 'CenterStencil', 'TexelSize', 'CenterCustomDepth', 'CenterSceneDepth']
inputs = []
for name in names:
    item = unreal.CustomInput()
    item.set_editor_property('input_name', name)
    inputs.append(item)
custom.set_editor_property('inputs', inputs)
custom.set_editor_property('code', '''
float2 uv = GetDefaultSceneTextureUV(Parameters, PPI_CustomStencil);
float center = 1.0 - step(0.5, abs(CenterStencil.r - 251.0));
float edge = 0.0;
const float2 offsets[8] = {
    float2(-1,0), float2(1,0), float2(0,-1), float2(0,1),
    float2(-1,-1), float2(1,-1), float2(-1,1), float2(1,1)
};
[unroll] for (int i = 0; i < 8; ++i) {
    float2 sampleUV = uv + offsets[i] * TexelSize * 2.0;
    float stencil = SceneTextureLookup(sampleUV, PPI_CustomStencil, false).r;
    float selected = 1.0 - step(0.5, abs(stencil - 251.0));
    float depth = SceneTextureLookup(sampleUV, PPI_CustomDepth, false).r;
    float sceneDepth = SceneTextureLookup(sampleUV, PPI_SceneDepth, false).r;
    edge = max(edge, selected * step(depth, sceneDepth + 2.0));
}
return lerp(SceneColor.rgb, float3(1.0, 0.015, 0.008), edge * (1.0 - center));
''')
for name, scene_id, output, y in [
    ('SceneColor', unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0, 'Color', 0),
    ('CenterStencil', unreal.SceneTextureId.PPI_CUSTOM_STENCIL, 'Color', 150),
    ('TexelSize', unreal.SceneTextureId.PPI_CUSTOM_STENCIL, 'InvSize', 300),
    ('CenterCustomDepth', unreal.SceneTextureId.PPI_CUSTOM_DEPTH, 'Color', 450),
    ('CenterSceneDepth', unreal.SceneTextureId.PPI_SCENE_DEPTH, 'Color', 600),
]:
    tex = lib.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -400, y)
    tex.set_editor_property('scene_texture_id', scene_id)
    assert lib.connect_material_expressions(tex, output, custom, name)
assert lib.connect_material_property(custom, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.recompile_material(mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(mat, False)
print('Saved red silhouette outline material, stencil 251, with depth occlusion.')
