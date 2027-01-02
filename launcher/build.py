import os, secrets, shutil, subprocess, sys, tempfile, time, zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT / "pc"))
sys.dont_write_bytecode = True
import hyperviper_server as hv
import publish
from cryptography.hazmat.primitives import serialization as ser


def newest(folder):
    return max(folder.iterdir(), key=lambda p: [int(n) if n.isdigit() else 0 for n in p.name.replace("android-", "").split(".")])


sdk = next((Path(p) for p in (os.environ.get("ANDROID_HOME"), Path.home() / "CanopyTag-tools/sdk",
                              Path.home() / "AppData/Local/Android/Sdk") if p and (Path(p) / "build-tools").exists()), None)
if not sdk:
    sys.exit("Android SDK not found. Set ANDROID_HOME.")
tools, platform = newest(sdk / "build-tools"), newest(sdk / "platforms") / "android.jar"
frida = ROOT / "extern/frida"
if not (frida / "frida-inject").exists():
    sys.exit("extern/frida/frida-inject is missing (frida-inject for android-arm64, from Frida's GitHub releases).")
out = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / "HyperViper-Launcher.apk").resolve()


def run(*command):
    r = subprocess.run([str(c) for c in command], capture_output=True, text=True, errors="replace")
    if r.returncode:
        sys.exit(f"{Path(str(command[0])).name} failed:\n{r.stdout}{r.stderr}")


assets_from = os.environ.get("HV_ASSETS_FROM")
menu = hv.Builder(ROOT)
if assets_from:
    src_assets = Path(assets_from).resolve()
    needed = ("menu.zip", "menu.txt", "online.txt", "update-key.der", "frida-inject", "FRIDA-LICENSE.txt", "frida-size.txt")
    missing = [n for n in needed if not (src_assets / n).exists()]
    if missing:
        sys.exit(f"HV_ASSETS_FROM missing: {', '.join(missing)} in {src_assets}")
    version_name = (src_assets / "menu.txt").read_text(encoding="utf-8").strip().split()[0]
else:
    menu.refresh()
    if menu.state != "ready":
        sys.exit("The menu doesn't compile, so there is nothing to put in the launcher.")
    version_name = menu.manifest.split()[0]

keystore, password = hv.KEYS / "launcher.keystore", hv.KEYS / "launcher-password.txt"
if not keystore.exists():
    password.write_text(secrets.token_urlsafe(24))
    run("keytool", "-genkeypair", "-keystore", keystore, "-storepass:file", password, "-alias", "launcher", "-keyalg", "RSA",
        "-keysize", "3072", "-validity", "20000", "-dname", "CN=HyperViper Launcher")

with tempfile.TemporaryDirectory(prefix="hv-apk-") as t:
    work = Path(t)
    assets = work / "assets"
    assets.mkdir()
    if assets_from:
        for n in ("menu.zip", "menu.txt", "online.txt", "update-key.der", "frida-inject", "FRIDA-LICENSE.txt", "frida-size.txt"):
            shutil.copy(src_assets / n, assets / n)
    else:
        (assets / "menu.zip").write_bytes(menu.zip)
        (assets / "menu.txt").write_text(menu.manifest)
        name = publish.repository()
        (assets / "online.txt").write_text(publish.update_url(name) if name else "")
        (assets / "update-key.der").write_bytes(menu.key.public_key().public_bytes(ser.Encoding.DER, ser.PublicFormat.SubjectPublicKeyInfo))
        shutil.copy(frida / "frida-inject", assets)
        shutil.copy(frida / "FRIDA-LICENSE.txt", assets)
        (assets / "frida-size.txt").write_text(str((frida / "frida-inject").stat().st_size))
    run(tools / "aapt2.exe", "compile", "--dir", HERE / "res", "-o", work / "res.zip")
    run(tools / "aapt2.exe", "link", "-I", platform, "--manifest", HERE / "AndroidManifest.xml", "-A", assets,
        "--version-code", int(time.time() // 60), "--version-name", version_name, "-o", work / "plain.apk", work / "res.zip")
    run("javac", "-source", "11", "-target", "11", "-Xlint:-options", "-classpath", platform, "-d", work / "classes",
        *(HERE / "src").rglob("*.java"))
    run("java", "-cp", tools / "lib/d8.jar", "com.android.tools.r8.D8", "--release", "--min-api", "29", "--lib", platform,
        "--output", work, *(work / "classes").rglob("*.class"))
    with zipfile.ZipFile(work / "plain.apk", "a", zipfile.ZIP_DEFLATED) as z:
        z.write(work / "classes.dex", "classes.dex")
    run(tools / "zipalign.exe", "-f", "4", work / "plain.apk", work / "aligned.apk")
    run("java", "-jar", tools / "lib/apksigner.jar", "sign", "--ks", keystore, "--ks-pass", f"file:{password}", "--out", out, work / "aligned.apk")
    run("java", "-jar", tools / "lib/apksigner.jar", "verify", out)
Path(str(out) + ".idsig").unlink(missing_ok=True)
print(f"Built {out} ({out.stat().st_size / 1e6:.0f} MB), menu build {version_name}")
