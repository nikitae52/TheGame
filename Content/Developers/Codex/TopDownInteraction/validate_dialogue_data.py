"""Reject broken authored graphs without touching the working conversation or game state."""
import unreal,json
from pathlib import Path
checks={}
def choice(text='Ответ',next_id='Missing'):
    c=unreal.TGDialogueChoice();c.set_editor_property('text',text);c.set_editor_property('next_node_id',next_id);return c
def node(id='Start',line='Реплика',choices=[]):
    n=unreal.TGDialogueNode();n.set_editor_property('node_id',id);n.set_editor_property('line',line);n.set_editor_property('choices',choices);return n
def valid(asset):
    result=asset.validate_dialogue()
    # Unreal's Python wrapper uses the bool return as success: output string or None.
    return bool(result[0]) if isinstance(result,tuple) else result is not None
data=unreal.load_asset('/Game/Prototype/Dialogue/DA_RecruiterDialogue')
checks['authored_recruiter_graph_valid']=valid(data)
bad=unreal.TGDialogueAsset()
checks['empty_graph_rejected']=not valid(bad)
bad.set_editor_property('EntryNodeId','Start')
bad.set_editor_property('Nodes',[node(choices=[choice()])])
checks['missing_transition_rejected']=not valid(bad)
bad.set_editor_property('Nodes',[node(choices=[choice(next_id='Start')])])
checks['intentional_loop_allowed']=valid(bad)
bad.set_editor_property('Nodes',[node(),node()])
checks['duplicate_ids_rejected']=not valid(bad)
bad.set_editor_property('Nodes',[node(line='')])
checks['empty_line_rejected']=not valid(bad)
bad.set_editor_property('Nodes',[node(choices=[choice(text='',next_id='Start')])])
checks['empty_answer_rejected']=not valid(bad)
bad.set_editor_property('Nodes',[node()])
checks['terminal_node_with_close_button_allowed']=valid(bad)
bad.set_editor_property('EntryNodeId','Missing')
checks['missing_entry_rejected']=not valid(bad)
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TopDownInteraction'
(out/'dialogue_data_validation.json').write_text(json.dumps({'passed':all(checks.values()),'checks':checks},indent=2),encoding='utf-8')
assert all(checks.values()),checks
print('DIALOGUE_DATA_VALIDATION',json.dumps(checks))
