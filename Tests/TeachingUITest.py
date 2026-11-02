"""Drive real UMG commands; verify teaching pauses, history and continuation."""
import json,pathlib,sys,subprocess,time,shutil
sys.stdout.reconfigure(encoding='utf-8')
root=pathlib.Path(sys.argv[1]).resolve();driver=pathlib.Path(__file__).resolve().parents[1]/'Scripts/review-command.py'
def send(c):
    p=subprocess.run([sys.executable,str(driver),str(root),c],capture_output=True,encoding='utf-8',check=True)
    s=json.loads(p.stdout);assert s['invariant'];return s
def capture(name):
    time.sleep(.4);s=send('capture');p=pathlib.Path(s['screenshot'])
    for _ in range(20):
        if p.exists():break
        time.sleep(.1)
    shutil.copyfile(p,root/(name+'.png'));return s
s=send('start');assert s['teaching']
for _ in range(50):
    if not s['opening']:break
    time.sleep(.25);s=send('capture')
assert not s['opening'];capture('StandingHands')
discard=next(a['tile'] for a in s['legal'] if a['kind']==0)
send(f'tile:{discard}');send(f'tile:{discard}')
for _ in range(80):
    time.sleep(.15);s=send('capture')
    if s['lessonPaused']:break
assert s['lessonPaused'] and s['lessonOpen'] and s['lessonCount']>0
s=capture('DecisionLesson');rev=s['revision'];count=s['lessonCount']
send('lesson-scroll-end');capture('LessonFormula')
time.sleep(1);s=send('capture');assert s['revision']==rev and s['lessonCount']==count
send('lesson-prev');send('lesson-next');s=send('capture');assert s['revision']==rev
send('lesson-resume')
for _ in range(80):
    time.sleep(.15);s=send('capture')
    if s['revision']==rev and any(a['kind']==7 for a in s['legal']):
        s=send('act:7:-1');continue
    if s['lessonPaused'] or s['legal']:break
assert s['revision']>rev
if s['lessonPaused']:capture('NextDecisionLesson')
s=send('teaching');assert not s['teaching'] and not s['lessonPaused'] and not s['lessonOpen']
s=send('lesson');assert s['lessonOpen'];capture('DecisionHistory');send('lesson-resume')
(root/'teaching-result.json').write_text(json.dumps(dict(passed=True,pausedRevision=rev,firstCount=count,continuedRevision=s['revision'],history=True,teachingDisabledWithoutPause=True),indent=2),encoding='utf-8')
subprocess.run([sys.executable,str(driver),str(root),'exit'],check=True)
print('PASS teaching pause, frozen state, history, resume and toggle')
