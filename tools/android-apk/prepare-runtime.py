#!/usr/bin/env python3
"""Build the runtime payload for the one-click Android APK.

The script is designed for GitHub Actions (ubuntu-latest) but can also be run
locally on Termux when ``--skip-native-build`` points at an existing
``world_host``.  It performs four jobs:

1. fetch the Termux aarch64 package index and the required .deb packages,
2. cross-compile ``world_host`` with the Android NDK (Ninja Multi-Config),
3. stage the web/server assets under ``android-apk/app/src/main/assets/runtime``,
4. stage node, world_host and the Termux shared libraries under
   ``android-apk/app/src/main/jniLibs/arm64-v8a``.

The Termux libraries are versioned (``libcrypto.so.4``, ``libicuuc.so.79`` ...)
while Android only extracts ``lib*.so`` files from jniLibs.  Every versioned
SONAME is therefore rewritten to a non-versioned ``lib*.so`` name, every
DT_NEEDED entry is updated, and ``$ORIGIN`` is used as the run path.

The generated files are deliberately not committed; see .gitignore.
"""

from __future__ import annotations

import argparse
import bz2
import gzip
import hashlib
import json
import lzma
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
TERMUX_MAIN_BASES = (
    "https://packages-cf.termux.dev/apt/termux-main",
    "https://mirrors.tuna.tsinghua.edu.cn/termux/apt/termux-main",
)
PACKAGES_DIR = "dists/stable/main/binary-aarch64"
PREFIX_RELATIVE = Path("data/data/com.termux/files/usr")
ANDROID_ABI = "arm64-v8a"
ANDROID_PLATFORM = "android-24"
ANDROID_STL = "c++_static"
SYSTEM_LIBRARIES = {
    "libc.so",
    "libm.so",
    "libdl.so",
    "liblog.so",
    "libandroid.so",
    "libstdc++.so",
    "libEGL.so",
    "libGLESv1_CM.so",
    "libGLESv2.so",
    "libGLESv3.so",
    "libOpenSLES.so",
    "libvulkan.so",
    "libmediandk.so",
    "libcamera2ndk.so",
    "libneuralnetworks.so",
    "libjnigraphics.so",
    "libsync.so",
    "libaaudio.so",
    "libamidi.so",
    "libbinder_ndk.so",
    "libnativewindow.so",
    "libnativehelper.so",
}
# The NDK sysroot ships these, but Android devices do not.  They must come
# from the Termux prefix and be packaged in jniLibs.
NDK_ONLY_LIBRARIES = {
    "libc++_shared.so",
    "libc++abi.so",
    "libunwind.so",
    "libclang_rt.asan.so",
    "libclang_rt.asan-aarch64-android.so",
}
ROOT_PACKAGES = ("openssl", "sqlite", "libsqlite", "libc++")


class BuildError(RuntimeError):
    pass


def log(message: str) -> None:
    print(f"[prepare-runtime] {message}", flush=True)


def run(command: list[str], *, cwd: Path | None = None, env: dict | None = None,
        capture: bool = False) -> subprocess.CompletedProcess:
    printable = " ".join(str(part) for part in command)
    log(f"$ {printable}")
    completed = subprocess.run(
        [str(part) for part in command],
        cwd=str(cwd) if cwd else None,
        env=env,
        check=False,
        text=True,
        stdout=subprocess.PIPE if capture else None,
        stderr=subprocess.STDOUT if capture else None,
    )
    if completed.returncode != 0:
        output = f"\n{completed.stdout}" if capture and completed.stdout else ""
        raise BuildError(f"command failed ({completed.returncode}): {printable}{output}")
    return completed


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def download(url: str, destination: Path, *, sha256: str | None = None,
             attempts: int = 3) -> Path:
    destination.parent.mkdir(parents=True, exist_ok=True)
    if destination.exists():
        if sha256 is None or sha256_file(destination) == sha256:
            log(f"cached {destination.name}")
            return destination
        log(f"cached {destination.name} has a different digest; downloading again")
        destination.unlink()
    temporary = destination.with_name(destination.name + ".part")
    last_error: BaseException | None = None
    for attempt in range(1, attempts + 1):
        try:
            log(f"download {url}")
            request = urllib.request.Request(
                url,
                headers={"User-Agent": "florrio-world-android-apk/1.0"},
            )
            with urllib.request.urlopen(request, timeout=300) as response, \
                    temporary.open("wb") as output:
                shutil.copyfileobj(response, output, length=256 * 1024)
            if sha256 is not None:
                actual = sha256_file(temporary)
                if actual != sha256:
                    raise BuildError(
                        f"sha256 mismatch for {url}: expected {sha256}, got {actual}"
                    )
            temporary.replace(destination)
            return destination
        except (urllib.error.URLError, TimeoutError, OSError, BuildError) as error:
            last_error = error
            log(f"download attempt {attempt}/{attempts} failed: {error}")
            try:
                temporary.unlink()
            except FileNotFoundError:
                pass
            if attempt != attempts:
                time.sleep(2 * attempt)
    raise BuildError(f"unable to download {url}: {last_error}")


