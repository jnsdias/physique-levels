"""Builds both versions, tests them and packs dist: python build.py [zig]. Needs Zig 0.17 (ziglang.org), nothing else."""
import pathlib, re, subprocess, sys, zipfile

root = pathlib.Path(__file__).parent
sdk, src, dist, work = root / "sdk", root / "src", root / "dist", root / "build"
zig = sys.argv[1] if len(sys.argv) > 1 else "zig"
version = re.search(r'MOD_VERSION "(.+?)"', (src / "physique_levels.cpp").read_text(encoding="utf-8")).group(1)
for folder in (dist, work / "vise", work / "kerosene"):
    folder.mkdir(parents=True, exist_ok=True)

flags = ["-target", "x86_64-windows-gnu", "-std=c++17", "-fno-exceptions", "-Wall", "-Wextra", "-Wno-cast-function-type", "-I", sdk]
main = src / "physique_levels.cpp"
vise, kerosene, test = work / "vise/PhysiqueLevels.asi", work / "kerosene/PhysiqueLevels.asi", work / "simulator.exe"
library = work / "libViceHook.a"
subprocess.run([zig, "dlltool", "-m", "i386:x86-64", "-d", sdk / "ViceHook.def", "-l", library], check=True)
jobs = [subprocess.Popen(list(map(str, [zig, "c++", *flags, *more]))) for more in (
    ["-O2", "-shared", "-s", "-fms-extensions", "-DVISE", "-I", src, main, "-lpsapi", "-o", vise],
    ["-O2", "-shared", "-s", "-fms-extensions", "-I", src, "-I", sdk / "inc", main, library, "-lpsapi", "-o", kerosene],
    ["-O1", "-w", "-I", root / "tests/fake", root / "tests/simulator.cpp", "-lpsapi", "-o", test])]
if any([job.wait() for job in jobs]):
    sys.exit("the build failed")
subprocess.run([test, root / "tests/scales.txt"], check=True)

texts = {"LICENSE.txt": root / "LICENSE"} | {f"licenses/{p.name}": p for p in sorted(sdk.glob("LICENSE-*.txt"))}
for name, files in {f"PhysiqueLevels-VISE-{version}.zip": {"plugins/PhysiqueLevels.asi": vise} | texts,
                    f"PhysiqueLevels-Kerosene-{version}.zip": {"PhysiqueLevels.asi": kerosene} | texts}.items():
    with zipfile.ZipFile(dist / name, "w", zipfile.ZIP_DEFLATED) as z:
        for inside, path in files.items():
            info = zipfile.ZipInfo(inside, (2026, 1, 1, 0, 0, 0))  # the same input always gives the same zip
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, path.read_bytes())
    print(dist / name)
