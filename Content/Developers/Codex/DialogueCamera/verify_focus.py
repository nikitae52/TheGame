import unreal,json,zipfile,hashlib
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out=root/'Content/Developers/Codex/DialogueCamera'
def controls(bp):
    tree=next(o for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_outer()==bp)
    return {unreal.Object.get_name(w):w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
def anchors(slot):
    a=slot.get_anchors();return [a.minimum.x,a.minimum.y,a.maximum.x,a.maximum.y]
def offsets(slot):
    a=slot.get_offsets();return [a.left,a.top,a.right,a.bottom]
dialogue=unreal.load_asset('/Game/Prototype/UI/Dialogue/WBP_Dialogue')
shop=unreal.load_asset('/Game/UI/RecruitmentShop/WBP_RecruitmentShop')
dc,sc=controls(dialogue),controls(shop)
d,s=dc['DialogueScreenFit'],sc['ShopScreenFit']
ds,ss=dc['DialogueDesignSize'],sc['ShopDesignSize']
checks={
    'matching_fit_anchors':anchors(d.slot)==anchors(s.slot),
    'matching_fit_offsets':offsets(d.slot)==offsets(s.slot),
    'matching_stretch':d.get_editor_property('stretch')==s.get_editor_property('stretch') and d.get_editor_property('stretch_direction')==s.get_editor_property('stretch_direction'),
    'matching_design_size':all(ds.get_editor_property(p)==ss.get_editor_property(p) for p in ['width_override','height_override']),
    'matching_slot_alignment':all(ds.slot.get_editor_property(p)==ss.slot.get_editor_property(p) for p in ['horizontal_alignment','vertical_alignment']),
    'dialogue_frame_matches_shop_height':dc['DialogueFrame'].slot.get_size().y==ss.get_editor_property('height_override'),
    'right_region_left_for_speaker':dc['DialogueFrame'].slot.get_size().x<ds.get_editor_property('width_override')*.6,
}
errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(dialogue)}
checks['no_dialogue_graph_errors']=not any(errors.values())
for name,path in [('camera_runtime',out/'focus_runtime.json'),('dialogue_regression',out.parent/'TopDownInteraction/dialogue_runtime.json')]:
    result=json.loads(path.read_text(encoding='utf-8'));checks[name]=result['passed'] and all(result['checks'].values())
with zipfile.ZipFile(root/'docs/rollback/before_dialogue_camera_2026-11-21.zip') as z:
    manifest=json.loads(z.read('manifest.json'))
    checks['checkpoint_verified']=z.testzip() is None and all(hashlib.sha256(z.read(n)).hexdigest()==v['sha256'] for n,v in manifest['files'].items())
    path='Content/UI/RecruitmentShop/WBP_RecruitmentShop.uasset'
    checks['recruitment_designer_unchanged']=hashlib.sha256((root/path).read_bytes()).hexdigest()==manifest['files'][path]['sha256']
build=(root/'Saved/DialogueCameraBuild.txt').read_bytes()
checks['native_build_succeeded']='Result: Succeeded' in build.decode('utf-16' if build.startswith(b'\xff\xfe') else 'utf-8',errors='replace')
checks['no_unsaved_maps']=not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
checks['no_unsaved_assets']=not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
report={'passed':all(checks.values()),'checks':checks,'errors':errors,'height':ss.get_editor_property('height_override')}
(out/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
assert report['passed'],report
print('DIALOGUE_CAMERA_VERIFIED',json.dumps(checks))
