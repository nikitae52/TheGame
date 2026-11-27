"""Unreal Editor Python. Import the authored terrain and save a separate exploration map."""
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
SOURCE = ROOT / 'Saved/MountainTraverse'
FOLDER = '/Game/Prototype/MountainTraverse'
MAP = FOLDER + '/Maps/L_MountainTraverse_Blockout'
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
loading = unreal.EditorLoadingAndSavingUtils
assert not levels.is_in_play_in_editor()
UPDATE = globals().pop('MT_UPDATE',False)
assert UPDATE == assets.does_asset_exist(MAP), 'Use MT_UPDATE=True only to revise the existing blockout'
if UPDATE:
    assert editor.get_editor_world().get_path_name().split('.')[0]==MAP, 'Open the blockout map first'
assert not loading.get_dirty_map_packages() and all(p.get_name().startswith(FOLDER+'/') for p in loading.get_dirty_content_packages()), 'Existing unsaved edits'

playground_mode = assets.load_blueprint_class('/Game/Prototype/NavigationTest/Blueprints/BP_NavigationPlaygroundGameMode')
assert playground_mode
landmarks = {name:unreal.Vector(*point) for name,point in json.loads((SOURCE/'landmarks.json').read_text()).items()}


def flat_material(name, rgb):
    path = FOLDER + '/Materials'
    if assets.does_asset_exist(path+'/'+name):
        return assets.load_asset(path+'/'+name)
    material = tools.create_asset(name,path,unreal.Material,unreal.MaterialFactoryNew())
    rgb_node = unreal.MaterialEditingLibrary.create_material_expression(material,unreal.MaterialExpressionConstant3Vector)
    rgb_node.set_editor_property('constant',unreal.LinearColor(*rgb,1.0))
    unreal.MaterialEditingLibrary.connect_material_property(rgb_node,'',unreal.MaterialProperty.MP_BASE_COLOR)
    rough = unreal.MaterialEditingLibrary.create_material_expression(material,unreal.MaterialExpressionConstant)
    rough.set_editor_property('r',0.92)
    unreal.MaterialEditingLibrary.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.MaterialEditingLibrary.recompile_material(material)
    return material