def decompress_index(raw: bytes, extension: str) -> str:
    if extension == ".xz":
        return lzma.decompress(raw).decode("utf-8")
    if extension == ".gz":
        return gzip.decompress(raw).decode("utf-8")
    if extension == ".bz2":
        return bz2.decompress(raw).decode("utf-8")
    return raw.decode("utf-8")


def fetch_packages(downloads: Path) -> tuple[dict[str, dict], str]:
    errors = []
    for base in TERMUX_MAIN_BASES:
        for extension in (".xz", ".gz", ".bz2", ""):
            url = f"{base}/{PACKAGES_DIR}/Packages{extension}"
            try:
                request = urllib.request.Request(
                    url,
                    headers={"User-Agent": "florrio-world-android-apk/1.0"},
                )
                with urllib.request.urlopen(request, timeout=120) as response:
                    raw = response.read()
                packages = parse_packages(decompress_index(raw, extension))
                if not packages:
                    raise BuildError("empty package index")
                # Keep a copy for debugging CI failures.
                index_copy = downloads / "Packages"
                index_copy.write_text(
                    decompress_index(raw, extension), encoding="utf-8"
                )
                log(f"using package index {url} ({len(packages)} packages)")
                return packages, base
            except (urllib.error.URLError, TimeoutError, OSError, ValueError,
                    lzma.LZMAError, gzip.BadGzipFile, BuildError) as error:
                errors.append(f"{url}: {error}")
                log(f"index unavailable ({url}): {error}")
    raise BuildError("no Termux package index available:\n  " + "\n  ".join(errors))


def parse_packages(text: str) -> dict[str, dict]:
    packages: dict[str, dict] = {}
    current: dict[str, str] = {}

    def flush() -> None:
        nonlocal current
        name = current.get("Package")
        if name:
            packages[name] = current
        current = {}

    for line in text.splitlines():
        if not line.strip():
            flush()
            continue
        if line[0] in " \t":
            # Continuation of a multi-line field; the fields used here are
            # single-line, so it is safe to ignore.
            continue
        if ":" not in line:
            continue
        key, value = line.split(":", 1)
        current[key.strip()] = value.strip()
    flush()
    return packages


def dependency_options(group: str) -> list[str]:
    options = []
    for alternative in group.split("|"):
        value = alternative.strip()
        value = re.sub(r"\s*\([^)]*\)\s*", "", value)
        value = value.split(":", 1)[0].strip()
        if value:
            options.append(value)
    return options


def resolve_packages(packages: dict[str, dict], roots: list[str]) -> list[dict]:
    provides: dict[str, str] = {}
    for name in sorted(packages):
        raw = packages[name].get("Provides", "")
        for group in raw.split(","):
            for value in dependency_options(group):
                provides.setdefault(value, name)

    selected: dict[str, dict] = {}
    unresolved: list[str] = []
    pending = list(roots)
    while pending:
        name = pending.pop()
        if name in selected:
            continue
        package = packages.get(name)
        actual_name = name
        if package is None:
            provider = provides.get(name)
            if provider is None:
                unresolved.append(name)
                log(f"warning: dependency {name!r} is not in the Termux index")
                continue
            actual_name = provider
            package = packages[provider]
        if actual_name in selected:
            continue
        selected[actual_name] = package
        for field in ("Pre-Depends", "Depends"):
            for group in package.get(field, "").split(","):
                for option in dependency_options(group):
                    if option in packages:
                        pending.append(option)
                        break
                    if option in provides:
                        pending.append(provides[option])
                        break
                else:
                    if group.strip():
                        log(f"warning: {actual_name} dependency {group!r} is unresolved")
    return [selected[name] for name in sorted(selected)]


