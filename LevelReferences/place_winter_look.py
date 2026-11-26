"""Apply the winter materials and dressing to Mountain Traverse in Unreal Editor."""
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
SOURCE = ROOT/'Saved/MountainTraverse'
WORLD_PATH = '/Game/Prototype/MountainTraverse/Maps/L_MountainTraverse_Blockout'
PACK = '/Game/Stylized_Spruce_Forest'
ART = '/Game/Prototype/MountainTraverse/Winter'
FOLDER = 'MountainTraverse/07 Winter Art'
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actor_api = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
subobjects = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
data = unreal.SubobjectDataBlueprintFunctionLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
materials = unreal.MaterialEditingLibrary
V = unreal.Vector
assert not levels.is_in_play_in_editor()
world = editor.get_editor_world()
assert world.get_path_name().split('.')[0] == WORLD_PATH
existing = {a.get_actor_label():a for a in actor_api.get_all_level_actors()}


def asset(name, asset_class, factory):
    path = ART+'/'+name
    return assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name,ART,asset_class,factory)


def actor(cls,label,position):
    placed = existing.get(label)
    if not placed:
        placed = actor_api.spawn_actor_from_class(cls,position)
        assert placed,label
        placed.set_actor_label(label)
        placed.set_folder_path(FOLDER)
        existing[label] = placed
    return placed


def import_art(name,extension,options=None):
    path = ART+'/'+name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    task = unreal.AssetImportTask()
    task.set_editor_property('filename',str(SOURCE/(name+extension)))
    task.set_editor_property('destination_path',ART)
    task.set_editor_property('automated',True)
    if options:
        task.set_editor_property('options',options)
    tools.import_asset_tasks([task])
    imported, = task.get_objects()
    return imported


def packed_snow_mask():
    texture = import_art('T_MT_PackedSnowMask','.png')
    texture.set_editor_property('srgb',False)
    texture.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
    assert assets.save_loaded_asset(texture,True)
    return texture


def snow_surface_detail():
    name = 'T_MT_SnowSurfaceDetail'
    path = ART+'/'+name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    texture = import_art(name,'.png')
    texture.set_editor_property('srgb',False)
    texture.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_BC7)
    assert assets.save_loaded_asset(texture,False)
    return texture


def import_obj(name):
    options = unreal.FbxImportUI()
    options.set_editor_property('automated_import_should_detect_type',False)
    options.set_editor_property('mesh_type_to_import',unreal.FBXImportType.FBXIT_STATIC_MESH)
    options.set_editor_property('import_materials',False)
    options.set_editor_property('import_textures',False)
    options.static_mesh_import_data.set_editor_property('auto_generate_collision',False)
    options.static_mesh_import_data.set_editor_property('generate_lightmap_u_vs',False)
    mesh = import_art(name,'.obj',options)
    assert isinstance(mesh,unreal.StaticMesh)
    return mesh


