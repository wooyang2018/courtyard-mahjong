"""Exercise the packaged UMG command path using only the human observation receipt."""
import argparse,json,pathlib,subprocess,sys,time,shutil
sys.stdout.reconfigure(encoding='utf-8')
p=argparse.ArgumentParser();p.add_argument('directory');a=p.parse_args()
root=pathlib.Path(a.directory).resolve()
driver=pathlib.Path(__file__).resolve().parents[1]/'Scripts/review-command.py'
def send(command,revision=None,stale=False):
    args=[sys.executable,str(driver),str(root),command]
    if revision is not None:args+=['--revision',str(revision)]
    r=subprocess.run(args,capture_output=True,encoding='utf-8',check=False)
    assert (r.returncode!=0)==stale,(command,r.stdout,r.stderr)
    s=json.loads(r.stdout)
    assert s['invariant'] and sum(s['scores'])==0 and sum(s['delta'])==0,s
    return s
def capture(name):
    time.sleep(.4)
    s=send('capture');path=pathlib.Path(s['screenshot'])
    for _ in range(30):
        if path.exists():break
        time.sleep(.1)
    assert path.exists(),path
    shutil.copyfile(path,root/(name+'.png'))
    return s
s=send('start')
for _ in range(50):
    if not s.get('opening',False):break
    time.sleep(.2);s=send('capture')
assert not s['opening']
rev=s['revision'];assert s['current']==0
hand=list(s['hand']);draw=s['drawn'];hand.remove(draw);hand.sort();hand.append(draw)
t=next(t for t in hand if hand.count(t)>1);slots=[i for i,x in enumerate(hand) if x==t]
other=next(x['tile'] for x in s['legal'] if x['kind']==0 and x['tile']!=hand[slots[0]])
s=send(f'tile:{other}:{slots[0]}',rev);assert s['selected']==-1 and s['revision']==rev
s=send(f'tile:{t}:{slots[0]}',rev);assert s['selectedIndex']==slots[0] and s['revision']==rev
s=send(f'tile:{t}:{slots[1]}',rev);assert s['selectedIndex']==slots[1] and s['revision']==rev
capture('PairSelection')
s=send(f'tile:{t}:{slots[1]}',rev-1,stale=True);assert s['status'].startswith('stale;') and s['revision']==rev
send('rules',rev);capture('Rules')
send('rules-kong',rev);capture('KongRules')
send('rules-pay',rev);capture('PaymentRules')
send('rules-opening',rev);capture('OpeningRules');send('close',rev)
send('settings',rev);capture('Settings');send('close',rev)
send('quit',rev);capture('QuitConfirmation');s=send('close',rev)
assert s['playing'] and s['revision']==rev
summary=dict(passed=True,revision=rev,wrongTileSlotRejected=True,identicalTileSlotSelection=True,
             staleCommandRejected=True,rules=True,settings=True,quitCancelledWithoutMutation=True)
(root/'result.json').write_text(json.dumps(summary,indent=2),encoding='utf-8')
print(json.dumps(summary,indent=2))
subprocess.run([sys.executable,str(driver),str(root),'exit'],check=True)
