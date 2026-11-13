"""Create a separate graybox navigation playground without changing existing assets."""
import unreal,json
from pathlib import Path

project=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
assert project.name=='FriendGame'
out=project/'Content/Developers/Codex/NavigationPlayground'
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
worlds=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
assets=unreal.AssetToolsHelpers.get_asset_tools()
loading=unreal.EditorLoadingAndSavingUtils
map_path='/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground'
gm_path='/Game/Prototype/NavigationTest/Blueprints/BP_NavigationPlaygroundGameMode'
assert not levels.is_in_play_in_editor(), 'Stop Play before creating the level'
assert not loading.get_dirty_map_packages() and not loading.get_dirty_content_packages(), 'Save existing edits before changing levels'
assert not unreal.EditorAssetLibrary.does_asset_exist(map_path), 'Playground already exists; inspect rather than overwrite'
before=worlds.get_editor_world().get_path_name()

def flat_material(name,color):
    folder='/Game/Prototype/NavigationTest/Materials'
    assert not unreal.EditorAssetLibrary.does_asset_exist(folder+'/'+name)
    m=assets.create_asset(name,folder,unreal.Material,unreal.MaterialFactoryNew())
    c=unreal.MaterialEditingLibrary.create_material_expression(m,unreal.MaterialExpressionConstant3Vector)
    c.set_editor_property('constant',unreal.LinearColor(*color,1))
    unreal.MaterialEditingLibrary.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
    rough=unreal.MaterialEditingLibrary.create_material_expression(m,unreal.MaterialExpressionConstant)
    rough.set_editor_property('r',0.9)
    unreal.MaterialEditingLibrary.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.MaterialEditingLibrary.recompile_material(m)
    assert unreal.EditorAssetLibrary.save_loaded_asset(m,False)
    return m

floor_mat=flat_material('M_TestFloor',(0.24,0.27,0.30))
wall_mat=flat_material('M_TestWall',(0.57,0.61,0.66))
green_mat=flat_material('M_Reachable',(0.08,0.55,0.19))
red_mat=flat_material('M_Unreachable',(0.65,0.08,0.055))

factory=unreal.BlueprintFactory()
factory.set_editor_property('parent_class',unreal.GameModeBase)
assert not unreal.EditorAssetLibrary.does_asset_exist(gm_path)
gm=assets.create_asset('BP_NavigationPlaygroundGameMode','/Game/Prototype/NavigationTest/Blueprints',unreal.Blueprint,factory)
assert gm
unreal.BlueprintEditorLibrary.compile_blueprint(gm)
cdo=unreal.get_default_object(gm.generated_class())
pawn=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Tests/GilbertLumi/IdleStance01/System/BP_Gilbert_LocomotionPlayer')
controller=unreal.EditorAssetLibrary.load_blueprint_class('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
assert pawn and controller
cdo.set_editor_property('default_pawn_class',pawn)
cdo.set_editor_property('player_controller_class',controller)
unreal.BlueprintEditorLibrary.compile_blueprint(gm)
assert unreal.EditorAssetLibrary.save_loaded_asset(gm,False)

assert levels.new_level(map_path)
world=worlds.get_editor_world()
world.get_world_settings().set_editor_property('default_game_mode',gm.generated_class())
world.get_world_settings().set_editor_property('kill_z',-1000.0)
cube=unreal.load_asset('/Engine/BasicShapes/Cube')
cylinder=unreal.load_asset('/Engine/BasicShapes/Cylinder')
placed=[]
def shape(name,pos,size,material,mesh=None,collision=True):
    a=actors.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(*pos))
    a.set_actor_label(name)
    a.set_folder_path('NavigationTest/Geometry')
    comp=a.static_mesh_component
    comp.set_static_mesh(mesh or cube)
    comp.set_material(0,material)
    comp.set_collision_profile_name('BlockAll' if collision else 'NoCollision')
    a.set_actor_scale3d(unreal.Vector(*(v/100 for v in size)))
    placed.append(name)
    return a
def wall(name,pos,width,depth,height=250):
    return shape(name,(pos[0],pos[1],height/2),(width,depth,height),wall_mat)
def marker(name,x,y,material):
    a=shape(name,(x,y,2),(220,220,4),material,cylinder,False)
    a.set_folder_path('NavigationTest/Targets')
    return a

shape('MainFloor_60x50m',(0,0,-25),(6000,5000,50),floor_mat)
# Thin perimeter walls prevent accidental walking off the main test area.
wall('Boundary_West',(-2970,0),60,5000)
wall('Boundary_East',(2970,0),60,5000)
wall('Boundary_South',(0,-2470),6000,60)
wall('Boundary_North',(0,2470),6000,60)

# Zone 1: a solid transverse wall. The target beyond it requires a detour.
wall('01_DetourWall',(-1800,-650),1600,80)
marker('01_ReachableTarget_BeyondWall',-1800,200,green_mat)

