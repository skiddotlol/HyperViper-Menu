import base64, hashlib, http.server, io, ipaddress, json, os, re, shutil, socket, subprocess, threading, time, zipfile
from pathlib import Path

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec

ROOT = Path(__file__).resolve().parent.parent
LIB = "libhyperviper-menu.so"
HTTP_PORT, FIND_PORT = 47800, 47801
KEYS = Path.home() / ".hyperviper"
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)


def signing_key():
    path = KEYS / "update-key.pem"
    if not path.exists():
        KEYS.mkdir(exist_ok=True)
        key = ec.generate_private_key(ec.SECP256R1())
        path.write_bytes(key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                                           serialization.NoEncryption()))
    return serialization.load_pem_private_key(path.read_bytes(), None)


class BuildError(Exception):
    pass


class Builder:
    def __init__(self, root=ROOT, log=print):
        self.root, self.log = Path(root), log
        self.lock = threading.Lock()
        self.state, self.error = "building", ""
        self.zip = self.manifest = self.signature = None
        self.tried = None
        self.key = signing_key()

    def sources(self):
        files = [self.root / "CMakeLists.txt", self.root / "LICENSE"]
        files += [self.root / "scripts/headset" / n for n in ("run.sh", "load.js")]
        return files + sorted(p for p in (self.root / "src").rglob("*") if p.is_file())

    def steam_sources(self):
        steam = self.root / "steam"
        own = sorted(p for n in ("launcher", "menu", "plugin") for p in (steam / n).rglob("*") if p.is_file())
        return [p for p in (steam / "build.py",) if p.is_file()] + own

    def fingerprint(self):
        h = hashlib.sha256()
        for f in self.sources() + self.steam_sources():
            data = f.read_bytes()
            h.update(f"{f.relative_to(self.root).as_posix()}\0{len(data)}\0".encode() + data)
        return h.hexdigest()

    def refresh(self, force=False):
        if not self.lock.acquire(blocking=False):
            return
        try:
            source = self.fingerprint()
            if source == self.tried and not force:
                return
            self.state = "building"
            self.log("Source changed, compiling..." if self.tried else "Compiling...")
            start = time.time()
            self.package(self.compile(), source)
            self.tried, self.state = source, "ready"
            self.log(f"Build {self.manifest.split()[0]} is ready ({time.time() - start:.0f}s)")
        except (BuildError, OSError) as e:
            self.tried, self.state, self.error = source if "source" in locals() else None, "failed", str(e)
            self.log(f"Build failed: {e}")
        finally:
            self.lock.release()

    def run(self, *command):
        r = subprocess.run(command, cwd=self.root, capture_output=True, text=True, errors="replace",
                           creationflags=NO_WINDOW)
        if r.returncode:
            text = r.stdout + r.stderr
            first = next((l for l in text.splitlines() if "error:" in l.lower()), text.strip()[-300:])
            for root in (str(self.root), self.root.as_posix()):
                first = re.sub(re.escape(root) + r"[\\/]?", "", first, flags=re.I)
            raise BuildError(first.strip().replace(str(Path.home()), "~").replace(Path.home().as_posix(), "~"))

    def compile(self):
        ndk = Path(os.environ.get("ANDROID_NDK_HOME") or Path.home() / "android-ndk-r29").as_posix()
        if not os.path.exists(f"{ndk}/build/cmake/android.toolchain.cmake"):
            raise BuildError("The Android NDK isn't installed")
        for tool in ("cmake", "ninja"):
            if not shutil.which(tool):
                raise BuildError(f"{tool} isn't installed")
        self.run("cmake", "-S", ".", "-B", "build", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
                 f"-DCMAKE_TOOLCHAIN_FILE={ndk}/build/cmake/android.toolchain.cmake",
                 "-DANDROID_ABI=arm64-v8a", "-DANDROID_PLATFORM=android-29", "-DANDROID_STL=c++_static")
        self.run("cmake", "--build", "build", "--target", "hyperviper-menu")
        return (self.root / "build" / LIB).read_bytes()

    def package(self, lib, source):
        out = io.BytesIO()
        with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
            def add(name, data):
                z.writestr(zipfile.ZipInfo(name, (2020, 1, 1, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)
            add(LIB, lib)
            for f in self.sources():
                name = f.relative_to(self.root).as_posix()
                data = f.read_bytes()
                if name.startswith("scripts/headset/"):
                    data = data.replace(b"\r\n", b"\n")
                    add(f.name, data)
                add("source/" + name, data)
            add("LICENSE", (self.root / "LICENSE").read_bytes())
            add("BUILD", source[:7].encode())
        data = out.getvalue()
        sha = hashlib.sha256(data).hexdigest()
        saved = self.root / "build/HyperViper-Menu.json"
        try:
            old = json.loads(saved.read_text())
        except (OSError, ValueError):
            old = {}
        built = old["built"] if old.get("sha256") == sha else int(time.time())
        info = {"version": source[:7], "built": built, "size": len(data), "sha256": sha}
        saved.write_text(json.dumps(info))
        (self.root / "build/HyperViper-Menu.zip").write_bytes(data)
        self.zip, self.manifest = data, f"{info['version']} {built} {len(data)} {sha}"
        self.signature = base64.b64encode(
            self.key.sign(self.manifest.encode(), ec.ECDSA(hashes.SHA256()))).decode()

    def answer(self):
        threading.Thread(target=self.refresh, daemon=True).start()
        time.sleep(0.15)
        state = self.state
        error = " ".join(self.error.split()) if state == "failed" else ""
        good = state != "building" and self.manifest
        return "\n".join([state, error, self.manifest if good else "", self.signature if good else ""])


def local_address():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        try:
            s.connect(("192.0.2.1", 9))
            return s.getsockname()[0]
        except OSError:
            return "127.0.0.1"


def start(builder, log=print, http_port=HTTP_PORT, find_port=FIND_PORT):
    class Handler(http.server.BaseHTTPRequestHandler):
        timeout = 20

        def do_GET(self):
            if not ipaddress.ip_address(self.client_address[0]).is_private:
                return self.send_error(403)
            if self.path == "/update":
                body, kind = builder.answer().encode(), "text/plain; charset=utf-8"
            elif self.path == "/menu.zip" and builder.zip:
                body, kind = builder.zip, "application/zip"
                log(f"Sending the menu to {self.client_address[0]}")
            else:
                return self.send_error(404)
            self.send_response(200)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *a):
            pass

    class Server(http.server.ThreadingHTTPServer):
        allow_reuse_address = False
        daemon_threads = True

        def handle_error(self, *a):
            pass

    server = Server(("0.0.0.0", http_port), Handler)
    find = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    find.bind(("0.0.0.0", find_port))

    def answer_searches():
        while True:
            try:
                data, who = find.recvfrom(64)
                if data == b"HYPERVIPER?" and ipaddress.ip_address(who[0]).is_private:
                    find.sendto(f"HYPERVIPER {http_port}".encode(), who)
            except ConnectionResetError:
                continue
            except OSError:
                return

    def watch():
        while True:
            try:
                builder.refresh()
            except OSError:
                pass
            time.sleep(2)

    for job in (server.serve_forever, answer_searches, watch):
        threading.Thread(target=job, daemon=True).start()
    return server, find
