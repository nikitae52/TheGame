"""Export this thread's user messages and final answers without tool/internal data."""
import os,json,sys,shutil,hashlib
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8')
root=Path(__file__).resolve().parents[3]
assert root.name=='Content' and root.parent.name=='FriendGame',root
out=root/'Developers/Codex/Notes'
out.mkdir(parents=True,exist_ok=True)
sid=os.environ.get('CODEX_THREAD_ID')
matches=[p for p in (Path.home()/'.codex/sessions/2026/11/12').glob('*.jsonl') if sid and sid in p.name]
assert len(matches)==1,'Expected the current thread log only'
messages=[]
for line in matches[0].read_text(encoding='utf-8').splitlines():
    try: row=json.loads(line)
    except json.JSONDecodeError: continue
    if row.get('type')!='response_item': continue
    p=row.get('payload',{})
    if p.get('type')!='message': continue
    role=p.get('role')
    if role!='user' and not (role=='assistant' and (p.get('phase')=='final_answer' or p.get('channel')=='final')): continue
    body='\n'.join(c.get('text','') for c in p.get('content',[]) if c.get('type') in ('input_text','output_text','text'))
    if not body or (role=='user' and body.lstrip().startswith('<environment_context>')): continue
    messages.append((role,body))
last_request='Ладно, Пока запиши нашу переписку и прогресс куда то'
cutoff=max(i for i,(role,body) in enumerate(messages) if role=='user' and body==last_request)
messages=messages[:cutoff+1]
assert messages[0][1]=='Продолжаем работать над прототипом игры. где можно глянуть логику блюпринта для начала боя'
header='''# Переписка об инкаунтерах, преследовании и возвращении — 12.11.2026

Дословно сохранены сообщения пользователя и итоговые ответы ассистента из текущей беседы, с исходным Markdown и опечатками. Включены отдельные уточнения, начинающиеся с «+». Промежуточные сообщения о ходе работы, вызовы инструментов, их результаты и технические инструкции окружения не включены.

Запись охватывает беседу от вопроса о начале боя до запроса о сохранении включительно. Объяснения и диагнозы ниже отражают состояние на момент каждого ответа, включая промежуточные ошибки и позднее отменённые действия. Актуальное состояние: [ENCOUNTERS_PROGRESS_2026-11-12.md](ENCOUNTERS_PROGRESS_2026-11-12.md).

'''
parts=[header]
for i,(role,body) in enumerate(messages,1):
    label='Пользователь' if role=='user' else 'Ассистент'
    parts.append(f'---\n\n## {i:02d}. {label}\n\n{body}\n\n')
transcript=out/'CHAT_ENCOUNTERS_2026-11-12.md'
transcript.write_text(''.join(parts),encoding='utf-8')
# Verify that every exported body is still present verbatim and in order.
saved=transcript.read_text(encoding='utf-8'); cursor=0
for role,body in messages:
    found=saved.find(body,cursor)
    assert found>=0,'Missing transcript body'
    cursor=found+len(body)
audit_source=root/'Developers/Codex/EncounterSetup/current_readonly_audit.json'
audit_target=out/'ENCOUNTER_AUDIT_2026-11-12.json'
shutil.copy2(audit_source,audit_target)
audit=json.loads(audit_target.read_text(encoding='utf-8'))
nodes={n['name']:n for n in audit['nodes']}
def pin(node,name): return next(p for p in nodes[node]['pins'] if p['name']==name)
assert pin('K2Node_IfThenElse_2','Condition')['links']==['K2Node_PromotableOperator_1.ReturnValue']
assert pin('K2Node_IfThenElse_9','Condition')['links']==['K2Node_CommutativeAssociativeBinaryOperator_1.ReturnValue']
assert pin('K2Node_PromotableOperator_5','B')['value']=='300.000000'
assert pin('K2Node_PromotableOperator_6','B')['value']=='800.000000'
report={'date':'2026-11-12','user_messages':sum(role=='user' for role,body in messages),'assistant_final_answers':sum(role=='assistant' for role,body in messages),'verbatim_messages_checked':len(messages),'transcript_sha256':hashlib.sha256(transcript.read_bytes()).hexdigest(),'last_graph_wiring_checked':True,'active_nodes':len(nodes),'blueprint_status':audit['status'],'runtime_after_last_manual_fix_verified':False}
(out/'NOTES_VERIFICATION_2026-11-12.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(report,ensure_ascii=False))