def choose_node_package(packages: dict[str, dict], preferred: str | None) -> tuple[str, dict]:
    candidates = [preferred] if preferred else ["nodejs-lts", "nodejs"]
    failures = []
    for name in candidates:
        package = packages.get(name)
        if package is None:
            failures.append(f"{name}: not present")
            continue
        version = package.get("Version", "")
        match = re.match(r"(\d+)", version)
        major = int(match.group(1)) if match else -1
        if major < 22:
            failures.append(f"{name}: {version} is older than 22")
            continue
        return name, package
    raise BuildError(
        "no Node.js package >= 22 available in the Termux index (" +
        "; ".join(failures) + ")"
    )


def package_major_version(package: dict) -> int:
    match = re.match(r"(\d+)", package.get("Version", ""))
    return int(match.group(1)) if match else -1


def download_package(package: dict, base: str, index_base: str,
                     downloads: Path) -> Path:
    filename = package.get("Filename")
    if not filename:
        raise BuildError(f"package {package.get('Package')} has no Filename")
    sha256 = package.get("SHA256")
    destination = downloads / Path(filename).name
    if destination.exists() and sha256 and sha256_file(destination) == sha256:
        log(f"cached {destination.name}")
        return destination
    candidates = [base]
    for other in TERMUX_MAIN_BASES:
        if other not in candidates:
            candidates.append(other)
    errors = []
    for candidate in candidates:
        url = candidate.rstrip("/") + "/" + urllib.parse.quote(filename)
        try:
            return download(url, destination, sha256=sha256, attempts=2)
        except BuildError as error:
            errors.append(str(error))
            log(f"package download failed from {candidate}: {error}")
    raise BuildError(
        f"unable to download {filename} from any mirror:\n  " + "\n  ".join(errors)
    )


def extract_deb(deb: Path, termux_root: Path) -> None:
    run(["dpkg-deb", "-x", str(deb), str(termux_root)])


def elf_header(path: Path) -> tuple[int, str]:
    with path.open("rb") as handle:
        header = handle.read(64)
    if len(header) < 52 or header[:4] != b"\x7fELF":
        raise BuildError(f"{path} is not an ELF file")
    if header[4] != 2:
        raise BuildError(f"{path} is not a 64-bit ELF file")
    little_endian = header[5] == 1
    endian = "<" if little_endian else ">"
    machine = struct.unpack_from(endian + "H", header, 18)[0]
    ph_offset = struct.unpack_from(endian + "Q", header, 32)[0]
    ph_entry_size = struct.unpack_from(endian + "H", header, 54)[0]
    ph_count = struct.unpack_from(endian + "H", header, 56)[0]
    interpreter = ""
    with path.open("rb") as handle:
        for index in range(ph_count):
            handle.seek(ph_offset + index * ph_entry_size)
            entry = handle.read(56)
            if len(entry) < 56:
                break
            p_type = struct.unpack_from(endian + "I", entry, 0)[0]
            if p_type != 3:  # PT_INTERP
                continue
            p_offset = struct.unpack_from(endian + "Q", entry, 8)[0]
            p_filesz = struct.unpack_from(endian + "Q", entry, 32)[0]
            handle.seek(p_offset)
            interpreter = handle.read(p_filesz).split(b"\x00", 1)[0].decode(
                "utf-8", "replace"
            )
            break
    return machine, interpreter


def check_aarch64(path: Path, *, executable: bool = False) -> str:
    machine, interpreter = elf_header(path)
    if machine != 183:  # EM_AARCH64
        raise BuildError(f"{path} is not an aarch64 ELF (e_machine={machine})")
    if executable:
        if interpreter != "/system/bin/linker64":
            log(f"setting interpreter of {path.name} to /system/bin/linker64")
            run(["patchelf", "--set-interpreter", "/system/bin/linker64", str(path)])
            interpreter = "/system/bin/linker64"
        if interpreter != "/system/bin/linker64":
            raise BuildError(f"{path} has unexpected interpreter {interpreter!r}")
    return interpreter


def patchelf_output(path: Path, flag: str) -> str:
    completed = run(["patchelf", flag, str(path)], capture=True)
    return (completed.stdout or "").strip()


def print_needed(path: Path) -> list[str]:
    output = patchelf_output(path, "--print-needed")
    return [line.strip() for line in output.splitlines() if line.strip()]


