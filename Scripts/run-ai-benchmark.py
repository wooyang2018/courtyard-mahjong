"""Bind resumable evidence to exact sources, seeds and search budget."""
import hashlib, json, pathlib, subprocess, sys
root = pathlib.Path(__file__).resolve().parent.parent
args = sys.argv[1:]
if len(args)<4:
    raise SystemExit("firstSeed seedCount workers output.csv [min max]")
first, count, workers = map(int, args[:3])
output = root / args[3]
output.parent.mkdir(parents=True, exist_ok=True)
sources = ["Source/QuanDaJiaoTi/MahjongCore.cpp", "Source/QuanDaJiaoTi/MahjongCore.h", "Source/QuanDaJiaoTi/MahjongAI.cpp", "Source/QuanDaJiaoTi/MahjongAI.h", "Tests/AIBenchmark.cpp"]
manifest = dict(first_seed=first, seeds=count, games=count*3,
    min_simulations=int(args[4]) if len(args)>4 else 4096,
    max_simulations=int(args[5]) if len(args)>5 else 65536,
    sources={s: hashlib.sha256((root/s).read_bytes()).hexdigest() for s in sources})
build_id = hashlib.sha256(json.dumps(manifest["sources"], sort_keys=True).encode()).hexdigest()[:16]
build_dir = root / "Tests/bin" / build_id
build_dir.mkdir(parents=True, exist_ok=True)
exe = build_dir / "AIBenchmark.exe"
if not exe.exists():
    command = ["cl", "/nologo", "/std:c++20", "/EHsc", "/O2", "/utf-8", "/W4", "/I", "Source/QuanDaJiaoTi",
        sources[0], sources[2], sources[4], "/Fe:"+str(exe), "/Fo:"+str(build_dir)+"/"]
    with (build_dir/"compile.log").open("w") as log:
        result = subprocess.call(command, cwd=root, stdout=log, stderr=subprocess.STDOUT)
    if result:
        print((build_dir/"compile.log").read_text(errors="replace"))
        raise SystemExit(result)
path = pathlib.Path(str(output)+".manifest.json")
if path.exists() and json.loads(path.read_text()) != manifest:
    raise SystemExit("Source/budget/seed mismatch: use a new evidence path; never merge different policies")
if output.exists() and not path.exists():
    raise SystemExit("Existing CSV has no source manifest: use a new evidence path")
path.write_text(json.dumps(manifest, indent=2), encoding="utf-8")
result = subprocess.call([str(exe), *args], cwd=root)
if result == 0:
    report = subprocess.run([sys.executable, str(root/"Scripts/report-ai.py"), str(output)], cwd=root, capture_output=True, text=True)
    if report.returncode == 0:
        pathlib.Path(str(output)+".report.json").write_text(report.stdout, encoding="utf-8")
        print(report.stdout)
raise SystemExit(result)
