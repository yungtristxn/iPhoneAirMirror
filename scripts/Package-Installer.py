"""Wrap a verified portable package in a per-user Inno installer.

Compilation only: never installs, launches the receiver, changes Windows settings
or signs/publishes anything. Existing outputs and portable packages are preserved.
An explicit test-only build can install app/data solely beneath workspace local/.
"""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import importlib.util
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import struct
import subprocess
import tomllib
import uuid
import zipfile

ROOT = Path(__file__).resolve().parent.parent
ISCC = Path("C:/Program Files (x86)/Inno Setup 6/ISCC.exe")
APP_ID = "{9CE0F172-BBDD-483F-8A10-E258BBE04549}"
TEST_APP_ID = "{11B56199-8EA6-4DA8-98B6-EDB5DDABF737}"
DISPLAY_NAME, EXECUTABLE = "iPhone Air Mirror", "iPhoneAirMirror.exe"
spec = importlib.util.spec_from_file_location("portable_package", ROOT / "scripts/Package-Share.py")
portable = importlib.util.module_from_spec(spec)
spec.loader.exec_module(portable)
require, sha, reject_links = portable.require, portable.sha, portable.reject_links
MAX_FILES, MAX_MANIFEST_BYTES = 20000, 4 * 1024 * 1024
# The engine ISCC embeds when WizardStyle uses a custom style, as "dynamic" does.
SETUP_ENGINE = "SetupCustomStyle.e32"
# From scripts/Generate-Icon.py: one file per display scale, named by pixel width.
WIZARD_IMAGES = {"WizardLargeImages": ("large-164.png", "large-219.png", "large-273.png", "large-350.png"),
                 "WizardSmallImages": ("small-58.png", "small-77.png", "small-97.png", "small-124.png")}


def relative_name(value):
    require(isinstance(value, str) and value and len(value) <= 1024, "Invalid package path")
    path = PurePosixPath(value)
    require(not path.is_absolute() and path.as_posix() == value
            and all(part not in (".", "..") and not part.endswith((" ", ".")) for part in path.parts)
            and not any(c in value for c in '\\<>:"|?*{}') and not any(ord(c) < 32 for c in value),
            "Unsafe package path")
    return path


def read_json(path):
    with path.open("rb") as handle:
        data = handle.read(MAX_MANIFEST_BYTES + 1)
    require(len(data) <= MAX_MANIFEST_BYTES, f"Oversized manifest: {path.name}")
    value = json.loads(data.decode("utf-8-sig"))
    require(isinstance(value, dict), f"Expected an object in {path.name}")
    return value


def verify_setup_machine(path):
    """The installer script's native process records deliberately use Win32 ABI."""
    with path.open("rb") as stream:
        header = stream.read(64)
        require(len(header) == 64 and header[:2] == b"MZ", "Missing Setup PE header")
        offset = struct.unpack_from("<I", header, 0x3c)[0]
        require(64 <= offset <= path.stat().st_size - 6, "Invalid Setup PE offset")
        stream.seek(offset)
        require(stream.read(6) == b"PE\0\0\x4c\x01", "Setup engine must be i386 for the reviewed process ABI")


