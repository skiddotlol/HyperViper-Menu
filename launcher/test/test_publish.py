import functools, http.server, shutil, subprocess, sys, tempfile, threading, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "pc"))
sys.dont_write_bytecode = True
import hyperviper_server as hv, publish
from cryptography.hazmat.primitives import serialization as ser

work = Path(tempfile.mkdtemp(prefix="hv pub "))
hv.KEYS = work / "keys"
src = work / "source"
src.mkdir()
for name, data in publish.shared_files(ROOT):
    (src / name).parent.mkdir(parents=True, exist_ok=True)
    (src / name).write_bytes(data)
builder = hv.Builder(src, lambda m: None)
builder.compile = lambda: b"pretend library " + (src / "src/mods.cpp").read_bytes()[-40:]
(src / "build").mkdir()
bare = work / "github.git"
subprocess.run(["git", "init", "-q", "--bare", bare], check=True)
git = lambda *c: subprocess.run(["git", "-C", bare, *c], capture_output=True, check=True).stdout
site = work / "site"
site.mkdir()
handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(site))
handler.func.log_message = lambda *a: None
server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
url = f"http://127.0.0.1:{server.server_port}/update.bin"
(work / "key.der").write_bytes(builder.key.public_key().public_bytes(ser.Encoding.DER, ser.PublicFormat.SubjectPublicKeyInfo))
subprocess.run(["javac", "-d", work / "classes", ROOT / "launcher/src/com/hyperviper/launcher/Updater.java",
                ROOT / "launcher/test/UpdaterTest.java"], check=True)
app = subprocess.Popen(["java", "-cp", work / "classes", "com.hyperviper.launcher.UpdaterTest", work / "key.der", work / "app"],
                       stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
failed = 0


def check(what, ok):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what)


def update(want):
    app.stdin.write(f"online {url}\n")
    app.stdin.flush()
    got = app.stdout.readline().strip()
    check(f"launcher: {got[:110]}", want in got)


def send(**more):
    logs = []
    publish.publish(builder, "someone/HyperViper-Menu", logs.append, remote=str(bare), **more)
    (site / "update.bin").write_bytes(git("show", "updates:update.bin"))
    return logs[-1]


def refused(what, contains):
    before = git("for-each-ref")
    try:
        send()
        check(what, False)
    except publish.PublishError as e:
        check(f"{what}: {e}", contains in str(e) and git("for-each-ref") == before)


update("error 404")


def first(want, *names):
    app.stdin.write("first " + " ".join(url.replace("update.bin", n) for n in names) + "\n")
    app.stdin.flush()
    got = app.stdout.readline().strip()
    check(f"first of {names}: {got}", want in got)


(site / "here").write_bytes(b"12345")
first("got 5", "here", "gone")
first("got 5", "gone", "here")
first("error 404", "gone", "gone2")
apk = work / "x.apk"
apk.write_bytes(b"apk")
check("first publish", "is public" in send(apk=apk))
update("installed")
update("current")
check("same build again sends nothing", "already" in send())
check("the source on GitHub is exactly the source here",
      set(git("ls-tree", "-r", "-z", "--name-only", "main").decode().strip("\0").split("\0")) == {n for n, _ in publish.shared_files(src)}
      and git("show", "main:src/mods.cpp") == (src / "src/mods.cpp").read_bytes())
check("commits don't name this PC's user", git("log", "--all", "--format=%an %ae %cn %ce").decode().split("\n")[0]
      == "someone someone@users.noreply.github.com someone someone@users.noreply.github.com")
mods = src / "src/mods.cpp"
good = mods.read_bytes()
time.sleep(1.1)
mods.write_bytes(good + b"\n// changed\n")
shutil.rmtree(src / "build/github-main", onexc=lambda f, p, e: (Path(p).chmod(0o700), f(p)))
check("a change", "is public" in send())
update("installed")
check("the launcher download is kept", git("show", "updates:HyperViper-Launcher.apk") == b"apk")
whole = (site / "update.bin").read_bytes()
time.sleep(1.1)
mods.write_bytes(good + b"\n// newer\n")
send()
newer = (site / "update.bin").read_bytes()
(site / "update.bin").write_bytes(newer[:-50])
update("damaged")
(site / "update.bin").write_bytes(newer.replace(b" ", b"x ", 1))
update("Blocked")
(site / "update.bin").write_bytes(b"<html>not an update</html>")
update("couldn't be read")
(site / "update.bin").write_bytes(newer)
update("installed")
(site / "update.bin").write_bytes(whole)
update("current")

built = []


def fake_steam(root, exe=None):
    folder = root / "build/steam"
    folder.mkdir(exist_ok=True)
    (folder / "HyperViper Steam Launcher.exe").write_bytes(exe or b"exe of " + builder.tried[:7].encode())
    (folder / "built-from.txt").write_text(builder.tried)
    built.append(builder.tried[:7])


publish.build_steam = fake_steam
public = lambda: git("show", "updates:steam-update.bin")
number = lambda: git("show", "updates:update.bin").split(b" ", 1)[0]
order = lambda: [int(x) for x in public().split()[1].split(b".")]
mods.write_bytes(good)
builder.refresh()
fake_steam(src)
send()
one, first = public(), order()
check("the Steam launcher is public with the same build number", one.startswith(b"HyperViperSteam ") and one.endswith(b"\nexe of " + number()) and first > [2, 0])
check("and stays the same", "already" in send() and public() == one)
plain = lambda: git("show", "updates:HyperViper-Steam-Launcher.exe")
check("and there as a plain download", plain() == one.split(b"\n", 2)[2])
real, publish.steam_order = publish.steam_order, lambda built: real(built + 60)
mods.write_bytes(good + b"\n// only the menu\n")
send()
check("a change in the menu builds it again", public().endswith(b"\nexe of " + number()) and order() > first and number() != one[-7:])
before = number()
time.sleep(1.1)
publish.steam_order = lambda built: real(built + 120)
code = src / "steam/launcher/Launcher.cs"
code.write_bytes(code.read_bytes() + b"\n// only the launcher\n")
send()
check("a change in the Steam launcher gives both a new number", number() != before and public().endswith(b"\nexe of " + number()))
update("installed")
publish.steam_order = lambda built: "1.5"
mods.write_bytes(good + b"\n// an old clock\n")
refused("an older Steam launcher", "newer than this one")
publish.steam_order = lambda built: real(built + 180)
mods.write_bytes(good + b"\n// not built yet\n")
publish.build_steam = lambda root: (_ for _ in ()).throw(publish.PublishError("couldn't be built"))
refused("a Steam launcher that can't be built", "couldn't be built")
publish.build_steam = lambda root: fake_steam(root, str(Path.home()).encode("utf-16-le"))
refused("user folder in the Steam launcher", "private information")
shutil.rmtree(src / "build/steam")
send()
check("without one built here the public one is kept", plain() == public().split(b"\n", 2)[2] and public().startswith(b"HyperViperSteam ") and git("show", "updates:HyperViper-Launcher.apk") == b"apk")
mods.write_bytes(good + f"\n// {Path.home()}\\x\n".encode())
refused("user folder in the source", "private information")
mods.write_bytes(good + b"\n// broken\n")
def broken(): raise hv.BuildError("no")
builder.compile = broken
refused("code that doesn't compile", "doesn't compile")
app.stdin.close(); app.wait(); server.shutdown(); server.server_close()
shutil.rmtree(work, onexc=lambda f, p, e: (Path(p).chmod(0o700), f(p)))
print("FAILED" if failed else "all passed")
sys.exit(failed != 0)
