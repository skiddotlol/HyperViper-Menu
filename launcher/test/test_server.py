import os, shutil, subprocess, sys, tempfile, time, urllib.request, urllib.error
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "pc"))
sys.dont_write_bytecode = True
import hyperviper_server as hv
from cryptography.hazmat.primitives import serialization as ser
from cryptography.hazmat.primitives.asymmetric import ec

work = Path(tempfile.mkdtemp(prefix="hv test "))
hv.KEYS = work / "keys"
src = work / "source"
for d in ("src", "scripts"):
    shutil.copytree(ROOT / d, src / d)
for f in ("CMakeLists.txt", "LICENSE"):
    shutil.copy(ROOT / f, src / f)
logs = []
builder = hv.Builder(src, logs.append)
PORT, FIND = 47900, 47901
server, find = hv.start(builder, logs.append, PORT, FIND)
der = lambda k: k.public_key().public_bytes(ser.Encoding.DER, ser.PublicFormat.SubjectPublicKeyInfo)
(work / "good.der").write_bytes(der(builder.key))
(work / "evil.der").write_bytes(der(ec.generate_private_key(ec.SECP256R1())))
subprocess.run(["javac", "-d", work / "classes", ROOT / "launcher/src/com/hyperviper/launcher/Updater.java",
                ROOT / "launcher/test/UpdaterTest.java"], check=True)
installed = work / "installed app"


def app(key="good.der", folder=installed):
    return subprocess.Popen(["java", "-cp", work / "classes", "com.hyperviper.launcher.UpdaterTest", work / key, folder],
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)


launcher, failed = app(), 0


def say(command, want, who=None):
    global failed
    who = who or launcher
    who.stdin.write(command + "\n")
    who.stdin.flush()
    got = who.stdout.readline().strip()
    ok = want in got
    failed += not ok
    print("ok  " if ok else "FAIL", f"{command[:40]:40} {got[:150]}")
    return got


pc = f"127.0.0.1:{PORT}"
found = say(f"find {FIND}", f":{PORT}")
say(f"update {pc}", "waited=true installed")
say(f"update {pc}", "waited=false current")
first = builder.manifest
print("files:", sorted(p.name for p in installed.iterdir()))
assert sorted(p.name for p in installed.iterdir()) == ["LICENSE", "installed", hv.LIB, "load.js", "run.sh"]
assert (installed / hv.LIB).read_bytes() == (src / "build" / hv.LIB).read_bytes()

mods = src / "src/mods.cpp"
good = mods.read_text(encoding="utf8")
time.sleep(1.1)
mods.write_text(good.replace('"Super Launch"', '"Mega Launch"'), encoding="utf8")
say(f"update {found}", "waited=true installed")
assert b"Mega Launch" in (installed / hv.LIB).read_bytes()
say("replay " + first, "new=false")
mods.write_text(good + "\nint oops = ;\n", encoding="utf8")
line = say(f"update {pc}", "src/mods.cpp")
assert "current" in line and str(Path.home().name) not in line, line
say(f"update {pc}", "SecurityException: Blocked", app("evil.der", work / "victim"))
assert not (work / "victim").exists()
mods.write_text(good, encoding="utf8")
time.sleep(1.1)
say(f"damaged {pc}", "damaged")
assert b"Mega Launch" in (installed / hv.LIB).read_bytes()
say(f"update {pc}", "installed")
for path in ("/", "/src/mods.cpp", "/../keys/update-key.pem", "/menu.zip/../../keys/update-key.pem"):
    try:
        urllib.request.urlopen(f"http://{pc}{path}")
        failed += 1; print("FAIL served", path)
    except urllib.error.HTTPError as e:
        assert e.code == 404
server.shutdown(); server.server_close(); find.close()
say(f"update {pc}", "Exception")
say(f"find {FIND}", "null")
assert (installed / "installed").exists()
print("server log:", *logs, sep="\n  ")
shutil.rmtree(work, ignore_errors=True)
print("FAILED" if failed else "all passed")
sys.exit(failed != 0)
