"""Import and place the Kenney Survival Kit camp props on Mountain Traverse."""
from pathlib import Path
import zipfile

import unreal


ASSETS = '/Game/Prototype/MountainTraverse/Camp'
SOURCE = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'MountainTraverse'
PROPS = {'tent-canvas':'SM_MT_CampTent','campfire-pit':'SM_MT_CampfirePit'}


def prepare_kenney_sources():
    staging = SOURCE/'CampProps'
    staging.mkdir(exist_ok=True)
    with zipfile.ZipFile(SOURCE/'kenney_survival-kit.zip') as archive:
        folder = 'Models/OBJ format/'
        (staging/'T_MT_KenneyCampColors.png').write_bytes(archive.read(folder+'Textures/colormap.png'))
        (staging/'License.txt').write_bytes(archive.read('License.txt'))
        (staging/'camp.mtl').write_text('newmtl CampColors\nKd 1 1 1\n',encoding='ascii')
        for original,name in PROPS.items():
            lines = ['mtllib camp.mtl',f'o {name}']
            for entry in archive.read(folder+original+'.obj').decode('utf-8-sig').splitlines():
                parts = entry.split()
                if not parts:
                    continue
                key,*values = parts
                if key=='v':
                    x,y,z = map(float,values[:3])
                    lines.append(f'v {100*z:.6f} {-100*x:.6f} {100*y:.6f}')
                elif key=='vt':
                    lines.append(entry)
                elif key=='usemtl':
                    lines.append('usemtl CampColors')
                elif key=='f':
                    indices = ['/'.join(value.split('/')[:2]) for value in reversed(values)]
                    lines.append('f '+' '.join(indices))
            (staging/(name+'.obj')).write_text('\n'.join(lines)+'\n',encoding='ascii')
    return staging


def camp_assets():
    assets = unreal.EditorAssetLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    if all(assets.does_asset_exist(ASSETS+'/'+name) for name in PROPS.values()):
        return {key:assets.load_asset(ASSETS+'/'+name) for key,name in PROPS.items()}
    staging = prepare_kenney_sources()

    def import_asset(file,options=None):
        task = unreal.AssetImportTask()
        for key,value in dict(filename=str(file),destination_path=ASSETS,automated=True,save=False,options=options).items():
            task.set_editor_property(key,value)
        tools.import_asset_tasks([task])
        asset, = task.get_objects()
        return asset

    texture = assets.load_asset(ASSETS+'/T_MT_KenneyCampColors') if assets.does_asset_exist(ASSETS+'/T_MT_KenneyCampColors') else import_asset(staging/'T_MT_KenneyCampColors.png')
    assert assets.save_loaded_asset(texture,False)
    mat = assets.load_asset(ASSETS+'/M_MT_CampProps') if assets.does_asset_exist(ASSETS+'/M_MT_CampProps') else None
    if not mat:
        mat = tools.create_asset('M_MT_CampProps',ASSETS,unreal.Material,unreal.MaterialFactoryNew())
        mat.set_editor_property('two_sided',True)
        library = unreal.MaterialEditingLibrary
        sample = library.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-440,-90)
        sample.set_editor_property('texture',texture)
        assert library.connect_material_property(sample,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
        roughness = library.create_material_expression(mat,unreal.MaterialExpressionConstant,-360,160)
        roughness.set_editor_property('r',.86)
        assert library.connect_material_property(roughness,'',unreal.MaterialProperty.MP_ROUGHNESS)
        library.recompile_material(mat)
        assert assets.save_loaded_asset(mat,False)
    options = unreal.FbxImportUI()
    for key,value in dict(automated_import_should_detect_type=False,mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH,
                          import_materials=False,import_textures=False).items():
        options.set_editor_property(key,value)
    for key,value in dict(auto_generate_collision=False,combine_meshes=True,generate_lightmap_u_vs=False,
                          normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_COMPUTE_NORMALS).items():
        options.static_mesh_import_data.set_editor_property(key,value)
    result = {}
    for key,name in PROPS.items():
        path = ASSETS+'/'+name
        mesh = assets.load_asset(path) if assets.does_asset_exist(path) else import_asset(staging/(name+'.obj'),options)
        assert isinstance(mesh,unreal.StaticMesh)
        for i,_ in enumerate(mesh.get_editor_property('static_materials')):
            mesh.set_material(i,mat)
        mesh.get_editor_property('body_setup').set_editor_property('collision_trace_flag',unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        assert assets.save_loaded_asset(mesh,False)
        result[key] = mesh
    return result


def place_mountain_camp(world):
    actor_api = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actors = {actor.get_actor_label():actor for actor in actor_api.get_all_level_actors()}
    mesh_assets = camp_assets()

    def place(cls,label,position,yaw=0):
        rotation = unreal.Rotator(yaw=yaw)
        actor = actors.get(label) or actor_api.spawn_actor_from_class(cls,position,rotation)
        assert actor,label
        actor.modify()
        actor.set_actor_label(label)
        actor.set_folder_path('MountainTraverse/02 Camp')
        actor.set_actor_location_and_rotation(position,rotation,False,True)
        return actor

    terrain = actors['Playable_Relief']
    ignored = [actor for actor in actors.values() if actor != terrain]

    def ground(x,y):
        hit = unreal.SystemLibrary.line_trace_single(world,unreal.Vector(x,y,2200),unreal.Vector(x,y,-2000),
            unreal.TraceTypeQuery.ECC_VISIBILITY,True,ignored,unreal.DrawDebugTrace.NONE,False)
        assert hit and hit.to_tuple()[9]==terrain,(x,y)
        return hit.to_tuple()[5]

    fire_xy = (-4675,-9270)
    campfire_ground = ground(*fire_xy)
    for label,key,xy,yaw,height in (
            ('Camp_Tent','tent-canvas',(-4550,-8820),-22,222),
            ('Camp_Campfire','campfire-pit',fire_xy,18,46)):
        mesh = mesh_assets[key]
        bounds = mesh.get_bounding_box()
        scale = height/(bounds.max.z-bounds.min.z)
        position = ground(*xy)-unreal.Vector(0,0,bounds.min.z*scale+4)
        actor = place(unreal.StaticMeshActor,label,position,yaw)
        actor.set_actor_scale3d(unreal.Vector(scale,scale,scale))
        actor.static_mesh_component.set_static_mesh(mesh)
        actor.static_mesh_component.set_collision_profile_name('BlockAll')
        actor.static_mesh_component.set_editor_property('can_ever_affect_navigation',True)
    fire_point = campfire_ground+unreal.Vector(0,0,23)
    fire = place(unreal.NiagaraActor,'Camp_Flames',fire_point)
    fire.set_actor_scale3d(unreal.Vector(.24,.24,.24))
    emitter = fire.get_component_by_class(unreal.NiagaraComponent)
    emitter.set_asset(unreal.load_asset('/Game/Niagara/NiagaraBasic/07-SubUV/NS_BigFire'))
    emitter.set_auto_activate(True)
    torch = place(unreal.PointLight,'Camp_Firelight',fire_point+unreal.Vector(0,0,58))
    light = torch.light_component
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_editor_property('intensity_units',unreal.LightUnits.LUMENS)
    light.set_intensity(350)
    light.set_light_color(unreal.LinearColor(1,.40,.12,1))
    light.set_editor_property('attenuation_radius',650)
    light.set_editor_property('cast_shadows',False)
