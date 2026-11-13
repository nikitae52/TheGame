"""Read live recruitment Blueprints, including unsaved graph edits. Never compile/save."""
import json
from pathlib import Path
import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
assert project.name == 'FriendGame'
editor = unreal.BlueprintEditorLibrary
pins = unreal.BlueprintGraphPinLibrary
all_nodes = list(unreal.ObjectIterator(unreal.K2Node))
paths = [
    '/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController',
    '/Game/Prototype/NPC/BP_RecruiterNPC',
    '/Game/Prototype/UI/WBP_RecruitmentMenu',
]
report = {}
for path in paths:
    bp = unreal.load_asset(path)
    if not bp:
        report[path] = {'exists': False}
        continue
    info = {'exists': True, 'graphs': []}
    try:
        info['status'] = str(bp.get_editor_property('status'))
    except Exception:
        pass
    for graph in editor.list_graphs(bp):
        g = {'name': graph.get_name(), 'nodes': []}
        for node in all_nodes:
            if node.get_outer() != graph:
                continue
            n = {'name': node.get_name(), 'title': editor.get_node_title(node), 'class': node.get_class().get_name(), 'position': str(editor.get_node_pos(node)), 'pins': []}
            for pin in editor.list_all_pins(node):
                n['pins'].append({
                    'name': str(pins.get_pin_name(pin)),
                    'direction': str(pins.get_pin_direction(pin)),
                    'type': str(pins.get_pin_type_display_string(pin)),
                    'value': pins.get_pin_value(pin),
                    'links': [pins.get_owning_node(p).get_name() + '.' + str(pins.get_pin_name(p)) for p in pins.list_connected_pins(pin)],
                })
            g['nodes'].append(n)
        info['graphs'].append(g)
    generated = unreal.EditorAssetLibrary.load_blueprint_class(path)
    if generated:
        defaults = unreal.get_default_object(generated)
        for prop in ('CurrentRecruiter', 'is_focusable'):
            try:
                info[prop] = str(defaults.get_editor_property(prop))
            except Exception:
                pass
    if 'BP_RecruiterNPC' in path:
        lib = unreal.SubobjectDataBlueprintFunctionLibrary
        info['components'] = []
        seen = set()
        for handle in unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem).k2_gather_subobject_data_for_blueprint(bp):
            obj = lib.get_object_for_blueprint(lib.get_data(handle), bp)
            if obj and obj.get_path_name() not in seen:
                seen.add(obj.get_path_name())
                c = {'name': obj.get_name(), 'class': obj.get_class().get_name()}
                if isinstance(obj, unreal.SphereComponent):
                    c.update(radius=obj.get_unscaled_sphere_radius(), collision=str(obj.get_collision_enabled()), pawn=str(obj.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)), overlap=obj.get_editor_property('generate_overlap_events'))
                info['components'].append(c)
    report[path] = info
out = project / 'Saved/NPCHeadFit/recruitment_audit.json'
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf-8')
print('Read-only recruitment audit written.')
