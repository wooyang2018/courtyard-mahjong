"""Cluster bootstrap over complete three-seat seed groups. Standard library only."""
import csv, json, random, statistics, sys, pathlib
from collections import defaultdict
rows = list(csv.DictReader(open(sys.argv[1], encoding="utf-8")))
groups = defaultdict(list)
for row in rows:
    groups[int(row["seed"])].append(row)
complete = {s: r for s, r in groups.items() if len(r) == 3 and {int(x["seat"]) for x in r} == {0, 1, 2}}
if not complete:
    raise SystemExit("No complete three-seat seed group yet")
means = [statistics.mean(int(x["net"]) for x in complete[s]) for s in sorted(complete)]
rng = random.Random(6012026)
boot = sorted(statistics.mean(rng.choices(means, k=len(means))) for _ in range(10000))
valid = [x for r in complete.values() for x in r]
fallbacks = sum(int(x["fallbacks"]) for x in valid)
manifest_path = pathlib.Path(sys.argv[1]+".manifest.json")
manifest = json.loads(manifest_path.read_text()) if manifest_path.exists() else {}
production = manifest.get("min_simulations")==4096 and manifest.get("max_simulations")==65536
expected = set(range(manifest.get("first_seed",0), manifest.get("first_seed",0)+manifest.get("seeds",0)))
report = dict(games=len(valid), complete_seeds=len(means), incomplete_games=len(rows)-len(valid),
    mean_net=statistics.mean(means), cluster_bootstrap_95=[boot[249], boot[9749]],
    hu_rate=statistics.mean(int(x["hu"]) for x in valid), deal_in_rate=statistics.mean(int(x["deal_in"]) for x in valid),
    mean_package_loss=statistics.mean(int(x["package_loss"]) for x in valid),
    mean_seconds=statistics.mean(float(x["seconds"]) for x in valid), fallbacks=fallbacks,
    production_budget=production,
    accepted=production and set(complete)==expected and len(means)==2000 and len(rows)==6000 and fallbacks==0 and boot[249]>0)
print(json.dumps(report, ensure_ascii=False, indent=2))
