import base64, hashlib, os, re, shutil, subprocess, sys
from pathlib import Path

from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec

import hyperviper_server as hv

SHARED = [".gitattributes", ".gitignore", "CMakeLists.txt", "HyperViper Server.pyw", "LICENSE", "README.md",
          "dev-build.bat", "launcher", "pc", "scripts", "src", "steam", "tests"]
SETTING = "github.txt"
STEAM = "steam-update.bin"
STEAM_EXE = "HyperViper-Steam-Launcher.exe"


class PublishError(Exception):
    pass


def repository():
    try:
        name = (hv.KEYS / SETTING).read_text().strip()
    except OSError:
        return ""
    return name if valid(name) else ""


def valid(name):
    return re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9-]{0,38}/[A-Za-z0-9._-]{1,100}", name) is not None


def update_url(name, file="update.bin"):
    return f"https://raw.githubusercontent.com/{name}/updates/{file}"


def public_numbers(key):
    n = key.public_key().public_numbers()
    return n.x.to_bytes(32, "big") + n.y.to_bytes(32, "big")


def steam_order(built):
    minutes = int(built - 1767225600) // 60
    return f"{minutes // 1440}.{minutes % 1440}"


def sign_steam(key, order, exe):
    line = f"HyperViperSteam {order} {len(exe)} {hashlib.sha256(exe).hexdigest()}"
    return f"{line}\n{base64.b64encode(key.sign(line.encode(), ec.ECDSA(hashes.SHA256()))).decode()}\n".encode() + exe


def build_steam(root):
    r = subprocess.run([sys.executable, "-B", str(root / "steam/build.py")], capture_output=True, text=True, errors="replace", creationflags=hv.NO_WINDOW)
    if r.returncode:
        lines = (r.stdout + r.stderr).strip().splitlines()
        raise PublishError(f"Not published: the Steam launcher couldn't be built, so it wouldn't match. {lines[-1] if lines else ''}")


def steam_update(builder, log):
    folder, build = builder.root / "build/steam", builder.manifest.split()
    exe, stamp = folder / "HyperViper Steam Launcher.exe", folder / "built-from.txt"
    if not exe.is_file():
        log("The Steam launcher was never built here, so the public one stays.")
        return {}
    if not stamp.is_file() or stamp.read_text() != builder.tried:
        log(f"Building the Steam launcher {build[0]}...")
        build_steam(builder.root)
        if stamp.read_text() != builder.tried:
            raise PublishError("The code changed while it was being built. Try again.")
    data, order = exe.read_bytes(), steam_order(int(build[1]))
    try:
        last = (builder.root / "build/github-updates" / STEAM).read_bytes()
        old = last.split(b"\n", 1)[0].decode().split()
    except OSError:
        return {STEAM: sign_steam(builder.key, order, data)}
    if old[3] == hashlib.sha256(data).hexdigest():
        return {STEAM: last}
    number = lambda v: [int(x) for x in v.split(".")]
    if number(order) <= number(old[1]):
        raise PublishError("The public Steam launcher is newer than this one. Change something, or wait a minute and build again.")
    return {STEAM: sign_steam(builder.key, order, data)}


def shared_files(root):
    for top in SHARED:
        path = root / top
        for f in sorted(path.rglob("*")) if path.is_dir() else [path]:
            if f.is_file() and "__pycache__" not in f.parts and f.suffix not in (".apk", ".pem", ".keystore", ".pyc"):
                yield f.relative_to(root).as_posix(), f.read_bytes()


def check_private(files):
    home = str(Path.home())
    secrets = [b"-----BEGIN " + b"PRIVATE KEY", b"-----BEGIN " + b"EC PRIVATE KEY",
               home.lower().encode("utf-16-le"), *(h.lower().encode() for h in (home, home.replace("\\", "/"), home.replace("\\", "\\\\")))]
    for name, data in files.items():
        if any(s in data or s in data.lower() for s in secrets):
            raise PublishError(f"Not published: {name} has private information in it (a key or your user folder's name).")


def publish(builder, name, log=print, apk=None, remote=None):
    if not valid(name):
        raise PublishError("The repository has to look like owner/name.")
    builder.refresh()
    with builder.lock:
        if builder.state != "ready":
            raise PublishError("The newest code doesn't compile yet, so nothing was published.")
        manifest, signature, data = builder.manifest, builder.signature, builder.zip
        source = dict(shared_files(builder.root))
    build = {"update.bin": f"{manifest}\n{signature}\n".encode() + data}
    build.update(steam_update(builder, log))
    if STEAM in build:
        build[STEAM_EXE] = build[STEAM].split(b"\n", 2)[2]
    if apk:
        build["HyperViper-Launcher.apk"] = Path(apk).read_bytes()
    check_private({**source, **build})
    remote = remote or f"https://github.com/{name}.git"
    title = "Build " + manifest.split()[0]
    changed = push(builder.root / "build/github-main", remote, name, "main", source, title, log)
    changed |= push(builder.root / "build/github-updates", remote, name, "updates", build, title, log, keep=("HyperViper-Launcher.apk", STEAM, STEAM_EXE))
    log(f"{title} is public. Launchers get it the next time they check." if changed else f"{title} was already public.")


def push(folder, remote, name, branch, files, title, log, keep=()):
    env = {**os.environ, "GIT_TERMINAL_PROMPT": "0", "TZ": "UTC"}
    owner = name.split("/")[0]

    def git(*command, ok=(0,)):
        r = subprocess.run(["git", "-c", "core.autocrlf=false", "-c", "core.safecrlf=false", "-c", "commit.gpgsign=false",
                            "-c", f"user.name={owner}", "-c", f"user.email={owner}@users.noreply.github.com", *command],
                           cwd=folder, env=env, capture_output=True, text=True, errors="replace", creationflags=hv.NO_WINDOW)
        if r.returncode not in ok:
            lines = [l for l in r.stderr.splitlines() if l.strip()]
            raise PublishError(f"GitHub: {lines[0] if lines else 'git ' + command[0] + ' failed'}")
        return r

    folder.mkdir(parents=True, exist_ok=True)
    if not (folder / ".git").exists():
        git("init", "-q")
        git("remote", "add", "origin", remote)
    git("remote", "set-url", "origin", remote)
    if git("ls-remote", "--heads", "origin", f"refs/heads/{branch}").stdout.strip():
        git("fetch", "-q", "--depth", "1", "origin", f"refs/heads/{branch}")
        git("checkout", "-q", "-f", "--detach", "FETCH_HEAD")
    else:
        git("checkout", "-q", "--orphan", f"new-{branch}", ok=(0, 128))
    for old in folder.iterdir():
        if old.name != ".git" and old.name not in keep:
            shutil.rmtree(old) if old.is_dir() else old.unlink()
    for path, data in files.items():
        target = folder / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    git("add", "-A", "-f")
    if git("diff", "--cached", "--quiet", ok=(0, 1)).returncode == 0:
        return False
    git("commit", "-q", "-m", title)
    log(f"Sending {'the source code' if branch == 'main' else 'the build'} to GitHub...")
    git("push", "-q", "origin", f"HEAD:refs/heads/{branch}")
    return True


if __name__ == "__main__":
    try:
        publish(hv.Builder(), repository(), apk=sys.argv[1] if len(sys.argv) > 1 else None)
    except PublishError as e:
        sys.exit(str(e))