# Zone 2: a floor inside four closed walls. It has navigation but no connecting path.
wall('02_Courtyard_West',(700,-700),60,1060)
wall('02_Courtyard_East',(1700,-700),60,1060)
wall('02_Courtyard_South',(1200,-1200),1060,60)
wall('02_Courtyard_North',(1200,-200),1060,60)
marker('02_UnreachableTarget_ClosedCourtyard',1200,-700,red_mat)

# Zone 3: a 140 cm passage through two large obstacles.
wall('03_Passage_LeftBlock',(-1700,1400),1800,1000)
wall('03_Passage_RightBlock',(240,1400),1800,1000)
marker('03_ReachableTarget_BeyondPassage',-730,2150,green_mat)

# Zone 4: an isolated platform across a 7 m gap, with no bridge or nav links.
shape('04_IslandFloor',(4200,1000,-25),(1000,1200,50),floor_mat)
marker('04_UnreachableTarget_Island',4200,1000,red_mat)
marker('StartMarker',-2400,-1900,green_mat)

start=actors.spawn_actor_from_class(unreal.PlayerStart,unreal.Vector(-2400,-1900,110),unreal.Rotator(pitch=-15,yaw=35))
start.set_actor_label('PlayerStart_Gilbert')
start.set_folder_path('NavigationTest/Setup')

sun=actors.spawn_actor_from_class(unreal.DirectionalLight,unreal.Vector(0,0,1800),unreal.Rotator(pitch=-55,yaw=-35))
sun.set_actor_label('TestSun')
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sun.light_component.set_intensity(5)
sky=actors.spawn_actor_from_class(unreal.SkyLight,unreal.Vector(0,0,300))
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property('real_time_capture',True)
actors.spawn_actor_from_class(unreal.SkyAtmosphere,unreal.Vector())
post=actors.spawn_actor_from_class(unreal.PostProcessVolume,unreal.Vector())
post.set_editor_property('unbound',True)
settings=post.get_editor_property('settings')
settings.set_editor_property('override_auto_exposure_min_brightness',True)
settings.set_editor_property('override_auto_exposure_max_brightness',True)
settings.set_editor_property('auto_exposure_min_brightness',0.0)
settings.set_editor_property('auto_exposure_max_brightness',0.0)
post.set_editor_property('settings',settings)

camera_pos=unreal.Vector(-4200,-5200,7200)
camera_target=unreal.Vector(650,0,0)
camera_rot=unreal.MathLibrary.find_look_at_rotation(camera_pos,camera_target)
camera=actors.spawn_actor_from_class(unreal.CameraActor,camera_pos,camera_rot)
camera.set_actor_label('OverviewCamera_EditorOnly')
camera.set_editor_property('is_editor_only_actor',True)
camera.camera_component.set_editor_property('field_of_view',65.0)

def label(name,text,pos,size=75):
    p=unreal.Vector(*pos)
    a=actors.spawn_actor_from_class(unreal.TextRenderActor,p,unreal.MathLibrary.find_look_at_rotation(p,camera_pos))
    a.set_actor_label(name)
    a.set_folder_path('NavigationTest/Labels')
    comp=a.text_render
    comp.set_text(text)
    comp.set_world_size(size)
    comp.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    comp.set_text_render_color(unreal.Color(255,240,200,255))
    return a
label('Label_01','1  WALL DETOUR',(-1800,-450,350))
label('Label_02','2  CLOSED COURTYARD',(1200,-700,420),65)
label('Label_03','3  NARROW PASSAGE',(-700,1550,420),65)
label('Label_04','4  UNREACHABLE ISLAND',(4200,1000,350),65)
label('Label_Start','START',(-2400,-1900,280),70)

nav=actors.spawn_actor_from_class(unreal.NavMeshBoundsVolume,unreal.Vector(850,0,180))
nav.set_actor_label('NavMesh_NavigationPlayground')
nav.set_folder_path('NavigationTest/Setup')
nav.set_actor_scale3d(unreal.Vector(40,25,4))
navsys=unreal.NavigationSystemV1.get_navigation_system(world)
assert navsys
navsys.on_navigation_bounds_updated(nav)
unreal.SystemLibrary.execute_console_command(world,'RebuildNavigation')
worlds.set_level_viewport_camera_info(camera_pos,camera_rot)
assert levels.save_current_level()
report={'map':map_path,'game_mode':gm_path,'previous_world':before,'actor_count':len(actors.get_all_level_actors()),'geometry':placed,'controller':controller.get_path_name(),'pawn':pawn.get_path_name(),'click_to_move_implemented':False,'camera_toggle_implemented':False,'targets':{'start':[-2400,-1900,0],'detour':[-1800,200,0],'courtyard':[1200,-700,0],'passage_entry':[-730,650,0],'passage_exit':[-730,2150,0],'island':[4200,1000,0]},'overview_camera':camera.get_path_name()}
(out/'created.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('Navigation playground created:',map_path,'actors:',report['actor_count'])
