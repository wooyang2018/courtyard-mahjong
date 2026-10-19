"""Acceptance must reject positive but incomplete or cheaper-budget evidence."""
import csv, json, pathlib, subprocess, sys, tempfile
root=pathlib.Path(__file__).resolve().parent.parent
with tempfile.TemporaryDirectory() as temp:
    path=pathlib.Path(temp)/"games.csv"
    header="seed,seat,net,hu,deal_in,package_loss,seconds,decisions,simulations,fallbacks,draw".split(",")
    rows=[[s,a,1,1,0,0,1,1,4096,0,0] for s in range(2000) for a in range(3)]
    manifest=dict(first_seed=0,seeds=2000,min_simulations=4096,max_simulations=65536)
    def report(data,config):
        with path.open("w",newline="") as out:
            writer=csv.writer(out);writer.writerow(header);writer.writerows(data)
        pathlib.Path(str(path)+".manifest.json").write_text(json.dumps(config))
        return json.loads(subprocess.check_output([sys.executable,str(root/"Scripts/report-ai.py"),str(path)],text=True))
    good=report(rows,manifest)
    assert good["accepted"] and good["cluster_bootstrap_95"]==[1,1]
    partial=report(rows[:6],manifest)
    assert partial["mean_net"]==1 and not partial["accepted"]
    cheap=report(rows[:6],dict(manifest,min_simulations=128))
    assert not cheap["production_budget"] and not cheap["accepted"]
    zero=report([[*r[:2],0,*r[3:]] for r in rows[:6]],manifest)
    assert zero["cluster_bootstrap_95"]==[0,0] and not zero["accepted"]
print("PASS report acceptance and clustered constant-return CI")
