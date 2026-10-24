"""Send a versioned UI command to an explicitly opted-in, offscreen game instance."""
import argparse,json,pathlib,time,sys
sys.stdout.reconfigure(encoding='utf-8')
p=argparse.ArgumentParser();p.add_argument('directory');p.add_argument('command');p.add_argument('--revision',type=int);a=p.parse_args()
root=pathlib.Path(a.directory).resolve();state=json.loads((root/'state.json').read_text(encoding='utf-8-sig'))
command=dict(id=state['commandId']+1,command=a.command,revision=state['revision'] if a.revision is None else a.revision)
temp=root/'command.tmp';temp.write_text(json.dumps(command),encoding='utf-8');temp.replace(root/'command.json')
if a.command=='exit':
    print('Exit command queued; verify that the isolated process terminates.');raise SystemExit(0)
for _ in range(100):
    time.sleep(.1)
    try:
        current=json.loads((root/'state.json').read_text(encoding='utf-8-sig'))
        if current['commandId']==command['id']:
            print(json.dumps(current,ensure_ascii=False,indent=2))
            if current['status'].startswith('stale;'):raise SystemExit('Stale UI command was not applied')
            break
    except (OSError,json.JSONDecodeError):pass
else:raise SystemExit('No command receipt; inspect the actual instance before retrying')
