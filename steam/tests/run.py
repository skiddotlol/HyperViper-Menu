import base64, hashlib, shutil, subprocess, sys, tempfile
from pathlib import Path

from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec

STEAM = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(STEAM)); sys.argv = sys.argv[:1]
import build, publish
F = build.FRAMEWORK
exe = Path(tempfile.mkdtemp()) / "tests.exe"
extra = [Path(p) for p in (STEAM / "launcher/Installer.cs", STEAM / "launcher/BotSettings.cs", STEAM / "launcher/Updater.cs", STEAM / "tests/InstallerTests.cs", STEAM / "tests/UpdaterTests.cs") if p.is_file()]
build.compile("exe", exe, [STEAM / "plugin/BotLink.cs", STEAM / "plugin/BotBrain.cs", STEAM / "plugin/LobbyGate.cs", STEAM / "tests/Tests.cs", *extra],
              [F / f"{n}.dll" for n in ("mscorlib", "System", "System.Core", "System.Numerics", "System.Numerics.Vectors")])
headset = exe.with_name("headset.exe")
if shutil.which("g++"):
    subprocess.run(["g++", "-std=c++20", "-O1", "-static", str(STEAM / "tests/headset.cpp"), str(STEAM.parent / "src/bot_link.cpp"), "-lws2_32", "-o", str(headset)], check=True)
folder = exe.with_name("updates")
folder.mkdir()
key, stranger = (ec.generate_private_key(ec.SECP256R1()) for _ in range(2))
sign = lambda line: f"{line}\n{base64.b64encode(key.sign(line.encode(), ec.ECDSA(hashes.SHA256()))).decode()}\n".encode() + b"new"
files = {"key": publish.public_numbers(key), "launcher": b"new launcher\nHyperViperBuild:12ab34c\n", "good": publish.sign_steam(key, "1.10", b"new launcher\nHyperViperBuild:12ab34c\n"),
         "stranger": publish.sign_steam(stranger, "1.10", b"new"), "words": sign("hello"), "menu": sign(f"abcdef0 1767225600 3 {hashlib.sha256(b'new').hexdigest()}"),
         **{f"many{i}": publish.sign_steam(key, f"1.{i}", b"new") for i in range(60)}}
for n, data in files.items():
    (folder / n).write_bytes(data)
failed = subprocess.run([str(exe), str(folder), *([str(headset)] if headset.is_file() else [])]).returncode
menu = build.OUT / "menu/HyperViper.native"
if headset.is_file() and menu.is_file() and build.GAME.is_dir():
    probe, engine = exe.with_name("Probe.dll"), exe.with_name("engine.exe")
    build.compile("library", probe, [STEAM / "tests/Probe.cs"], [build.GAME / "Gorilla Tag_Data/Managed/mscorlib.dll"])
    subprocess.run(["g++", "-std=c++20", "-O1", "-DHV_STEAM", "-static", f"-I{STEAM.parent / 'src'}", str(STEAM / "tests/engine.cpp"), str(STEAM.parent / "src/mono.cpp"), "-o", str(engine)], check=True)
    failed |= subprocess.run([str(engine), str(build.GAME), str(menu), str(probe)], cwd=exe.parent).returncode
sys.exit(failed)
