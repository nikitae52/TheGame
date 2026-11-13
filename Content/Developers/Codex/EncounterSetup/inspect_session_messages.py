import os,json,sys
sys.stdout.reconfigure(encoding='utf-8')
from pathlib import Path
sid=os.environ.get('CODEX_THREAD_ID')
folder=Path.home()/'.codex/sessions/2026/11/12'
matches=[p for p in folder.glob('*.jsonl') if sid and sid in p.name]
assert len(matches)==1
stats={}; visible=[]; events=[]; assistants=[]
for line in matches[0].read_text(encoding='utf-8').splitlines():
    try: row=json.loads(line)
    except json.JSONDecodeError: continue
    p=row.get('payload',{})
    if row.get('type')=='response_item' and p.get('type')=='message':
        key=p.get('role','?')+'/'+str(p.get('channel'))
        stats[key]=stats.get(key,0)+1
        if p.get('role')=='assistant':
            assistants.append({'keys':list(p.keys()),'phase':p.get('phase'),'channel':p.get('channel'),'content_types':[c.get('type') for c in p.get('content',[])],'preview':'\n'.join(c.get('text','') for c in p.get('content',[]))[:100]})
        if p.get('role')=='user' or (p.get('role')=='assistant' and p.get('channel')=='final'):
            text='\n'.join(c.get('text','') for c in p.get('content',[]) if c.get('type') in ('input_text','output_text','text'))
            visible.append({'role':p['role'],'channel':p.get('channel'),'preview':text[:100]})
    elif row.get('type')=='event_msg' and p.get('type') in ('user_message','agent_message'):
        events.append({'type':p.get('type'),'phase':p.get('phase'),'keys':list(p.keys())})
print(json.dumps({'stats':stats,'visible':visible,'assistant_examples':assistants[:5]+assistants[-4:],'event_examples':events[-4:]},ensure_ascii=False,indent=2))
