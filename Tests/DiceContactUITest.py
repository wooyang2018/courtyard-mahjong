"""Check actual offscreen die bounds at rest and while tumbling, without desktop input."""
import json, pathlib, shutil, subprocess, sys, time
root = pathlib.Path(sys.argv[1]).resolve()
driver = pathlib.Path(__file__).resolve().parents[1] / 'Scripts/review-command.py'
checks = []
def send(command):
    result = subprocess.run([sys.executable, str(driver), str(root), command], capture_output=True, encoding='utf-8', check=True)
    return json.loads(result.stdout)
def capture(name):
    state = send('capture')
    assert len(state['diceBottoms']) == 2
    assert all(z >= state['feltZ'] - .001 for z in state['diceBottoms']), state
    assert state['invariant']
    checks.append(dict(name=name, age=state['openingAge'], bottoms=state['diceBottoms'], dice=[state['diceA'], state['diceB']]))
    path = pathlib.Path(state['screenshot'])
    for _ in range(30):
        if path.exists(): break
        time.sleep(.1)
    shutil.copyfile(path, root / (name+'.png'))
    return state
time.sleep(.5)
capture('MenuDice')
send('start')
for i in range(4):
    time.sleep(.2)
    capture(f'Tumble{i}')
time.sleep(2)
capture('SettledDice')
time.sleep(6)
state = capture('TableDice')
assert not state['opening']
(root / 'dice-contact-result.json').write_text(json.dumps(dict(passed=True, checks=checks), indent=2), encoding='utf-8')
subprocess.run([sys.executable, str(driver), str(root), 'exit'], check=True)
print('PASS menu, tumbling, settled and post-deal dice remain above felt')