def ensure_sqlite_soname(prefix: Path) -> Path:
    """libsqlite3 has no DT_SONAME in Termux; a full path would end up in
    world_host's DT_NEEDED.  Give it the library name Node already expects."""
    unversioned = prefix / "lib" / "libsqlite3.so"
    if not unversioned.exists():
        candidates = sorted((prefix / "lib").glob("libsqlite3.so*"))
        if not candidates:
            raise BuildError(f"sqlite3 shared library not found in {prefix / 'lib'}")
        unversioned = candidates[0]
    real = unversioned.resolve()
    soname = patchelf_output(real, "--print-soname")
    if soname != "libsqlite3.so":
        run(["patchelf", "--set-soname", "libsqlite3.so", str(real)])
        log(f"set SONAME of {real.name} to libsqlite3.so")
    return unversioned


def find_ndk() -> Path:
    candidates: list[Path] = []
    for variable in ("ANDROID_NDK_HOME", "ANDROID_NDK_ROOT"):
        value = os.environ.get(variable)
        if value:
            candidates.append(Path(value))
    for variable in ("ANDROID_SDK_ROOT", "ANDROID_HOME"):
        value = os.environ.get(variable)
        if not value:
            continue
        sdk = Path(value)
        ndk_root = sdk / "ndk"
        if ndk_root.is_dir():
            candidates.extend(
                sorted(
                    (entry for entry in ndk_root.iterdir() if entry.is_dir()),
                    key=lambda entry: entry.name,
                    reverse=True,
                )
            )
        candidates.append(sdk / "ndk-bundle")
    candidates.append(Path.home() / "Android" / "Sdk" / "ndk")
    for candidate in candidates:
        if (candidate / "build" / "cmake" / "android.toolchain.cmake").is_file():
            log(f"using Android NDK at {candidate}")
            version = candidate / "source.properties"
            if version.exists():
                for line in version.read_text(encoding="utf-8").splitlines():
                    if line.startswith("Pkg.Revision"):
                        log(f"NDK {line}")
            return candidate
    raise BuildError(
        "Android NDK not found. Set ANDROID_NDK_HOME or install an NDK under "
        "$ANDROID_SDK_ROOT/ndk."
    )


def find_boost_archive(downloads: Path) -> Path:
    lock_path = ROOT / "cmake" / "dependencies.lock.json"
    if not lock_path.exists():
        raise BuildError(f"missing {lock_path}")
    lock = json.loads(lock_path.read_text(encoding="utf-8"))
    boost = lock["dependencies"]["boost"]
    filename = Path(urllib.parse.urlparse(boost["url"]).path).name
    return download(
        boost["url"], downloads / filename, sha256=boost.get("sha256", "")
    )


def detect_openssl(prefix: Path) -> tuple[Path, Path, Path, str]:
    include3 = prefix / "include" / "openssl-3"
    crypto3 = prefix / "lib" / "libcrypto.so.3"
    ssl3 = prefix / "lib" / "libssl.so.3"
    if (include3 / "openssl" / "opensslv.h").exists() and crypto3.exists() and ssl3.exists():
        header = (include3 / "openssl" / "opensslv.h").read_text(
            encoding="utf-8", errors="replace"
        )
        version = re.search(r'OPENSSL_VERSION_STR\s+"([^"]+)"', header)
        log(
            "building world_host against Termux OpenSSL 3"
            + (f" ({version.group(1)})" if version else "")
            + " (node itself uses the main openssl package)"
        )
        return include3, crypto3, ssl3, version.group(1) if version else "3"
    include = prefix / "include"
    crypto = prefix / "lib" / "libcrypto.so"
    ssl = prefix / "lib" / "libssl.so"
    if not (include / "openssl" / "opensslv.h").exists():
        raise BuildError(f"OpenSSL headers not found under {prefix / 'include'}")
    if not crypto.exists() or not ssl.exists():
        raise BuildError(f"OpenSSL shared libraries not found under {prefix / 'lib'}")
    header = (include / "openssl" / "opensslv.h").read_text(
        encoding="utf-8", errors="replace"
    )
    version = re.search(r'OPENSSL_VERSION_STR\s+"([^"]+)"', header)
    log(
        "building world_host against Termux OpenSSL "
        + (version.group(1) if version else "(unknown)")
    )
    return include, crypto, ssl, version.group(1) if version else "unknown"