def verify_package(directory):
    """Treat the entire input as immutable and reject omitted/unhashed extras."""
    directory = Path(os.path.abspath(directory))
    reject_links(directory)
    require(directory.is_dir(), "Portable input must be an existing directory")
    files = portable.package_files(directory)
    require(1 < len(files) <= MAX_FILES, "Portable file count exceeds its budget")
    actual = {path.relative_to(directory).as_posix(): path for path in files}
    require(len({name.casefold() for name in actual}) == len(actual), "Case-colliding package paths")
    for name in actual:
        relative_name(name)
    manifest = directory / "SHA256SUMS.txt"
    require(manifest.is_file() and manifest.stat().st_size <= MAX_MANIFEST_BYTES, "Missing/oversized portable checksums")
    hashes = {}
    for line in manifest.read_text(encoding="utf-8").splitlines():
        match = re.fullmatch(r"([0-9a-fA-F]{64})  (.+)", line)
        require(match is not None, "Malformed portable checksum entry")
        digest, name = match.groups()
        relative_name(name)
        require(name not in hashes, "Duplicate portable checksum entry")
        hashes[name] = digest.lower()
    require(set(hashes) == set(actual) - {"SHA256SUMS.txt"}, "Portable checksum inventory is incomplete or contains extras")
    for name, digest in hashes.items():
        require(sha(actual[name]) == digest, f"Portable hash mismatch: {name}")
    required = {EXECUTABLE, "BUILD.json", "LICENSE.md", "NOTICE.md", "README.txt", "local/display-aspect.txt",
                "licenses/RUST-DEPENDENCIES.json", "licenses/THIRD_PARTY.md", "licenses/PlayFair-GPLv3.md",
                "licenses/FFmpeg/COPYING.LGPLv2.1"}
    require(required <= hashes.keys(), "Portable package lacks required files or licenses")
    record = read_json(directory / "BUILD.json")
    require(record.get("schemaVersion") == 3 and record.get("displayName") == DISPLAY_NAME
            and record.get("executable") == EXECUTABLE and record.get("target") == "x86_64-pc-windows-msvc",
            "Portable identity/target does not match this installer")
    require(record.get("profile") == "legacy" and set(record.get("features", [])) == portable.PROFILES["legacy"]["resolved"]
            and record.get("audioBackend") == "FFmpeg native AAC; no FDK", "Installer requires the legacy FFmpeg profile")
    require(record.get("channel") == "stable" and re.fullmatch(
        r"(?:0|[1-9][0-9]{0,3})\.(?:0|[1-9][0-9]{0,3})\.(?:0|[1-9][0-9]{0,3})", record.get("version", "")),
        "Expected a stable x.y.z version")
    require(record.get("sha256", "").lower() == hashes[EXECUTABLE], "Executable differs from BUILD.json")
    portable.verify_pe(directory / EXECUTABLE)
    verify_source(directory.parent, record)
    return directory, record, hashes


def verify_source(parent, record):
    """Require the complete source archive that BUILD.json names, unchanged."""
    source = record.get("source")
    require(isinstance(source, dict) and re.fullmatch(r"[0-9a-f]{40}", source.get("commit", ""))
            and type(source.get("files")) is int, "Missing source identity")
    name = relative_name(source.get("archive"))
    require(len(name.parts) == 1 and name.suffix == ".zip", "Invalid source archive name")
    path = parent / name.name
    reject_links(path)
    require(path.is_file() and sha(path) == source.get("sha256"), "Source archive is missing or differs from BUILD.json")
    with zipfile.ZipFile(path) as archive:
        entries = set(archive.namelist())
        root = name.stem + "/"
        require(len(entries) <= MAX_FILES and all(entry.startswith(root) for entry in entries), "Unexpected source archive layout")
        needed = {"REBUILD.txt", "Cargo.lock", "build.rs", "build-info/native-build.json", "vendor/playfair/LICENSE.md"}
        require({root + item for item in needed} <= entries
                and any(entry.startswith(root + "vendor/rust/") for entry in entries)
                and any(entry.startswith(root + "vendor/ffmpeg/") and entry.endswith(".tar.xz") for entry in entries),
                "Source archive is incomplete")
        files = json.loads(archive.read(root + "build-info/application-sources.json"))
        for item, digest in files.items():
            relative_name(item)
            content = archive.read(root + item)
            if item == ".cargo/config.toml":
                content = content.removesuffix(portable.VENDOR_REDIRECT)
            require(hashlib.sha256(content).hexdigest() == digest, f"Application source mismatch: {item}")
        cargo = tomllib.loads(archive.read(root + "Cargo.toml").decode("utf-8"))
        native = json.loads(archive.read(root + "build-info/native-build.json"))
    require(len(files) == source["files"] and portable.snapshot_hash(files) == source.get("treeSha256"),
            "Source tree identity mismatch")
    require(cargo["package"]["version"] == record["version"], "Cargo version differs from BUILD.json")
    require(native.get("target") == record["target"] and native.get("aac", {}).get("backend") == "ffmpeg-native-aac",
            "Native backend provenance mismatch")


