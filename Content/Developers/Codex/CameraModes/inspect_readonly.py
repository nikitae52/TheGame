import unreal, json
from pathlib import Path

out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/CameraModes'
out.mkdir(parents=True, exist_ok=True)
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
loading = unreal.EditorLoadingAndSavingUtils
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
r = {'world': world.get_path_name(), 'playing': level.is_in_play_in_editor(),
     'dirty_maps': [p.get_name() for p in loading.get_dirty_map_packages()],
     'dirty_assets': [p.get_name() for p in loading.get_dirty_content_packages()]}

def node_info(n):
    return {'name': n.get_name(), 'title': n.get_node_title(), 'class': n.get_class().get_name(),
            'position': str(n.get_node_pos()),
            'pins': [{'name': str(p.get_pin_name()), 'value': p.get_pin_value(),
                      'links': [c.get_owning_node().get_name() + '.' + str(c.get_pin_name()) for c in p.list_connected_pins()]}
                     for p in n.list_all_pins()]}

for label, path in [('hero', '/Game/Tests/GilbertLumi/IdleStance01/System/BP_Gilbert_LocomotionPlayer'),
                    ('controller', '/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')]:
    bp = unreal.load_asset(path)
    g = unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp, 'EventGraph')
    cdo = unreal.get_default_object(bp.generated_class())
    info = {'path': path, 'status': str(bp.get_editor_property('status')), 'nodes': [node_info(n) for n in g.list_all_nodes()]}
    if label == 'hero':
        info['components'] = []
        for comp in cdo.get_components_by_class(unreal.ActorComponent):
            props = {}
            for key in ('target_arm_length', 'use_pawn_control_rotation', 'do_collision_test', 'probe_channel', 'probe_size', 'relative_rotation', 'relative_location', 'enable_camera_lag', 'camera_lag_speed'):
                try: props[key] = str(comp.get_editor_property(key))
                except Exception: pass
            info['components'].append({'name': comp.get_name(), 'class': comp.get_class().get_name(), 'props': props})
        info['actions'] = [n for n in g.list_available_nodes([]) if any(s in n.lower() for s in ('keyboard', 'inputkey', 'flipflop', 'flip flop'))]
    r[label] = info
r['api'] = {name: {n: str(getattr(getattr(unreal, name), n).__doc__) for n in dir(getattr(unreal, name))
                          if any(s in n for s in ('graph', 'variable', 'input', 'pin_type', 'key', 'event')) and not n.startswith('_')}
            for name in ('BlueprintGraphEditor', 'BlueprintEditorLibrary', 'K2Node_InputKey', 'K2Node')}
(out / 'before.json').write_text(json.dumps(r, indent=2), encoding='utf-8')
print(json.dumps({k: v for k, v in r.items() if k not in ('hero','controller','api')}))
print('Hero components:', json.dumps(r['hero']['components']))
print('Graph snapshot saved; hero nodes:', len(r['hero']['nodes']), 'controller nodes:', len(r['controller']['nodes']))
