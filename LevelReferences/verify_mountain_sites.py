"""Verify saved placements, sight lines and directed gameplay routes in the editor."""
import json
from pathlib import Path
import unreal

out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'MountainTraverse'
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert world.get_name()=='L_MountainTraverse_Blockout'
level_actors={a.get_actor_label():a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()}
cluster_type=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/MountainTraverse/Blueprints/BP_ArcaneCrystalCluster')
prototype_mesh=unreal.get_default_object(cluster_type).static_mesh_component.static_mesh
clusters=[a for a in level_actors.values() if a.get_class()==cluster_type]
assert prototype_mesh and len(clusters)==3
assert all(level_actors[f'Crystal_{n:02d}_Cluster'].static_mesh_component.static_mesh==prototype_mesh for n in (1,2))
seal=level_actors['Crystal_03_Cluster']
assert seal.static_mesh_component.static_mesh.get_name()=='SM_MT_CrystalSeal'
encounters=[level_actors['MountainPatrol_'+suffix] for suffix in 'ABC']
assert [str(a.get_editor_property('EncounterId')) for a in encounters]==['MT_Patrol_A','MT_Patrol_B','MT_Patrol_C']
for n,enemy in enumerate(encounters,1):
    site=level_actors[f'Crystal_{n:02d}_Cluster']
    assert site.guardian_id==enemy.get_editor_property('EncounterId')
    assert (site.get_actor_location()-enemy.get_actor_location()).length()<1000
    assert unreal.SystemLibrary.get_component_bounds(site.static_mesh_component)[1].z>500
    assert site.rubble.static_mesh and site.hint.get_editor_property('widget_class')
points={}
for filename in ['landmarks.json','site_positions.json']:
    points.update({key:unreal.Vector(*xyz) for key,xyz in json.loads((out/filename).read_text()).items()})

def surface_point(key):
    p=points[key]
    result=unreal.NavigationSystemV1.project_point_to_navigation(world,p,None,None,unreal.Vector(100,100,155))
    assert result is not None,(key,p)
    return result

def find_route(start,goal):
    return unreal.NavigationSystemV1.find_path_to_location_synchronously(world,surface_point(start),surface_point(goal))

def route(start,goal):
    path=find_route(start,goal)
    assert path and path.is_valid() and not path.is_partial(),(start,goal)
    return round(path.get_path_length()*.01,1)

chain=['Camp_Start','Encounter_A','Overlook','Route_Junction','Crystal_01','Encounter_B','Crystal_02',
       'Encounter_C','Guardian_C']
exit_chain=['Crystal_03','Drop_Upper','Drop_Lower','Shortcut_Bend','Route_Junction']
legs=list(zip(chain,chain[1:]))+list(zip(exit_chain,exit_chain[1:]))+[
    ('Camp_Start','Camp_Recruiter'),('Camp_Start','Camp_DigNPC'),('Camp_DigNPC','Dig_Shelf'),
    ('Overlook','Overlook_Tip'),('Overlook_Tip','Route_Junction'),('Crystal_03','Route_Junction')]
distances={a+' > '+b:route(a,b) for a,b in legs}
for start in ('Guardian_C','Route_Junction','Drop_Lower'):
    path=find_route(start,'Crystal_03')
    assert not path or not path.is_valid() or path.is_partial(),(start,'intact seal can be bypassed')
# A capsule may land to either side of the link. The cave floor must reach both banks.
for key in ('Drop_Upper','Drop_Lower'):
    for offset in (-195,195):
        p=points[key]+unreal.Vector(offset,0,0)
        floor_hit=unreal.SystemLibrary.line_trace_single(world,p+unreal.Vector(0,0,95),p-unreal.Vector(0,0,95),
            unreal.TraceTypeQuery.ECC_VISIBILITY,True,[],unreal.DrawDebugTrace.NONE,False)
        assert floor_hit and floor_hit.to_tuple()[0],(key,offset,'missing cave floor')
seen={}
third=level_actors['Crystal_03_Cluster']
target=third.get_actor_transform().transform_location(unreal.Vector(-59,25,335))
headroom=unreal.SystemLibrary.line_trace_single(world,target+unreal.Vector(0,0,5),target+unreal.Vector(0,0,3000),
    unreal.TraceTypeQuery.ECC_VISIBILITY,True,[third],unreal.DrawDebugTrace.NONE,False)
assert headroom and headroom.to_tuple()[0] and headroom.to_tuple()[5].z>target.z+40,'Missing chamber ceiling above the tip'
for name in ['Camp_Start','Overlook','Route_Junction','Shortcut_Bend','Drop_Lower']:
    for height in [165,780]:
        start=points[name]+unreal.Vector(0,0,height)
        # A boom inside the gallery retracts against the roof before reaching full height.
        if height>165:
            roof=unreal.SystemLibrary.line_trace_single(world,points[name]+unreal.Vector(0,0,165),start,
                unreal.TraceTypeQuery.ECC_CAMERA,False,[],unreal.DrawDebugTrace.NONE,False)
            if roof and roof.to_tuple()[0]:
                start=roof.to_tuple()[5]-unreal.Vector(0,0,18)
        hit=unreal.SystemLibrary.line_trace_single(world,start,target,unreal.TraceTypeQuery.ECC_VISIBILITY,
            True,[level_actors['Crystal_03_Cluster']],unreal.DrawDebugTrace.NONE,False)
        seen[name+' '+str(height)]=bool(hit and hit.to_tuple()[0])
        if name=='Camp_Start':
            for mouth,xy in [('in',(4700,6100,4800)),('out',(6750,3700,4300))]:
                ray=unreal.SystemLibrary.line_trace_single(world,start,unreal.Vector(*xy),unreal.TraceTypeQuery.ECC_VISIBILITY,
                    True,[],unreal.DrawDebugTrace.NONE,False)
                seen['camp to portal '+mouth+' '+str(height)]=bool(ray and ray.to_tuple()[0])
models={}
for name in ['Camp_RecruitingOfficer','Camp_TreasureQuestGiver']:
    mesh=next(c for c in level_actors[name].get_components_by_class(unreal.SkeletalMeshComponent) if c.get_name() in ('NPCMesh','VillagerMesh'))
    origin,extent,_=unreal.SystemLibrary.get_component_bounds(mesh)
    models[name]=[mesh.skeletal_mesh_asset.get_path_name(),round(extent.z*2,1),
                  round(origin.z-extent.z-level_actors[name].get_actor_location().z,1)]
checks={'routes_m':distances,'crystal_occluded':seen,'models':models}
(out/'gameplay_routes.json').write_text(json.dumps(checks,indent=2))
print(checks)
assert all(seen.values()),seen
assert distances['Drop_Upper > Drop_Lower']<12 and 16<distances['Overlook > Overlook_Tip']<23,distances
assert '/Peasant/' in models['Camp_TreasureQuestGiver'][0] and '/Archer/' in models['Camp_RecruitingOfficer'][0],models
for label in models:
    assert any('FaceMesh' in c.skeletal_mesh_asset.get_name() for c in level_actors[label].get_components_by_class(unreal.SkeletalMeshComponent) if c.skeletal_mesh_asset)