def fresh_output(value, test_only):
    path = Path(os.path.abspath(value))
    reject_links(path)
    require(path.parent == ROOT / ("work" if test_only else "dist") and path.suffix.lower() == ".exe",
            "Production output must be directly under dist/; test-only output directly under work/")
    require(not path.exists() and not path.with_suffix(".installer.json").exists(), "Existing installer outputs are preserved")
    require(not test_only or "test-only" in path.name.lower(), "Test installer filename must include test-only")
    return path


def test_root(value):
    if value is None:
        return None
    path = Path(os.path.abspath(value))
    reject_links(path)
    require(path.parent == ROOT / "local" and not path.exists(), "Test install root must be a fresh direct child of workspace local/")
    require(not any(c in str(path) for c in '"{}\r\n'), "Unsupported test install path")
    return path


def write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8", newline="\n")


def stage_payload(directory, hashes, scratch, app_id):
    payload = scratch / "payload"
    for name, digest in hashes.items():
        # An installed copy keeps its data in LOCALAPPDATA, so it has no local folder.
        if not name.startswith("local/"):
            portable.copy(directory / name, payload / name)
            require(sha(payload / name) == digest, "Input changed during installer staging")
    write(payload / "installation-owner.txt", app_id + "\n")
    return payload


def stage_wizard_images(scratch):
    """Copy Setup's images beside the staged script, which names them relatively."""
    hashes = {}
    for name in (name for names in WIZARD_IMAGES.values() for name in names):
        image = scratch / "wizard" / name
        portable.copy(ROOT / "assets/installer" / name, image)
        with image.open("rb") as stream:
            header = stream.read(24)
        require(len(header) == 24 and header[:16] == b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR"
                and struct.unpack_from(">I", header, 16)[0] == int(re.search(r"\d+", name)[0]),
                f"Setup image is not a PNG of its named width: {name}")
        hashes[name] = sha(image)
    return hashes


def compiler_files(payload, scratch, record, isolated_root):
    require(not any(c in str(scratch) for c in '"{}\r\n'), "Unsupported compiler workspace path")
    app_id = TEST_APP_ID if isolated_root else APP_ID
    config = {"InstallerAppId": "{" + app_id, "AppVersion": record["version"],
              "NumericVersion": record["version"] + ".0", "IconFile": str(ROOT / "assets/app-icon.ico"),
              "PayloadDirectory": str(payload), "CompilerOutputDirectory": str(scratch / "output"),
              "CompilerOutputName": "installer-test-only" if isolated_root else "installer",
              "InstallDirectory": str(isolated_root / "app") if isolated_root else r"{localappdata}\Programs\iPhone Air Mirror",
              "OwnerMarkerSha256": sha(payload / "installation-owner.txt"),
              **{key: ",".join("wizard\\" + name for name in names) for key, names in WIZARD_IMAGES.items()}}
    if isolated_root:
        config["TestInstallDirectoryPascal"] = str(isolated_root / "app").replace("'", "''")
        config["TestDataDirectoryPascal"] = str(isolated_root / "data").replace("'", "''")
    write(scratch / "package-config.iss", "\n".join(f'#define {key} "{value}"' for key, value in config.items())
          + f"\n#define TestOnly {1 if isolated_root else 0}\n")
    files = sorted(portable.package_files(payload), key=lambda path: (path.name != EXECUTABLE, str(path)))
    executable = payload / EXECUTABLE
    entries = [f'Source: "{executable}"; DestName: "iPhoneAirMirror-preflight.exe"; Flags: dontcopy noencryption; Hash: "{sha(executable)}"']
    for path in files:
        relative = path.relative_to(payload)
        parent = str(relative.parent)
        destination = "{app}" if parent == "." else "{app}\\" + parent
        callback = "; AfterInstall: ProvisionWorker" if relative.as_posix() == EXECUTABLE else ""
        entries.append(f'Source: "{path}"; DestDir: "{destination}"; Flags: ignoreversion; Hash: "{sha(path)}"{callback}')
    write(scratch / "package-files.iss", "\n".join(entries) + "\n")
    portable.copy(ROOT / "scripts/installer/iPhoneAirMirror.iss", scratch / "installer.iss")
    return scratch / "installer.iss", scratch / "output" / (config["CompilerOutputName"] + ".exe")