def build_world_host(prefix: Path, work_dir: Path, jobs: int) -> Path:
    ndk = find_ndk()
    boost = find_boost_archive(work_dir / "downloads")
    include, crypto, ssl, _ = detect_openssl(prefix)
    sqlite_library = ensure_sqlite_soname(prefix)
    sqlite_include = prefix / "include"
    if not (sqlite_include / "sqlite3.h").exists():
        raise BuildError(f"sqlite3.h not found under {sqlite_include}")
    build_dir = work_dir / "cmake-android"
    build_dir.mkdir(parents=True, exist_ok=True)
    toolchain = ndk / "build" / "cmake" / "android.toolchain.cmake"
    cmake_args = [
        "cmake",
        "-S", str(ROOT),
        "-B", str(build_dir),
        "-G", "Ninja Multi-Config",
        f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
        f"-DANDROID_NDK={ndk}",
        f"-DANDROID_ABI={ANDROID_ABI}",
        f"-DANDROID_PLATFORM={ANDROID_PLATFORM}",
        f"-DANDROID_STL={ANDROID_STL}",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DBUILD_TESTING=OFF",
        f"-DOPENSSL_ROOT_DIR={prefix}",
        f"-DOPENSSL_INCLUDE_DIR={include}",
        f"-DOPENSSL_CRYPTO_LIBRARY={crypto}",
        f"-DOPENSSL_SSL_LIBRARY={ssl}",
        f"-DSQLite3_INCLUDE_DIR={sqlite_include}",
        f"-DSQLite3_LIBRARY={sqlite_library}",
        f"-DWORLD_BOOST_ARCHIVE={boost}",
    ]
    # Do NOT pass CMAKE_PREFIX_PATH=<Termux prefix>: that prefix contains an
    # aarch64 node binary in bin/, and CMake's find_program(WORLD_NODE_EXECUTABLE)
    # would select it as the *host* tool for cmake/ProtocolCheck.cmake.  OpenSSL
    # and SQLite are supplied explicitly above, so the prefix is not needed as
    # a global search path.
    host_node = shutil.which("node")
    if host_node:
        log(f"protocol check will use host node: {host_node}")
        cmake_args.append(f"-DWORLD_NODE_EXECUTABLE={host_node}")
    else:
        log("warning: no host node found; the CMake protocol check will be skipped")
    run(cmake_args)
    run([
        "cmake",
        "--build", str(build_dir),
        "--config", "Release",
        "--target", "world_host",
        "--parallel", str(jobs),
    ])
    output = build_dir / "Release" / "world_host"
    if not output.is_file():
        raise BuildError(f"world_host was not produced at {output}")
    check_aarch64(output, executable=True)
    log(f"built {output} ({output.stat().st_size} bytes)")
    return output


def is_system_library(name: str, ndk: Path | None) -> bool:
    if name in SYSTEM_LIBRARIES:
        return True
    if name in NDK_ONLY_LIBRARIES:
        return False
    if ndk is None:
        return False
    sysroot_lib = ndk / "toolchains" / "llvm" / "prebuilt"
    for prebuilt in sysroot_lib.glob("*"):
        arch_root = prebuilt / "sysroot" / "usr" / "lib" / "aarch64-linux-android"
        if not arch_root.is_dir():
            continue
        if any(arch_root.glob(f"*/{name}")) or (arch_root / name).exists():
            return True
    return False


def library_target_name(soname: str) -> str:
    if re.fullmatch(r"lib[A-Za-z0-9_+.-]+\.so", soname):
        return soname
    match = re.fullmatch(r"(lib[A-Za-z0-9_+.-]+?)\.so\.(.+)", soname)
    if match:
        version = re.sub(r"[^A-Za-z0-9_]", "_", match.group(2))
        return f"{match.group(1)}{version}.so"
    sanitized = re.sub(r"[^A-Za-z0-9_+.-]", "_", soname)
    if sanitized.endswith(".so"):
        return sanitized
    return sanitized + ".so"