def terrain_material(name, detailed):
    mat = asset(name,unreal.Material,unreal.MaterialFactoryNew())
    materials.delete_all_material_expressions(mat)
    def node(cls,x,y,**properties):
        expression = materials.create_material_expression(mat,cls,x,y)
        for key,value in properties.items():
            expression.set_editor_property(key,value)
        return expression
    def wire(src,dst,pin,output=''):
        assert materials.connect_material_expressions(src,output,dst,pin),(src,dst,pin)
    snow_tiling = 5.5 if detailed else 1.65
    snow_uv = node(unreal.MaterialExpressionTextureCoordinate,-1320,-480,u_tiling=snow_tiling,v_tiling=snow_tiling)
    rock_uv = node(unreal.MaterialExpressionTextureCoordinate,-1320,-85,u_tiling=2.5,v_tiling=2.5)
    snow = node(unreal.MaterialExpressionTextureSample,-1090,-400,
        texture=unreal.load_asset(PACK+'/Textures/Landscape/Snow/T_Snow_Albedo'))
    rock = node(unreal.MaterialExpressionTextureSample,-1090,-80,
        texture=unreal.load_asset(PACK+'/Textures/Landscape/Slope/T_Slope_01_Albedo'))
    wire(snow_uv,snow,'UVs')
    wire(rock_uv,rock,'UVs')
    normal = node(unreal.MaterialExpressionVertexNormalWS,-1320,345)
    interpolate = node(unreal.MaterialExpressionVertexInterpolator,-1080,345)
    wire(normal,interpolate,'VS')
    up = node(unreal.MaterialExpressionComponentMask,-865,345,r=False,g=False,b=True,a=False)
    wire(interpolate,up,'')
    coverage = up
    tone = node(unreal.MaterialExpressionVectorParameter,-860,-410,
        parameter_name='Snow Tint',default_value=unreal.LinearColor(.73,.79,.85,1))
    roughness = node(unreal.MaterialExpressionConstant,-345,10,r=.94)
    if detailed:
        position = node(unreal.MaterialExpressionWorldPosition,-1730,-1160)
        xy = node(unreal.MaterialExpressionComponentMask,-1520,-1160,r=True,g=True,b=False,a=False)
        wire(position,xy,'')
        relative = node(unreal.MaterialExpressionMultiply,-1320,-1160,const_b=1./25600.)
        wire(xy,relative,'A')
        offset = node(unreal.MaterialExpressionAdd,-1120,-1160,const_b=.5)
        wire(relative,offset,'A')
        trail_mask = node(unreal.MaterialExpressionTextureSample,-920,-1160,
            texture=packed_snow_mask(),sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        wire(offset,trail_mask,'UVs')
        packed_tone = node(unreal.MaterialExpressionVectorParameter,-920,-920,
            parameter_name='Packed Snow Tint',default_value=unreal.LinearColor(.62,.685,.76,1))
        trail_tone = node(unreal.MaterialExpressionLinearInterpolate,-690,-970)
        wire(tone,trail_tone,'A')
        wire(packed_tone,trail_tone,'B')
        wire(trail_mask,trail_tone,'Alpha','R')

        # Fade the packed detail before its grains become subpixel at both camera heights.
        camera_depth = node(unreal.MaterialExpressionPixelDepth,-1700,-1820)
        fade_range = node(unreal.MaterialExpressionSmoothStep,-1490,-1820,const_min=900.,const_max=2400.)
        wire(camera_depth,fade_range,'Value')
        near_weight = node(unreal.MaterialExpressionOneMinus,-1270,-1820)
        wire(fade_range,near_weight,'')
        grain = node(unreal.MaterialExpressionTextureSample,-1480,-1550,
            texture=snow_surface_detail(),sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        wire(snow_uv,grain,'UVs')
        signed_grain = node(unreal.MaterialExpressionSubtract,-1250,-1510,const_b=.50)
        wire(grain,signed_grain,'A','B')
        visible_grain = node(unreal.MaterialExpressionMultiply,-1040,-1500)
        wire(signed_grain,visible_grain,'A')
        wire(near_weight,visible_grain,'B')
        grain_tone = node(unreal.MaterialExpressionMultiply,-820,-1500,const_b=.72)
        wire(visible_grain,grain_tone,'A')
        grain_contrast = node(unreal.MaterialExpressionAdd,-620,-1500,const_b=1.015)
        wire(grain_tone,grain_contrast,'A')
        tone = node(unreal.MaterialExpressionMultiply,-485,-1020)
        wire(trail_tone,tone,'A')
        wire(grain_contrast,tone,'B')

        # Break up the snow edge where it meets rock on near slopes.
        edge_grain = node(unreal.MaterialExpressionMultiply,-1010,450,const_b=.29)
        wire(visible_grain,edge_grain,'A')
        coverage = node(unreal.MaterialExpressionAdd,-800,400)
        wire(up,coverage,'A')
        wire(edge_grain,coverage,'B')

        packed_roughness = node(unreal.MaterialExpressionLinearInterpolate,-645,40,const_b=.82)
        wire(roughness,packed_roughness,'A')
        wire(trail_mask,packed_roughness,'Alpha','R')
        roughness = packed_roughness
    mask = node(unreal.MaterialExpressionSmoothStep,-560,365,const_min=.53,const_max=.89)
    wire(coverage,mask,'Value')
    rock_tone = node(unreal.MaterialExpressionConstant3Vector,-860,-100,
        constant=unreal.LinearColor(.22,.28,.34,1))
    tinted = []
    for idx,(sample,color) in enumerate(((snow,tone),(rock,rock_tone))):
        strength = (.32,.62)[idx] if detailed else (.25,.50)[idx]
        detail = node(unreal.MaterialExpressionLinearInterpolate,-830,-720+idx*110,const_a=1.,const_alpha=strength)
        wire(sample,detail,'B','R')
        multiply = node(unreal.MaterialExpressionMultiply,-625,-410+idx*275)
        wire(detail,multiply,'A')
        wire(color,multiply,'B')
        tinted.append(multiply)
    blend = node(unreal.MaterialExpressionLinearInterpolate,-350,-250)
    wire(tinted[1],blend,'A')
    wire(tinted[0],blend,'B')
    wire(mask,blend,'Alpha')
    assert materials.connect_material_property(blend,'',unreal.MaterialProperty.MP_BASE_COLOR)
    assert materials.connect_material_property(roughness,'',unreal.MaterialProperty.MP_ROUGHNESS)
    if detailed:
        normals = []
        for index,(path,uv,strength) in enumerate((
                ('Snow/T_Snow_Normal',snow_uv,.90),('Slope/T_Slope_01_Normal',rock_uv,.75))):
            sample = node(unreal.MaterialExpressionTextureSample,-1090,655+index*285,
                texture=unreal.load_asset(PACK+'/Textures/Landscape/'+path),
                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            wire(uv,sample,'UVs')
            # The pack stores these tangent-space normals as unsigned RGB textures.
            doubled = node(unreal.MaterialExpressionMultiply,-870,655+index*285,const_b=2.)
            decoded = node(unreal.MaterialExpressionSubtract,-660,655+index*285,const_b=1.)
            wire(sample,doubled,'A','RGB')
            wire(doubled,decoded,'A')
            flat = node(unreal.MaterialExpressionConstant3Vector,-1050,535+index*285,
                constant=unreal.LinearColor(0,0,1,1))
            bumped = node(unreal.MaterialExpressionLinearInterpolate,-460,640+index*285,const_alpha=strength)
            wire(flat,bumped,'A')
            wire(decoded,bumped,'B')
            normals.append(bumped)
        grain_channels = node(unreal.MaterialExpressionComponentMask,-1040,1320,r=True,g=True,b=False,a=False)
        wire(grain,grain_channels,'','RGB')
        scaled = node(unreal.MaterialExpressionMultiply,-830,1320,const_b=2.)
        wire(grain_channels,scaled,'A')
        signed_normal = node(unreal.MaterialExpressionSubtract,-610,1320,const_b=1.)
        wire(scaled,signed_normal,'A')
        normal_strength = node(unreal.MaterialExpressionLinearInterpolate,-1050,1500,const_a=1.12,const_b=.85)
        wire(trail_mask,normal_strength,'Alpha','R')
        visible_strength = node(unreal.MaterialExpressionMultiply,-825,1500)
        wire(normal_strength,visible_strength,'A')
        wire(near_weight,visible_strength,'B')
        micro_xy = node(unreal.MaterialExpressionMultiply,-415,1290)
        wire(signed_normal,micro_xy,'A')
        wire(visible_strength,micro_xy,'B')
        zero = node(unreal.MaterialExpressionConstant,-615,1505,r=0.)
        micro_normal = node(unreal.MaterialExpressionAppendVector,-200,1280)
        wire(micro_xy,micro_normal,'A')
        wire(zero,micro_normal,'B')
        detailed_snow = node(unreal.MaterialExpressionAdd,-8,810)
        wire(normals[0],detailed_snow,'A')
        wire(micro_normal,detailed_snow,'B')
        normal_blend = node(unreal.MaterialExpressionLinearInterpolate,205,650)
        wire(normals[1],normal_blend,'A')
        wire(detailed_snow,normal_blend,'B')
        wire(mask,normal_blend,'Alpha')
        assert materials.connect_material_property(normal_blend,'',unreal.MaterialProperty.MP_NORMAL)
    materials.recompile_material(mat)
    assert assets.save_loaded_asset(mat,False)
    return mat


def material_instance(name,parent,vectors=None,scalars=None):
    instance = asset(name,unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(instance,parent)
    for parameter,value in (vectors or {}).items():
        materials.set_material_instance_vector_parameter_value(instance,parameter,unreal.LinearColor(*value))
        color = materials.get_material_instance_vector_parameter_value(instance,parameter)
        assert all(abs(actual-expected)<.0001 for actual,expected in zip((color.r,color.g,color.b,color.a),value))
    for parameter,value in (scalars or {}).items():
        materials.set_material_instance_scalar_parameter_value(instance,parameter,value)
        assert abs(materials.get_material_instance_scalar_parameter_value(instance,parameter)-value)<.0001
    materials.update_material_instance(instance)
    assert assets.save_loaded_asset(instance,False)
    return instance


def distant_spruce():
    name = 'SM_MT_DistantSpruce'
    path = ART+'/'+name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)

    mesh = import_obj(name)
    tones = {'Needles':(.036,.083,.081),'SnowCap':(.32,.40,.45)}
    for index,slot in enumerate(mesh.get_editor_property('static_materials')):
        role = str(slot.material_slot_name)
        mat = asset('M_MT_Spruce'+role,unreal.Material,unreal.MaterialFactoryNew())
        color = materials.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-220,0)
        color.set_editor_property('constant',unreal.LinearColor(*tones[role],1.))
        assert materials.connect_material_property(color,'',unreal.MaterialProperty.MP_BASE_COLOR)
        rough = materials.create_material_expression(mat,unreal.MaterialExpressionConstant,-220,110)
        rough.set_editor_property('r',.96)
        assert materials.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
        materials.recompile_material(mat)
        assert assets.save_loaded_asset(mat,False)
        mesh.set_material(index,mat)
    assert assets.save_loaded_asset(mesh,False)
    return mesh


def winter_settings(collection):
    name = 'BP_MT_WinterSettings'
    path = ART+'/'+name
    if assets.does_asset_exist(path):
        blueprint = assets.load_asset(path)
    else:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class',unreal.Actor.static_class())
        blueprint = asset(name,unreal.Blueprint,factory)
    graph = unreal.BlueprintGraphEditor.get_graph_editor_by_name(blueprint,'EventGraph')
    calls = graph.list_all_nodes()
    if not any(n.get_node_title()=='SetScalarParameterValue' for n in calls):
        begin = next(n for n in graph.list_all_nodes() if n.get_node_title()=='Event BeginPlay')
        previous = begin
        for index,(name,value) in enumerate((('Winter',1.),('Wind Intensity',2.15))):
            call = graph.add_call_function_node('/Script/Engine.KismetMaterialLibrary.SetScalarParameterValue')
            call.set_node_pos(unreal.IntPoint(350+index*340,0))
            assert call.find_input_pin('Collection').set_pin_value(collection.get_path_name())
            assert call.find_input_pin('ParameterName').set_pin_value(name)
            assert call.find_input_pin('ParameterValue').set_pin_value(str(value))
            assert previous.find_output_pin('then').try_create_connection(call.find_input_pin('execute'))
            previous = call
    if not any(n.get_node_title()=='SetEnableSimulation' for n in calls):
        simplify_hero_cloth(graph)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    assert not graph.list_nodes_with_errors()
    assert assets.save_loaded_asset(blueprint,True)
    actor(blueprint.generated_class(),'MT_WinterSettings',V())
    unreal.MaterialLibrary.set_scalar_parameter_value(world,collection,'Winter',1.)
    unreal.MaterialLibrary.set_scalar_parameter_value(world,collection,'Wind Intensity',2.15)


def simplify_hero_cloth(graph):
    # This map uses the animated skinned pose for the adventurer's outfit.
    last = next(n for n in graph.list_all_nodes() if n.get_node_title()=='SetScalarParameterValue'
                and not n.find_output_pin('then').list_connected_pins())

    def call(path,x,y):
        node = graph.add_call_function_node('/Script/'+path)
        node.set_node_pos(unreal.IntPoint(x,y))
        return node

    def connect(src,output,dst,input_name):
        assert src.find_output_pin(output).try_create_connection(dst.find_input_pin(input_name)),(src,output,dst,input_name)

    delay = call('Engine.KismetSystemLibrary.Delay',1060,0)
    assert delay.find_input_pin('Duration').set_pin_value('0.25')
    connect(last,'then',delay,'execute')
    player = call('Engine.GameplayStatics.GetPlayerCharacter',980,245)
    cloth = call('Engine.Actor.GetComponentByClass',1230,245)
    assert cloth.find_input_pin('ComponentClass').set_pin_value('/Script/ChaosClothAssetEngine.ChaosClothComponent')
    connect(player,'ReturnValue',cloth,'self')
    valid = call('Engine.KismetSystemLibrary.IsValid',1490,245)
    connect(cloth,'ReturnValue',valid,'Object')
    branch = graph.add_branch_node()
    branch.set_node_pos(unreal.IntPoint(1530,0))
    connect(delay,'then',branch,'execute')
    connect(valid,'ReturnValue',branch,'Condition')
    simulate = call('ChaosClothAssetEngine.ChaosClothComponent.SetEnableSimulation',1780,0)
    assert simulate.find_input_pin('bEnable').set_pin_value('false')
    connect(cloth,'ReturnValue',simulate,'self')
    connect(branch,'then',simulate,'execute')


def details(layout,snow_material,far_spruce):
    owner = actor(unreal.StaticMeshActor,'MT_OverlookWinterFoliage',V())
    owner.modify()
    root = owner.static_mesh_component
    prefixes = {
        'NearTree':PACK+'/Meshes/Trees/','TrailTree':PACK+'/Meshes/Trees/',
        'Bush':PACK+'/Meshes/Plants/','Stone':PACK+'/Meshes/Rocks/',
        'Debris':PACK+'/Meshes/Debris/','Rock':'/Game/RocksPackDEMO/Environment/Rocks/',
    }
    components = {comp.get_name():comp for comp in owner.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent)}
    active = set()
    for group,placements in layout.items():
        kind,mesh_name = group.split(':')
        name = kind+'_'+mesh_name.removeprefix('SM_')
        active.add(name)
        comp = components.get(name)
        if not comp:
            handles = subobjects.k2_gather_subobject_data_for_instance(owner)
            handle = next(h for h in handles if data.get_object(data.get_data(h)) == root)
            new_handle,reason = subobjects.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=handle,
                new_class=unreal.HierarchicalInstancedStaticMeshComponent))
            assert data.is_handle_valid(new_handle),str(reason)
            assert subobjects.rename_subobject(new_handle,unreal.Text(name))
            comp = data.get_object(data.get_data(new_handle))
        comp.modify()
        mesh = far_spruce if kind=='FarTree' else unreal.load_asset(prefixes[kind]+mesh_name)
        assert mesh,mesh_name
        comp.set_static_mesh(mesh)
        comp.set_collision_profile_name('NoCollision')
        comp.set_editor_property('can_ever_affect_navigation',False)
        comp.set_cast_shadow(kind in ('NearTree','Rock'))
        if kind in ('NearTree','TrailTree'):
            comp.set_cull_distances(12000,16000)
            comp.set_world_position_offset_disable_distance(5500)
            comp.set_forced_lod_model(0)
            # The shipped billboard is unsuitable for the top-down camera. Fade the mesh first.
            comp.set_lod_distance_scale(3.)
        elif kind!='FarTree':
            comp.set_cull_distances(4200,6500)
        if kind=='Rock':
            comp.set_material(0,snow_material)
        comp.clear_instances()
        transforms = []
        for x,y,z,yaw,scale in placements:
            if kind!='FarTree':
                hit = unreal.SystemLibrary.line_trace_single(world,V(x,y,z+140),V(x,y,z-165),
                    unreal.TraceTypeQuery.ECC_VISIBILITY,True,[],unreal.DrawDebugTrace.NONE,False)
                values = hit.to_tuple() if hit else None
                if not values or not values[0] or values[9]!=existing['Playable_Relief']:
                    continue
                z = values[5].z
            if kind in ('Rock','Stone','Debris'):
                bounds = mesh.get_bounding_box()
                if kind=='Rock':
                    scale = min(scale,105./(bounds.max.z-bounds.min.z))
                z -= bounds.min.z*scale*.55
            elif kind=='FarTree':
                z -= 27.
            transforms.append(unreal.Transform(location=V(x,y,z),rotation=unreal.Rotator(yaw=yaw),scale=V(scale,scale,scale)))
        comp.add_instances(transforms,False,True,False)
        assert comp.get_instance_count()==len(transforms)
    obsolete = set(components)-active
    if obsolete:
        handles = subobjects.k2_gather_subobject_data_for_instance(owner)
        outdated = [handle for handle in handles if data.get_object(data.get_data(handle)) in
                    [components[name] for name in obsolete]]
        assert len(outdated)==len(obsolete)
        assert subobjects.k2_delete_subobjects_from_instance(handles[0],outdated)==len(outdated)
    return owner