def signature_status(path, scratch):
    probe = scratch / "signature.ps1"
    write(probe, "param([string]$ArtifactPath)\n$ErrorActionPreference = 'Stop'\n"
          "$signature = Get-AuthenticodeSignature -LiteralPath $ArtifactPath\n"
          "@{status=$signature.Status.ToString(); signed=($null -ne $signature.SignerCertificate)} | ConvertTo-Json -Compress\n")
    return json.loads(portable.run(["pwsh", "-NoProfile", "-NonInteractive", "-File", str(probe), "-ArtifactPath", str(path)]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--portable", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--iscc", type=Path, default=ISCC)
    parser.add_argument("--test-install-root", type=Path, help="Compile a separate workspace-only lifecycle-test installer")
    args = parser.parse_args()
    isolated = test_root(args.test_install_root)
    output = fresh_output(args.output, isolated is not None)
    directory, record, hashes = verify_package(args.portable)
    require(isolated is not None or record["source"]["dirty"] is False, "Installers for release require a clean commit")
    reject_links(args.iscc)
    require(args.iscc.is_file(), "Install the reviewed Inno Setup 6.7.3 compiler before compiling")
    setup_engine = args.iscc.parent / SETUP_ENGINE
    reject_links(setup_engine)
    verify_setup_machine(setup_engine)
    scratch = ROOT / "work" / ("installer-package-" + uuid.uuid4().hex[:12])
    reject_links(scratch)
    scratch.mkdir(parents=True, exist_ok=False)
    app_id = TEST_APP_ID if isolated else APP_ID
    payload = stage_payload(directory, hashes, scratch, app_id)
    image_hashes = stage_wizard_images(scratch)
    script, compiled = compiler_files(payload, scratch, record, isolated)
    result = subprocess.run([str(args.iscc), str(script)], stdin=subprocess.DEVNULL, capture_output=True,
                            text=True, encoding="utf-8", errors="replace", timeout=900,
                            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    write(scratch / "compiler.log", result.stdout + result.stderr)
    require(result.returncode == 0 and compiled.is_file(), f"Installer compilation failed; see {scratch / 'compiler.log'}")
    verify_setup_machine(compiled)
    _, after_record, after_hashes = verify_package(directory)
    require(after_record == record and after_hashes == hashes, "Portable input changed during compilation")
    signature = signature_status(compiled, scratch)
    require(signature["status"] == "NotSigned" and not signature["signed"], "Unexpected signing state; this pipeline must not sign installers")
    digest = sha(compiled)
    receipt = {"schemaVersion": 1, "displayName": DISPLAY_NAME, "version": record["version"],
               "channel": record["channel"], "testOnly": isolated is not None, "appId": app_id,
               "createdUtc": datetime.now(timezone.utc).isoformat(), "sha256": digest,
               "bytes": compiled.stat().st_size, "signature": signature,
               "portableExecutableSha256": hashes[EXECUTABLE], "portableManifestSha256": hashes["BUILD.json"],
               "source": record["source"], "compilerSha256": sha(args.iscc),
               "setupEngineSha256": sha(setup_engine), "setupPeMachine": "i386; installs AMD64 application on x64 OS only",
               "installerScriptSha256": sha(ROOT / "scripts/installer/iPhoneAirMirror.iss"),
               "wizardImagesSha256": image_hashes,
               "checks": ["exhaustive portable checksums", "complete matching source archive", "x64 FFmpeg legacy identity",
                          "same executable bytes", "Inno per-file compile hashes", "unchanged portable input", "actual Authenticode status"],
               "installationPolicy": "Per-user; optional launch; no network/security changes; user data is never removed",
               "workspaceEvidence": scratch.relative_to(ROOT).as_posix()}
    if isolated:
        receipt["testInstallRoot"] = str(isolated)
        receipt["testBoundary"] = "Separate AppId; no shortcuts or uninstall registry entry; workspace app/data roots only"
    output.parent.mkdir(parents=True, exist_ok=True)
    require(not output.exists(), "Installer output appeared while compiling")
    compiled.rename(output)
    with output.with_suffix(".installer.json").open("x", encoding="utf-8", newline="\n") as handle:
        handle.write(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps(receipt, indent=2))


if __name__ == "__main__":
    main()