def collect_runtime_libraries(prefix: Path, executables: list[Path],
                              ndk: Path | None) -> tuple[dict[str, str], set[str]]:
    """Return (needed-name -> target-name mapping, system library names)."""
    pending: list[tuple[str, str]] = []
    for executable in executables:
        for name in print_needed(executable):
            pending.append((name, executable.name))
    seen_names: set[str] = set()
    needed_by_real: dict[Path, set[str]] = {}
    system: set[str] = set()
    while pending:
        raw, needed_by = pending.pop()
        name = Path(raw).name
        if not name:
            continue
        if name in seen_names:
            continue
        seen_names.add(name)
        if is_system_library(name, ndk):
            system.add(name)
            continue
        library_path = prefix / "lib" / name
        if not library_path.exists():
            matches = sorted((prefix / "lib").glob(f"*/{name}"))
            if matches:
                library_path = matches[0]
            else:
                raise BuildError(
                    f"missing shared library {name} (needed by {needed_by}); "
                    f"looked in {prefix / 'lib'}"
                )
        real = library_path.resolve()
        needed_by_real.setdefault(real, set()).add(name)
        check_aarch64(real)
        for dependency in print_needed(real):
            pending.append((dependency, real.name))

    mapping: dict[str, str] = {}
    used_targets: set[str] = set()
    for real, names in sorted(needed_by_real.items(), key=lambda item: str(item[0])):
        unversioned = sorted(
            name for name in names if re.fullmatch(r"lib[A-Za-z0-9_+.-]+\.so", name)
        )
        preferred = unversioned[0] if unversioned else sorted(names)[0]
        target = library_target_name(preferred)
        if target in used_targets:
            raise BuildError(f"target library name collision: {target}")
        used_targets.add(target)
        for name in names:
            mapping[name] = target
        log(f"bundle {real.name} as {target} (needed as: {', '.join(sorted(names))})")
    return mapping, system


def copy_runtime_libraries(prefix: Path, host: Path, node: Path, native_dir: Path,
                           ndk: Path | None) -> None:
    mapping, system = collect_runtime_libraries(prefix, [node, host], ndk)

    # Android 15+ devices may use 16 KiB pages.  Keeping every segment aligned
    # to at least 16 KiB also makes patchelf's rewrites much smaller than its
    # default alignment when a binary already uses 0x4000 segments.
    page_size = "16384"

    def patch(path: Path, *, soname: str | None, replacements: list[tuple[str, str]],
              interpreter: str | None, set_rpath: bool) -> None:
        command = ["patchelf", "--page-size", page_size]
        changed = False
        if soname is not None and patchelf_output(path, "--print-soname") != soname:
            command += ["--set-soname", soname]
            changed = True
        if set_rpath and patchelf_output(path, "--print-rpath") != "$ORIGIN":
            command += ["--set-rpath", "$ORIGIN"]
            changed = True
        if interpreter is not None and patchelf_output(path, "--print-interpreter") != interpreter:
            command += ["--set-interpreter", interpreter]
            changed = True
        for old, new in replacements:
            command += ["--replace-needed", old, new]
            changed = True
        if changed:
            run(command + [str(path)])

    def replacements_for(path: Path) -> list[tuple[str, str]]:
        replacements: list[tuple[str, str]] = []
        for needed in print_needed(path):
            base = Path(needed).name
            if base in mapping:
                new_name = mapping[base]
                if new_name != needed:
                    replacements.append((needed, new_name))
            elif base in system and base != needed:
                # Absolute Termux paths can end up in DT_NEEDED when a library
                # has no SONAME (libsqlite3 did before this script fixed it).
                replacements.append((needed, base))
        return replacements

    copied_targets: dict[str, Path] = {}
    for name, target in sorted(mapping.items()):
        if target in copied_targets:
            continue
        source = prefix / "lib" / name
        if not source.exists():
            matches = sorted((prefix / "lib").glob(f"*/{name}"))
            if not matches:
                raise BuildError(f"cannot locate library {name} for bundling")
            source = matches[0]
        destination = native_dir / target
        shutil.copyfile(source.resolve(), destination)
        os.chmod(destination, 0o755)
        check_aarch64(destination)
        patch(
            destination,
            soname=target,
            replacements=replacements_for(source),
            interpreter=None,
            set_rpath=True,
        )
        copied_targets[target] = destination
    log(f"bundled {len(copied_targets)} Termux libraries")

    # Copy the two executables under lib*.so names so that the Android package
    # manager extracts and marks them executable.
    node_source = node
    host_source = host
    node_target = native_dir / "libnode.so"
    host_target = native_dir / "libworld_host.so"
    shutil.copyfile(node_source, node_target)
    os.chmod(node_target, 0o755)
    shutil.copyfile(host_source, host_target)
    os.chmod(host_target, 0o755)
    for target in (node_target, host_target):
        check_aarch64(target, executable=True)
    patch(
        node_target,
        soname=None,
        replacements=replacements_for(node_source),
        interpreter="/system/bin/linker64",
        set_rpath=True,
    )
    patch(
        host_target,
        soname=None,
        replacements=replacements_for(host_source),
        interpreter="/system/bin/linker64",
        set_rpath=True,
    )

    all_files = [node_target, host_target, *sorted(copied_targets.values())]
    known_targets = {path.name for path in all_files}

    print("Library rewrites:")
    for name in sorted(mapping):
        target = mapping[name]
        if name != target:
            print(f"  {name} -> {target}")
    print("Final jniLibs entries:")
    for path in sorted(native_dir.iterdir()):
        if path.is_file():
            print(f"  {path.name} ({path.stat().st_size} bytes)")

    unresolved = []
    for path in all_files:
        for needed in print_needed(path):
            base = Path(needed).name
            if base not in known_targets and base not in system and \
                    base not in SYSTEM_LIBRARIES:
                unresolved.append(f"{path.name}: {needed}")
    if unresolved:
        raise BuildError("unresolved native dependencies:\n  " + "\n  ".join(unresolved))
    log("all native DT_NEEDED entries are bundled or provided by Android")