def import_mesh(name, collision):
    options=unreal.FbxImportUI()
    for key,val in dict(automated_import_should_detect_type=False,mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH,
                        import_materials=False,import_textures=False).items():
        options.set_editor_property(key,val)
    for key,val in dict(auto_generate_collision=False,combine_meshes=True,generate_lightmap_u_vs=False,
                        normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_COMPUTE_NORMALS).items():
        options.static_mesh_import_data.set_editor_property(key,val)
    task=unreal.AssetImportTask()
    path=FOLDER + '/Meshes'
    mesh = assets.load_asset(path+'/'+name) if assets.does_asset_exist(path+'/'+name) else None
    if not mesh or UPDATE:
        for key,val in dict(filename=str(SOURCE/(name+'.obj')),destination_path=path,
                            automated=True,save=False,replace_existing=UPDATE,options=options).items():
            task.set_editor_property(key,val)
        tools.import_asset_tasks([task])
        imported=task.get_objects()
        assert len(imported)==1 and isinstance(imported[0],unreal.StaticMesh), imported
        mesh=imported[0]
    slots=mesh.get_editor_property('static_materials')
    print(name, [str(slot.material_slot_name) for slot in slots],mesh.get_bounding_box())
    for i, slot in enumerate(slots):
        role = str(slot.material_slot_name)
        assert role in palette, role
        mesh.set_material(i,palette[role])
    if collision:
        mesh.get_editor_property('body_setup').set_editor_property('collision_trace_flag',unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    return mesh


palette={
    'Shelf':flat_material('M_MT_Shelf',(0.37,0.40,0.43)),
    'Trail':flat_material('M_MT_Trail',(0.30,0.30,0.29)),
    'Stone':flat_material('M_MT_Stone',(0.21,0.24,0.28)),
    'Valley':flat_material('M_MT_Valley',(0.33,0.37,0.40)),
    'Distance':flat_material('M_MT_Distance',(0.40,0.44,0.47)),
}
playable=import_mesh('SM_MT_PlayableRelief',True)
scenery=import_mesh('SM_MT_ValleyAndRanges',False)

if not UPDATE:
    assert levels.new_level(MAP)
world=editor.get_editor_world()
settings=world.get_world_settings()
settings.set_editor_property('default_game_mode',playground_mode)
settings.set_editor_property('kill_z',-7300)


existing = {a.get_actor_label():a for a in actors.get_all_level_actors()} if UPDATE else {}


def spawn(cls, name, folder, pos=None, rot=None):
    position, rotation = pos or unreal.Vector(),rot or unreal.Rotator()
    actor=existing.get(name)
    if actor:
        assert (isinstance(actor,cls) if isinstance(cls,type) else actor.get_class()==cls),name
        actor.set_actor_location_and_rotation(position,rotation,False,True)
    else:
        actor=actors.spawn_actor_from_class(cls,position,rotation)
    assert actor,name
    actor.set_actor_label(name)
    actor.set_folder_path('MountainTraverse/'+folder)
    return actor


for name,model,collision in [('Playable_Relief',playable,True),('Valley_and_Distant_Ranges',scenery,False)]:
    a=spawn(unreal.StaticMeshActor,name,'01 Terrain')
    a.static_mesh_component.set_static_mesh(model)
    a.static_mesh_component.set_collision_profile_name('BlockAll' if collision else 'NoCollision')
    a.static_mesh_component.set_editor_property('can_ever_affect_navigation',collision)

start=landmarks['Camp_Start']+unreal.Vector(0,0,90)
spawn(unreal.PlayerStart,'PlayerStart_Camp','00 Setup',start,unreal.Rotator(yaw=101))
for name,position in landmarks.items():
    folder=('02 Camp' if name.startswith('Camp') or name.startswith('Dig') else
            '03 Route and Overlook' if name in ('Overlook','Overlook_Tip','Route_Junction','Shortcut_Bend') else '04 Encounter and Crystal Sites')
    spawn(unreal.TargetPoint,name,folder,position+unreal.Vector(0,0,35))

sun=spawn(unreal.DirectionalLight,'Relief_Key_Light','00 Setup',unreal.Vector(0,0,24000),unreal.Rotator(pitch=-48,yaw=18))
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sun.light_component.set_intensity(3.3)
sky=spawn(unreal.SkyLight,'Sky_Fill','00 Setup',unreal.Vector(0,0,10500))
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property('real_time_capture',True)
sky.light_component.set_intensity(1.15)
spawn(unreal.SkyAtmosphere,'Sky','00 Setup')
fog=spawn(unreal.ExponentialHeightFog,'Valley_Depth','00 Setup',unreal.Vector(0,0,-3300))
fog.get_component_by_class(unreal.ExponentialHeightFogComponent).set_fog_density(0.012)
post=spawn(unreal.PostProcessVolume,'Blockout_Exposure','00 Setup')
post.set_editor_property('unbound',True)
exposure=post.get_editor_property('settings')
for name in ('min','max'):
    exposure.set_editor_property('override_auto_exposure_'+name+'_brightness',True)
    exposure.set_editor_property('auto_exposure_'+name+'_brightness',0.)
post.set_editor_property('settings',exposure)


def camera(name, pos, target, fov):
    p=unreal.Vector(*pos)
    rotation=unreal.MathLibrary.find_look_at_rotation(p,unreal.Vector(*target))
    a=spawn(unreal.CameraActor,name,'05 Review Cameras',p,rotation)
    a.set_editor_property('is_editor_only_actor',True)
    a.camera_component.set_editor_property('field_of_view',fov)
    return rotation


overview=(-18800,-23500,29000)
view=camera('CAM_01_Overview',overview,(-100,-350,2450),56.)
overlook=landmarks['Overlook_Tip']
camera('CAM_02_Overlook',(overlook.x-520,overlook.y-190,overlook.z+205),(29000,1000,-650),76.)
camera('CAM_03_Approach',(-3250,-6280,1300),(-1000,-5100,1540),75.)
nav=spawn(unreal.NavMeshBoundsVolume,'NavMesh_Playable_Shelves','00 Setup',unreal.Vector(-350,-500,2500))
nav.set_actor_scale3d(unreal.Vector(84,104,39))
navsys=unreal.NavigationSystemV1.get_navigation_system(world)
assert navsys
site_script = ROOT/'LevelReferences/place_mountain_sites.py'
exec(compile(site_script.read_text(encoding='utf-8'),str(site_script),'exec'))
boundary_script = ROOT/'LevelReferences/place_mountain_boundaries.py'
boundary_scope = {}
exec(compile(boundary_script.read_text(encoding='utf-8'),str(boundary_script),'exec'),boundary_scope)
boundary_scope['place_mountain_boundaries']()
camp_script = ROOT/'LevelReferences/place_mountain_camp.py'
camp_scope = {}
exec(compile(camp_script.read_text(encoding='utf-8'),str(camp_script),'exec'),camp_scope)
camp_scope['place_mountain_camp'](world)
navsys.on_navigation_bounds_updated(nav)
unreal.SystemLibrary.execute_console_command(world,'RebuildNavigation')
editor.set_level_viewport_camera_info(unreal.Vector(*overview),view)
for asset in [*palette.values(),playable,scenery]:
    assert assets.save_loaded_asset(asset,False), asset.get_path_name()
assert levels.save_current_level()
print('Mountain Traverse saved:',world.get_path_name(),len(actors.get_all_level_actors()),'actors')