def overcast_sky():
    name = 'T_MT_OvercastSky'
    if assets.does_asset_exist(ART+'/'+name):
        cubemap = assets.load_asset(ART+'/'+name)
    else:
        task = unreal.AssetImportTask()
        task.set_editor_property('filename',str(SOURCE/(name+'.hdr')))
        task.set_editor_property('destination_path',ART)
        task.set_editor_property('automated',True)
        task.set_editor_property('save',True)
        tools.import_asset_tasks([task])
        cubemap, = task.get_objects()
    assert isinstance(cubemap,unreal.TextureCube),cubemap
    material_path = ART+'/M_MT_OvercastSky'
    if assets.does_asset_exist(material_path):
        dome_material = assets.load_asset(material_path)
    else:
        dome_material = asset('M_MT_OvercastSky',unreal.Material,unreal.MaterialFactoryNew())
        dome_material.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
        dome_material.set_editor_property('two_sided',True)
        dome_material.set_editor_property('is_sky',True)
        sample = materials.create_material_expression(dome_material,unreal.MaterialExpressionTextureSample,-480,0)
        sample.set_editor_property('texture',cubemap)
        sample.set_editor_property('sampler_type',unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        view = materials.create_material_expression(dome_material,unreal.MaterialExpressionCameraVectorWS,-900,0)
        invert = materials.create_material_expression(dome_material,unreal.MaterialExpressionMultiply,-690,0)
        invert.set_editor_property('const_b',-1.)
        multiplier = materials.create_material_expression(dome_material,unreal.MaterialExpressionMultiply,-240,0)
        multiplier.set_editor_property('const_b',.60)
        assert materials.connect_material_expressions(view,'',invert,'A')
        assert materials.connect_material_expressions(invert,'',sample,'UVs')
        assert materials.connect_material_expressions(sample,'RGB',multiplier,'A')
        assert materials.connect_material_property(multiplier,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        materials.recompile_material(dome_material)
        assert assets.save_loaded_asset(dome_material,False)
    dome = actor(unreal.StaticMeshActor,'MT_OvercastDome',V())
    dome.set_actor_location(V(),False,True)
    sphere = unreal.load_asset('/Engine/MapTemplates/Sky/SM_SkySphere')
    comp = dome.static_mesh_component
    comp.set_static_mesh(sphere)
    radius = sphere.get_bounding_box().max.x
    dome.set_actor_scale3d(V(350000/radius,350000/radius,350000/radius))
    comp.set_collision_profile_name('NoCollision')
    comp.set_editor_property('can_ever_affect_navigation',False)
    comp.set_cast_shadow(False)
    comp.set_material(0,dome_material)
    return cubemap


def snowfall():
    mesh = import_obj('SM_MT_SnowFlurry')
    mat = asset('M_MT_SnowFlurry',unreal.Material,unreal.MaterialFactoryNew())
    if mesh.get_material(0)!=mat:
        mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)

        def node(cls,x,y,**properties):
            expression = materials.create_material_expression(mat,cls,x,y)
            for key,value in properties.items():
                expression.set_editor_property(key,value)
            return expression

        def wire(src,dst,pin):
            assert materials.connect_material_expressions(src,'',dst,pin)

        elapsed = node(unreal.MaterialExpressionTime,-1160,60)
        velocity = node(unreal.MaterialExpressionMultiply,-940,60,const_b=.135)
        wire(elapsed,velocity,'A')
        uv = node(unreal.MaterialExpressionTextureCoordinate,-1160,-140)
        phase = node(unreal.MaterialExpressionComponentMask,-940,-140,r=True,g=False,b=False,a=False)
        wire(uv,phase,'')
        relative = node(unreal.MaterialExpressionSubtract,-720,-130)
        wire(phase,relative,'A')
        wire(velocity,relative,'B')
        wrap = node(unreal.MaterialExpressionFrac,-510,-140)
        wire(relative,wrap,'')
        vector = node(unreal.MaterialExpressionConstant3Vector,-510,-290,
            constant=unreal.LinearColor(-65,40,550,1))
        fall = node(unreal.MaterialExpressionMultiply,-305,-170)
        wire(wrap,fall,'A')
        wire(vector,fall,'B')
        gust_phase = node(unreal.MaterialExpressionAdd,-720,175)
        wire(phase,gust_phase,'A')
        wire(velocity,gust_phase,'B')
        wave = node(unreal.MaterialExpressionSine,-510,165)
        wire(gust_phase,wave,'')
        wind = node(unreal.MaterialExpressionConstant3Vector,-510,330,
            constant=unreal.LinearColor(17,9,0,1))
        drift = node(unreal.MaterialExpressionMultiply,-305,165)
        wire(wave,drift,'A')
        wire(wind,drift,'B')
        offset = node(unreal.MaterialExpressionAdd,-95,10)
        wire(fall,offset,'A')
        wire(drift,offset,'B')
        assert materials.connect_material_property(offset,'',unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
        white = node(unreal.MaterialExpressionConstant3Vector,-330,-400,
            constant=unreal.LinearColor(.69,.78,.86,1))
        assert materials.connect_material_property(white,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        materials.recompile_material(mat)
        assert assets.save_loaded_asset(mat,False)
        mesh.set_material(0,mat)
        mesh.set_editor_property('positive_bounds_extension',V(25,55,560))
        mesh.set_editor_property('negative_bounds_extension',V(90,15,0))
        assert assets.save_loaded_asset(mesh,False)

    for label,emitter in existing.items():
        if label.startswith('MT_OverlookSnow_') and isinstance(emitter,unreal.NiagaraActor):
            assert actor_api.destroy_actor(emitter)
    flurry = actor(unreal.StaticMeshActor,'MT_OverlookSnowFlurry',V())
    comp = flurry.static_mesh_component
    comp.set_static_mesh(mesh)
    comp.set_collision_profile_name('NoCollision')
    comp.set_editor_property('can_ever_affect_navigation',False)
    comp.set_cast_shadow(False)
    comp.set_receives_decals(False)


def atmosphere():
    light = existing['Relief_Key_Light'].light_component
    light.set_intensity(.93)
    light.set_light_color(unreal.LinearColor(.96,.982,1.,1.))
    light.set_editor_property('light_source_angle',7.5)
    light.set_editor_property('dynamic_shadow_distance_movable_light',6200.)
    light.set_editor_property('dynamic_shadow_cascades',2)
    sky = existing['Sky_Fill'].light_component
    sky.set_editor_property('real_time_capture',False)
    sky.set_editor_property('source_type',unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
    sky.set_cubemap(overcast_sky())
    sky.set_intensity(.76)
    sky.set_light_color(unreal.LinearColor(.98,.99,1.,1.))
    fog = existing['Valley_Depth'].get_component_by_class(unreal.ExponentialHeightFogComponent)
    existing['Valley_Depth'].set_actor_location(V(0,0,-1700),False,True)
    fog.set_fog_density(.031)
    fog.set_fog_height_falloff(.22)
    fog.set_fog_inscattering_color(unreal.LinearColor(.39,.50,.64,1))
    fog.set_editor_property('fog_max_opacity',.72)
    post = existing['Blockout_Exposure']
    settings = post.get_editor_property('settings')
    settings.set_editor_property('override_auto_exposure_bias',True)
    settings.set_editor_property('auto_exposure_bias',-.90)
    settings.set_editor_property('override_bloom_intensity',True)
    settings.set_editor_property('bloom_intensity',.76)
    settings.set_editor_property('override_bloom_threshold',True)
    settings.set_editor_property('bloom_threshold',.42)
    post.set_editor_property('settings',settings)
    snowfall()


def crystal_lights():
    # Guarded crystals already extinguish their linked light when shattered.
    for index,offset,intensity,radius in (
            (1,(170,-140,155),255.,570.),(2,(-150,-155,170),300.,620.),
            (3,(-240,-70,250),114.,710.)):
        crystal = existing[f'Crystal_{index:02d}_Cluster']
        label = 'Grotto_CrystalBounce' if index==3 else f'Crystal_{index:02d}_Glow'
        location = crystal.get_actor_location()+V(*offset)
        glow = actor(unreal.PointLight,label,location)
        glow.modify()
        glow.set_actor_location(location,False,True)
        light = glow.light_component
        light.modify()
        light.set_mobility(unreal.ComponentMobility.MOVABLE)
        light.set_editor_property('intensity_units',unreal.LightUnits.LUMENS)
        light.set_light_color(unreal.LinearColor(.60,.24,1.0,1.))
        light.set_intensity(intensity)
        light.set_editor_property('attenuation_radius',radius)
        light.set_editor_property('source_radius',42.)
        light.set_editor_property('cast_shadows',False)
        crystal.modify()
        crystal.set_editor_property('glow_light',glow)


def crystal_emissive():
    folder = ART.rsplit('/',1)[0]+'/Materials'
    for role,strength in (('Amethyst',1.58),('Violet',1.52),('Lilac',1.43),('Vein',1.30)):
        mat = assets.load_asset(folder+'/M_MT_'+role)
        output = unreal.MaterialProperty.MP_EMISSIVE_COLOR
        original = materials.get_material_property_input_node(mat,output)
        assert original,role
        if original.get_editor_property('desc')=='Mountain crystal glow':
            continue

        def node(cls,x,y,**properties):
            expression = materials.create_material_expression(mat,cls,x,y)
            for name,value in properties.items():
                expression.set_editor_property(name,value)
            return expression

        core = node(unreal.MaterialExpressionMultiply,-480,-160,const_b=strength)
        output_name = materials.get_material_property_input_node_output_name(mat,output)
        assert materials.connect_material_expressions(original,output_name,core,'A')
        edge = node(unreal.MaterialExpressionFresnel,-930,100,exponent=3.8,base_reflect_fraction=0.)
        violet = node(unreal.MaterialExpressionConstant3Vector,-930,280,
                      constant=unreal.LinearColor(.44,.065,1.22,1.))
        rim = node(unreal.MaterialExpressionMultiply,-480,100)
        assert materials.connect_material_expressions(edge,'',rim,'A')
        assert materials.connect_material_expressions(violet,'',rim,'B')
        combined = node(unreal.MaterialExpressionAdd,-225,-110,desc='Mountain crystal glow')
        assert materials.connect_material_expressions(core,'',combined,'A')
        assert materials.connect_material_expressions(rim,'',combined,'B')
        assert materials.connect_material_property(combined,'',output)
        materials.recompile_material(mat)
        assert assets.save_loaded_asset(mat,False)


def clearing_light_blueprint():
    name = 'BP_MT_CaveClearing'
    path = ART+'/'+name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)

    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class',unreal.Actor.static_class())
    blueprint = asset(name,unreal.Blueprint,factory)
    library = unreal.BlueprintEditorLibrary
    graph = unreal.BlueprintGraphEditor.get_graph_editor_by_name(blueprint,'EventGraph')
    crystal_type = unreal.TGGuardedCrystal.static_class()
    volume_type = unreal.PostProcessVolume.static_class()
    for member,member_type in (('GateCrystal',crystal_type),('ClearingVolume',volume_type)):
        assert graph.add_member_variable(member,library.get_object_reference_type(member_type))
        library.set_blueprint_variable_instance_editable(blueprint,member,True)
    assert graph.add_member_variable('SawIntactCrystal',value='false')

    def position(node,x,y):
        assert node
        node.set_node_pos(unreal.IntPoint(x,y))
        return node

    def call(path,x,y):
        return position(graph.add_call_function_node('/Script/Engine.'+path),x,y)

    def math(name,x,y):
        return call('KismetMathLibrary.'+name,x,y)

    def connect(src,output,dst,input_name):
        a = src.find_output_pin(output)
        b = dst.find_input_pin(input_name)
        assert a and b and a.try_create_connection(b),(src,output,dst,input_name)

    default_events = graph.list_all_nodes()
    tick = next(n for n in default_events if n.get_node_title()=='Event Tick')
    for index,unused in enumerate(n for n in default_events if n!=tick):
        position(unused,-440,index*210)
    position(tick,0,0)
    gate = position(graph.add_get_member_variable_node('GateCrystal'),0,190)
    valid = call('KismetSystemLibrary.IsValid',240,155)
    connect(gate,'GateCrystal',valid,'Object')
    valid_branch = position(graph.add_branch_node(),460,0)
    connect(tick,'then',valid_branch,'execute')
    connect(valid,'ReturnValue',valid_branch,'Condition')
    shattered = position(graph.add_get_member_variable_node('bShattered',crystal_type.get_path_name()),455,200)
    connect(gate,'GateCrystal',shattered,'self')
    gate_branch = position(graph.add_branch_node(),700,0)
    connect(valid_branch,'then',gate_branch,'execute')
    connect(shattered,'bShattered',gate_branch,'Condition')

    saw_intact = position(graph.add_set_member_variable_node('SawIntactCrystal'),955,275)
    assert saw_intact.find_input_pin('SawIntactCrystal').set_pin_value('true')
    connect(gate_branch,'else',saw_intact,'execute')

    volume_class = volume_type.get_path_name()
    volume = position(graph.add_get_member_variable_node('ClearingVolume'),445,530)
    weight = position(graph.add_get_member_variable_node('BlendWeight',volume_class),690,530)
    connect(volume,'ClearingVolume',weight,'self')
    interp = math('FInterpTo_Constant',915,530)
    connect(weight,'BlendWeight',interp,'Current')
    connect(tick,'DeltaSeconds',interp,'DeltaTime')
    assert interp.find_input_pin('Target').set_pin_value('1')
    assert interp.find_input_pin('InterpSpeed').set_pin_value('0.2222222222')
    was_intact = position(graph.add_get_member_variable_node('SawIntactCrystal'),905,755)
    progress = math('SelectFloat',1150,480)
    connect(interp,'ReturnValue',progress,'A')
    connect(was_intact,'SawIntactCrystal',progress,'bPickA')
    assert progress.find_input_pin('B').set_pin_value('1')
    apply_weight = position(graph.add_set_member_variable_node('BlendWeight',volume_class),1380,0)
    connect(gate_branch,'then',apply_weight,'execute')
    connect(volume,'ClearingVolume',apply_weight,'self')
    connect(progress,'ReturnValue',apply_weight,'BlendWeight')

    finished_weight = position(graph.add_get_member_variable_node('BlendWeight',volume_class),1320,285)
    connect(volume,'ClearingVolume',finished_weight,'self')
    finished = math('GreaterEqual_DoubleDouble',1530,250)
    connect(finished_weight,'BlendWeight',finished,'A')
    assert finished.find_input_pin('B').set_pin_value('1')
    finished_branch = position(graph.add_branch_node(),1740,0)
    connect(apply_weight,'then',finished_branch,'execute')
    connect(finished,'ReturnValue',finished_branch,'Condition')
    stop = call('Actor.SetActorTickEnabled',1980,0)
    assert stop.find_input_pin('bEnabled').set_pin_value('false')
    connect(finished_branch,'then',stop,'execute')
    library.compile_blueprint(blueprint)
    assert not graph.list_nodes_with_errors()
    assert assets.save_loaded_asset(blueprint,False)
    return blueprint


def clearing_light(blueprint):
    volume = actor(unreal.PostProcessVolume,'MT_LightAfterCaveCrystal',V())
    volume.modify()
    volume.set_editor_property('unbound',True)
    volume.set_editor_property('priority',8.)
    volume.set_editor_property('blend_weight',0.)
    settings = volume.get_editor_property('settings')
    settings.set_editor_property('override_auto_exposure_bias',True)
    settings.set_editor_property('auto_exposure_bias',.30)
    volume.set_editor_property('settings',settings)
    controller = actor(blueprint.generated_class(),'MT_CaveClearing',V())
    controller.modify()
    controller.set_editor_property('GateCrystal',existing['Crystal_03_Cluster'])
    controller.set_editor_property('ClearingVolume',volume)
    controller.set_actor_tick_interval(.05)
    return volume


with unreal.ScopedEditorTransaction('Refine the snow and dress the mountain trails'):
    clearing = clearing_light_blueprint()
    distant_path = ART+'/M_MT_DistantSnow'
    distant = assets.load_asset(distant_path) if assets.does_asset_exist(distant_path) else terrain_material('M_MT_DistantSnow',False)
    mat = terrain_material('M_MT_SnowAndRock',True)
    packed_snow = material_instance('MI_MT_PackedSnow',mat,{
        'Snow Tint':(.73,.79,.85,1.),'Packed Snow Tint':(.62,.685,.76,1.),
    })
    for label in ('Playable_Relief','Valley_and_Distant_Ranges'):
        terrain = existing[label]
        terrain.modify()
        comp = terrain.static_mesh_component
        comp.modify()
        if label=='Valley_and_Distant_Ranges':
            comp.set_cast_shadow(False)
        for index,_ in enumerate(comp.static_mesh.get_editor_property('static_materials')):
            comp.set_material(index,packed_snow if label=='Playable_Relief' else distant)
    winter_settings(unreal.load_asset(PACK+'/MPC/MPC_Global'))
    scenery = details(json.loads((SOURCE/'winter_layout.json').read_text()),mat,distant_spruce())
    atmosphere()
    crystal_lights()
    crystal_emissive()
    clearing_light(clearing)
    assert levels.save_current_level()
    print('Winter dressing saved with',sum(c.get_instance_count() for c in
        scenery.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent)),'instances')