def copy_file(source: Path, destination: Path) -> None:
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, destination)


def copy_runtime_assets(assets_dir: Path, prefix: Path) -> None:
    if assets_dir.exists():
        shutil.rmtree(assets_dir)
    runtime = assets_dir / "runtime"
    runtime.mkdir(parents=True)

    for relative in ("tools/client", "tools/protocol", "web", "protocol"):
        source = ROOT / relative
        if not source.is_dir():
            raise BuildError(f"missing runtime directory: {relative}")
        shutil.copytree(source, runtime / relative, dirs_exist_ok=True)
        log(f"copied {relative}")

    def ignore_data(directory: str, names: list[str]) -> set[str]:
        ignored = set()
        if Path(directory).resolve() == (ROOT / "data").resolve():
            if "local" in names:
                ignored.add("local")
        return ignored

    shutil.copytree(ROOT / "data", runtime / "data", ignore=ignore_data,
                    dirs_exist_ok=True)
    log("copied data (excluding data/local)")

    # serve.mjs imports the network fixture from tests/.  Only that one file
    # is part of the runtime closure; the rest of tests/ is not shipped.
    fixture = ROOT / "tests" / "browser" / "network-fixture.mjs"
    if not fixture.is_file():
        raise BuildError(f"missing runtime fixture: {fixture}")
    copy_file(fixture, runtime / "tests" / "browser" / "network-fixture.mjs")

    for name in ("package.json", "package-lock.json"):
        source = ROOT / name
        if source.is_file():
            copy_file(source, runtime / name)

    # Node was built with Termux's OpenSSL defaults, whose compiled-in CA path
    # does not exist inside this app.  Ship the CA bundle and point
    # SSL_CERT_FILE at it from ServerManager.
    certificates = prefix / "etc" / "tls" / "cert.pem"
    if certificates.is_file():
        copy_file(certificates, runtime / "etc" / "tls" / "cert.pem")

    manifest_path = ROOT / "reference" / "client-manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    copy_file(manifest_path, runtime / "reference" / "client-manifest.json")
    copied_reference = 0
    for entry in manifest.get("files", []):
        relative = entry["path"]
        source = ROOT / relative
        if not source.is_file():
            raise BuildError(
                f"reference manifest lists a missing file: {relative}"
            )
        copy_file(source, runtime / relative)
        copied_reference += 1
    log(f"copied {copied_reference} reference files from client-manifest.json")

    (runtime / "build" / "world" / "native").mkdir(parents=True, exist_ok=True)

    digest = hashlib.sha256()
    file_count = 0
    total_bytes = 0
    for path in sorted(runtime.rglob("*")):
        if not path.is_file():
            continue
        if path.name == "runtime-version.txt":
            continue
        relative = path.relative_to(runtime).as_posix()
        digest.update(relative.encode("utf-8"))
        digest.update(b"\x00")
        total_bytes += path.stat().st_size
        with path.open("rb") as handle:
            for chunk in iter(lambda: handle.read(1024 * 1024), b""):
                digest.update(chunk)
        digest.update(b"\x00")
        file_count += 1
    version = digest.hexdigest()
    (runtime / "runtime-version.txt").write_text(version + "\n", encoding="utf-8")
    log(
        f"staged {file_count} runtime asset files ({total_bytes / 1024 / 1024:.1f} MiB); "
        f"runtime digest {version[:16]}"
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work-dir", type=Path, default=ROOT / "build-apk",
                        help="scratch directory (default: build-apk)")
    parser.add_argument("--jobs", type=int, default=4,
                        help="parallel native build jobs (default: 4)")
    parser.add_argument("--node-package", default=None,
                        help="force the Termux node package (nodejs-lts or nodejs)")
    parser.add_argument("--skip-native-build", action="store_true",
                        help="use an existing world_host instead of running CMake")
    parser.add_argument("--world-host", type=Path, default=None,
                        help="world_host path used with --skip-native-build")
    parser.add_argument("--skip-assets", action="store_true",
                        help="only build/stage native libraries")
    parser.add_argument("--skip-native", action="store_true",
                        help="only stage assets (used for local asset tests)")
    args = parser.parse_args()

    started = time.time()
    work_dir = args.work_dir.resolve()
    downloads = work_dir / "downloads"
    termux_root = work_dir / "termux-root"
    prefix = termux_root / PREFIX_RELATIVE
    native_dir = ROOT / "android-apk" / "app" / "src" / "main" / "jniLibs" / ANDROID_ABI
    assets_dir = ROOT / "android-apk" / "app" / "src" / "main" / "assets"

    work_dir.mkdir(parents=True, exist_ok=True)
    downloads.mkdir(parents=True, exist_ok=True)

    try:
        packages, index_base = fetch_packages(downloads)
        node_name, node_package = choose_node_package(packages, args.node_package)
        log(
            f"selected {node_name} {node_package.get('Version')} "
            f"(Node.js major {package_major_version(node_package)})"
        )
        roots = [node_name, *ROOT_PACKAGES]
        selected = resolve_packages(packages, roots)
        log(
            "Termux packages ({}): {}".format(
                len(selected),
                ", ".join(
                    f"{package['Package']}={package.get('Version')}"
                    for package in selected
                ),
            )
        )

        # dpkg-deb -x overlays the packages.  Start from a clean prefix so
        # removed packages cannot leak into the APK.
        if termux_root.exists():
            shutil.rmtree(termux_root)
        termux_root.mkdir(parents=True)
        for package in selected:
            deb = download_package(package, index_base, index_base, downloads)
            extract_deb(deb, termux_root)
        node_binary = prefix / "bin" / "node"
        if not node_binary.is_file():
            raise BuildError(f"Termux node binary was not extracted at {node_binary}")
        check_aarch64(node_binary, executable=True)
        log(f"Termux node: {node_binary} ({node_binary.stat().st_size} bytes)")
        print(f"Node.js package: {node_name} {node_package.get('Version')}")
        print(f"Termux prefix: {prefix}")

        if args.skip_native:
            log("--skip-native requested; skipping world_host build and jniLibs")
        else:
            if args.skip_native_build:
                host = args.world_host
                if host is None:
                    candidates = [
                        work_dir / "world_host",
                        ROOT / "build" / "world" / "native" / "world_host",
                    ]
                    host = next((path for path in candidates if path.exists()), None)
                if host is None:
                    raise BuildError(
                        "--skip-native-build needs --world-host or build-apk/world_host"
                    )
                host = host.resolve()
                log(f"using existing world_host {host}")
                check_aarch64(host, executable=True)
            else:
                host = build_world_host(prefix, work_dir, max(1, args.jobs))
            if native_dir.exists():
                shutil.rmtree(native_dir)
            native_dir.mkdir(parents=True)
            ndk = None if args.skip_native_build else find_ndk()
            copy_runtime_libraries(prefix, host, node_binary, native_dir, ndk)

        if not args.skip_assets:
            copy_runtime_assets(assets_dir, prefix)

        elapsed = time.time() - started
        log(f"done in {elapsed:.1f}s")
        print("\nRuntime ready:")
        print(f"  assets:   {assets_dir / 'runtime'}")
        print(f"  jniLibs:  {native_dir}")
        print(f"  prefix:   {prefix}")
        return 0
    except BuildError as error:
        print(f"\n[prepare-runtime] ERROR: {error}", file=sys.stderr, flush=True)
        return 1
    except KeyboardInterrupt:
        print("\n[prepare-runtime] interrupted", file=sys.stderr, flush=True)
        return 130


if __name__ == "__main__":
    sys.exit(main())
