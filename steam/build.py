import base64, os, re, shutil, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


HERE = Path(__file__).resolve().parent
OUT = HERE.parent / "build/steam"
GAME = Path(sys.argv[1] if len(sys.argv) > 1 else r"C:\Program Files (x86)\Steam\steamapps\common\Gorilla Tag")
sys.path.insert(0, str(HERE.parent / "pc"))
import hyperviper_server as hv, publish

FRAMEWORK = Path(r"C:\Windows\Microsoft.NET\Framework64\v4.0.30319")


def compiler():
    line = subprocess.run(["dotnet", "--list-sdks"], capture_output=True, text=True, check=True).stdout.strip().splitlines()[-1]
    version, folder = line.split(" ", 1)
    return Path(folder.strip("[]")) / version / "Roslyn/bincore/csc.dll"


def compile(kind, out, sources, references, *more):
    r = subprocess.run(["dotnet", str(compiler()), "-nologo", "-noconfig", "-nostdlib", "-langversion:9", "-optimize", "-debug-", "-deterministic", f"-pathmap:{HERE}=/steam",
                        "-warn:4", "-nowarn:1701,1702", f"-target:{kind}", f"-out:{out}", *more, *(f"-r:{x}" for x in references), *map(str, sources)], capture_output=True, text=True)
    print(r.stdout.replace(str(HERE), "steam").strip() or f"{Path(out).name}: {Path(out).stat().st_size // 1024} KB")
    if r.returncode:
        sys.exit(1)


def native():
    root, made = HERE.parent, OUT / "o"
    made.mkdir(exist_ok=True)
    gcc = shutil.which("g++") or sys.exit("g++ wasn't found. Get MinGW-w64, for example from winlibs.com, and add its bin folder to PATH")
    names = [n for n in re.search(r"mod-common OBJECT ([^)]*)", (root / "CMakeLists.txt").read_text())[1].split() if n != "src/il2cpp.cpp"] + ["src/mono.cpp", "src/steam.cpp", "src/entry_steam.cpp"]
    flags = ["-std=c++20", "-O2", "-DNDEBUG", "-DHV_STEAM", "-DIMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS", "-fvisibility=hidden", f"-ffile-prefix-map={root}=/src"]

    def one(name):
        o = made / (Path(name).stem + ".o")
        warn = ["-w"] if "/imgui/" in name else ["-Wall", "-Wextra", "-Wno-missing-field-initializers", "-Wno-cast-function-type"]
        return o, subprocess.run([gcc, *flags, *warn, "-c", str(root / name), "-o", str(o)], capture_output=True, text=True)
    with ThreadPoolExecutor(max(2, (os.cpu_count() or 4) // 2)) as pool:
        done = list(pool.map(one, names))
    for _, r in done:
        if r.stderr:
            print(r.stderr.replace(str(root), ""))
    if any(r.returncode for _, r in done):
        sys.exit(1)
    out = OUT / "menu/HyperViper.native"
    subprocess.run([gcc, "-shared", "-s", "-static", "-Wl,--no-insert-timestamp", *(str(o) for o, _ in done), "-lws2_32", "-lpsapi", "-lshell32", "-lcomdlg32", "-o", str(out)], check=True)
    print(f"{out.name}: {out.stat().st_size // 1024} KB")


def plugins(number, order):
    managed = GAME / "Gorilla Tag_Data/Managed"
    if not managed.is_dir() or not (GAME / "BepInEx/core/BepInEx.dll").is_file():
        sys.exit("Gorilla Tag with BepInEx wasn't found. Give its folder: python steam/build.py <folder>")
    skip = {"System.Numerics.Vectors.dll"}
    references = [p for p in sorted(managed.glob("*.dll")) if p.name not in skip] + [GAME / "BepInEx/core" / n for n in ("BepInEx.dll", "0Harmony.dll")]
    made = OUT / "build.cs"
    made.write_text(f'namespace HyperViper {{ static class Build {{ public const string Number = "{number}", Order = "{order}.0"; }} }}\n')
    for name, source, more in (("bot", "plugin", []), ("menu", "menu", ["-unsafe"])):
        compile("library", OUT / name / "HyperViper.dll", [*sorted((HERE / source).glob("*.cs")), made], references, *more)
    made.unlink()


def launcher(number, order):
    names = ("mscorlib", "System", "System.Core", "System.Drawing", "System.Windows.Forms")
    icon = HERE / "launcher/icon.ico"
    exe = OUT / "HyperViper Steam Launcher.exe"
    version, place = OUT / "version.cs", OUT / "update.txt"
    version.write_text(f'[assembly: System.Reflection.AssemblyVersion("{order}.0.0")]\n')
    name, key = publish.repository(), publish.public_numbers(hv.signing_key())
    place.write_text((publish.update_url(name, publish.STEAM) if name else "") + "\n" + base64.b64encode(key).decode() + f"\nHyperViperBuild:{number}\n", newline="\n")

    def make(*more):
        compile("winexe", exe, [*sorted((HERE / "launcher").glob("*.cs")), version], [FRAMEWORK / f"{n}.dll" for n in names],
                *(f"-resource:{OUT / n},{n}" for n in ("bot/HyperViper.dll", "menu/HyperViper.dll", "menu/HyperViper.native")), f"-resource:{place},update.txt", f"-win32manifest:{HERE / 'launcher/app.manifest'}", "-platform:anycpu", *more)
    if not icon.is_file():
        make()
        png = OUT / "icon.png"
        subprocess.run([str(exe), "--logo", str(png)], check=True)
        data = png.read_bytes()
        icon.write_bytes(struct.pack("<HHH", 0, 1, 1) + struct.pack("<BBBBHHII", 0, 0, 0, 0, 1, 32, len(data), 22) + data)
        png.unlink()
    make(f"-win32icon:{icon}")
    version.unlink(), place.unlink()


if __name__ == "__main__":
    for n in ("bot", "menu"):
        (OUT / n).mkdir(parents=True, exist_ok=True)
    menu = hv.Builder(HERE.parent)
    menu.refresh()
    if menu.state != "ready":
        sys.exit(1)
    number, built = menu.manifest.split()[:2]
    (OUT / "built-from.txt").unlink(missing_ok=True)
    native()
    plugins(number, publish.steam_order(int(built)))
    launcher(number, publish.steam_order(int(built)))
    if menu.fingerprint() == menu.tried:
        (OUT / "built-from.txt").write_text(menu.tried)
    print(f"Build {number}")
