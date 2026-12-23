"""Silent installer-policy fixtures; these tests never execute an installer."""
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import shutil
import struct
import tempfile
import unittest
from unittest.mock import patch
import zipfile

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("installer_package", ROOT / "scripts/Package-Installer.py")
installer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(installer)


class InstallerPolicy(unittest.TestCase):
    def setUp(self):
        parent = ROOT / "local/installer-policy-tests"
        parent.mkdir(parents=True, exist_ok=True)
        self.temp = tempfile.TemporaryDirectory(dir=parent)
        self.root = Path(self.temp.name)
        self.scope = patch.object(installer, "ROOT", self.root)
        self.scope.start()
        self.input = self.root / "dist/portable"
        self.record = self.fixture()

    def tearDown(self):
        self.scope.stop()
        self.temp.cleanup()

    def fixture(self):
        files = {name: name for name in ("LICENSE.md", "NOTICE.md", "README.txt", "local/display-aspect.txt",
                                         "licenses/RUST-DEPENDENCIES.json", "licenses/THIRD_PARTY.md",
                                         "licenses/PlayFair-GPLv3.md", "licenses/FFmpeg/COPYING.LGPLv2.1")}
        for name, value in files.items():
            installer.write(self.input / name, value)
        header = bytearray(70)
        header[:2] = b"MZ"
        struct.pack_into("<I", header, 0x3c, 64)
        header[64:] = b"PE\0\0\x64\x86"
        (self.input / installer.EXECUTABLE).write_bytes(header)
        record = {"schemaVersion": 3, "displayName": installer.DISPLAY_NAME, "executable": installer.EXECUTABLE,
                  "target": "x86_64-pc-windows-msvc", "profile": "legacy", "version": "1.0.0", "channel": "stable",
                  "features": sorted(installer.portable.PROFILES["legacy"]["resolved"]),
                  "audioBackend": "FFmpeg native AAC; no FDK",
                  "sha256": installer.sha(self.input / installer.EXECUTABLE), "source": self.source_archive()}
        installer.write(self.input / "BUILD.json", json.dumps(record))
        self.checksums()
        return record

    def source_archive(self, **changes):
        """A complete source archive; changes replace (or with None drop) entries after hashing."""
        redirect = installer.portable.VENDOR_REDIRECT
        app = {"Cargo.toml": b'[package]\nname="test-only"\nversion="1.0.0"\n', "Cargo.lock": b"lock", "build.rs": b"build",
               "src/main.rs": b"main", ".cargo/config.toml": b"flags\n", "vendor/playfair/LICENSE.md": b"GPL fixture"}
        hashes = {name: hashlib.sha256(value).hexdigest() for name, value in app.items()}
        entries = dict(app, **{".cargo/config.toml": b"flags\n" + redirect, "REBUILD.txt": b"recipe",
                               "vendor/rust/crate/src/lib.rs": b"crate", "vendor/ffmpeg/ffmpeg.tar.xz": b"archive",
                               "build-info/application-sources.json": json.dumps(hashes).encode(),
                               "build-info/native-build.json": json.dumps(
                                   {"target": "x86_64-pc-windows-msvc", "aac": {"backend": "ffmpeg-native-aac"}}).encode()})
        entries.update(changes)
        path = self.input.parent / "example-source.zip"
        with zipfile.ZipFile(path, "w") as archive:
            for name, value in entries.items():
                if value is not None:
                    archive.writestr("example-source/" + name, value)
        return {"archive": path.name, "sha256": installer.sha(path), "commit": "1" * 40, "dirty": False,
                "treeSha256": installer.portable.snapshot_hash(hashes), "files": len(hashes)}

    def checksums(self):
        entries = sorted(path for path in self.input.rglob("*") if path.is_file() and path.name != "SHA256SUMS.txt")
        installer.write(self.input / "SHA256SUMS.txt", "".join(
            f"{installer.sha(path)}  {path.relative_to(self.input).as_posix()}\n" for path in entries))

    def test_valid_contract_fixture_is_accepted_without_execution(self):
        _, record, hashes = installer.verify_package(self.input)
        self.assertEqual(record, self.record)
        self.assertEqual(hashes[installer.EXECUTABLE], self.record["sha256"])

    def test_changed_bytes_unhashed_extras_and_private_state_are_rejected(self):
        (self.input / "README.txt").write_text("changed", encoding="utf-8")
        with self.assertRaisesRegex(RuntimeError, "hash mismatch"):
            installer.verify_package(self.input)
        self.checksums()
        extra = self.input / "extra.txt"
        extra.write_text("unhashed", encoding="utf-8")
        with self.assertRaisesRegex(RuntimeError, "inventory"):
            installer.verify_package(self.input)
        extra.unlink()
        installer.write(self.input / "local/identity.dpapi", "private")
        self.checksums()
        with self.assertRaisesRegex(RuntimeError, "Private|user data"):
            installer.verify_package(self.input)

    def test_wrong_profile_channel_version_and_name_are_rejected(self):
        for field, value in [("profile", "hap"), ("channel", "beta"), ("version", "1.0.0-beta.1"),
                             ("version", "1.0.1"), ("displayName", "Old name"), ("source", None)]:
            record = dict(self.record, **{field: value})
            installer.write(self.input / "BUILD.json", json.dumps(record))
            self.checksums()
            with self.assertRaises(RuntimeError, msg=field):
                installer.verify_package(self.input)

    def test_missing_changed_or_incomplete_source_archive_is_rejected(self):
        archive = self.input.parent / "example-source.zip"
        original = archive.read_bytes()
        archive.write_bytes(original + b"changed")
        with self.assertRaisesRegex(RuntimeError, "missing or differs"):
            installer.verify_package(self.input)
        archive.unlink()
        with self.assertRaisesRegex(RuntimeError, "missing or differs"):
            installer.verify_package(self.input)
        for change in [{"src/main.rs": b"modified after build"}, {".cargo/config.toml": b"other flags\n"},
                       {"vendor/ffmpeg/ffmpeg.tar.xz": None}, {"REBUILD.txt": None}]:
            installer.write(self.input / "BUILD.json", json.dumps(dict(self.record, source=self.source_archive(**change))))
            self.checksums()
            with self.assertRaisesRegex(RuntimeError, "mismatch|incomplete", msg=str(change)):
                installer.verify_package(self.input)

    def test_paths_reject_traversal_inno_expansion_and_windows_aliases(self):
        for name in ["../private", "/absolute", "C:/private", "source/../private", "source\\private",
                     "file.", "file ", "source/{#macro}.txt", "source/with\nnewline"]:
            with self.assertRaises(RuntimeError, msg=name):
                installer.relative_name(name)

    def test_outputs_and_test_roots_are_new_and_separate(self):
        production = self.root / "dist/setup.exe"
        self.assertEqual(installer.fresh_output(production, False), production)
        installer.write(production, "preserved")
        with self.assertRaisesRegex(RuntimeError, "preserved"):
            installer.fresh_output(production, False)
        with self.assertRaises(RuntimeError):
            installer.fresh_output(self.root / "dist/test-only.exe", True)
        with self.assertRaises(RuntimeError):
            installer.test_root(self.root / "work/install-test")
        target = self.root / "local/install-test"
        self.assertEqual(installer.test_root(target), target)
        target.mkdir(parents=True)
        with self.assertRaises(RuntimeError):
            installer.test_root(target)
        self.assertNotEqual(installer.APP_ID, installer.TEST_APP_ID)

    def test_setup_engine_architecture_must_match_native_process_record_layout(self):
        path = self.root / "engine.exe"
        header = bytearray(70)
        header[:2] = b"MZ"
        struct.pack_into("<I", header, 0x3c, 64)
        header[64:] = b"PE\0\0\x4c\x01"
        path.write_bytes(header)
        installer.verify_setup_machine(path)
        header[68:] = b"\x64\x86"
        path.write_bytes(header)
        with self.assertRaisesRegex(RuntimeError, "i386"):
            installer.verify_setup_machine(path)

    def test_template_launches_only_on_request_and_never_removes_user_data(self):
        source = (ROOT / "scripts/installer/iPhoneAirMirror.iss").read_text(encoding="utf-8")
        for section in ("[UninstallRun]", "[UninstallDelete]", "[Registry]"):
            self.assertNotIn("\n" + section + "\n", source)
        for setting in ("PrivilegesRequired=lowest", "MinVersion=10.0.15063", "AppMutex=iPhoneAirMirror.App",
                        "CreateUninstallRegKey=no", "nowait postinstall skipifsilent; Check: WorkerIsReady",
                        "SetErrorMode($8003)", "TestInstallDirectoryPascal", "SafeAncestors", "DLLGetLastError",
                        "ExtractTemporaryFile('iPhoneAirMirror-preflight.exe')", "GetCustomSetupExitCode", "Result := 20"):
            self.assertIn(setting, source)
        removed = source.split("[InstallDelete]")[1].split("[Files]")[0]
        self.assertEqual(removed.count("filesandordirs"), 1)
        self.assertIn('Type: filesandordirs; Name: "{app}\\source"', removed)
        for unwanted in ("{localappdata}", "--data-dir", "vc_redist", "RaiseException("):
            self.assertNotIn(unwanted, source)

    def artwork(self):
        shutil.copytree(ROOT / "assets/installer", self.root / "assets/installer")
        return self.root / "work/scratch"

    def test_setup_images_are_staged_and_checked(self):
        scratch = self.artwork()
        hashes = installer.stage_wizard_images(scratch)
        names = [name for group in installer.WIZARD_IMAGES.values() for name in group]
        self.assertEqual(sorted(hashes), sorted(path.name for path in (ROOT / "assets/installer").iterdir()))
        for name in names:
            self.assertEqual(hashes[name], installer.sha(ROOT / "assets/installer" / name))
            self.assertEqual(hashes[name], installer.sha(scratch / "wizard" / name))
        first, second = (self.root / "assets/installer" / name for name in names[:2])
        first.write_bytes(second.read_bytes())
        with self.assertRaisesRegex(RuntimeError, "named width"):
            installer.stage_wizard_images(scratch)
        first.write_bytes(b"not an image")
        with self.assertRaisesRegex(RuntimeError, "named width"):
            installer.stage_wizard_images(scratch)
        first.unlink()
        with self.assertRaisesRegex(RuntimeError, "Missing input"):
            installer.stage_wizard_images(scratch)

    def test_compiler_configuration_defines_everything_the_template_uses(self):
        scratch = self.artwork()
        installer.write(self.root / "scripts/installer/iPhoneAirMirror.iss",
                        (ROOT / "scripts/installer/iPhoneAirMirror.iss").read_text(encoding="utf-8"))
        payload = scratch / "payload"
        installer.write(payload / installer.EXECUTABLE, "fixture")
        installer.write(payload / "installation-owner.txt", "fixture")
        installer.stage_wizard_images(scratch)
        for isolated in (None, self.root / "local/install-test"):
            script, _ = installer.compiler_files(payload, scratch, self.record, isolated)
            config = dict(re.findall(r'^#define (\w+) "?(.*?)"?$',
                                     (scratch / "package-config.iss").read_text(encoding="utf-8"), re.MULTILINE))
            used = set(re.findall(r"\{#(\w+)\}", script.read_text(encoding="utf-8")))
            self.assertLessEqual({name for name in used if isolated or not name.startswith("Test")}, config.keys())
            for key in installer.WIZARD_IMAGES:
                for name in config[key].split(","):
                    self.assertTrue((scratch / name).is_file(), name)

    def test_setup_follows_windows_appearance_without_stock_artwork(self):
        source = (ROOT / "scripts/installer/iPhoneAirMirror.iss").read_text(encoding="utf-8")
        setup = dict(re.findall(r"^(\w+)=(.*)$", source.split("[Setup]")[1].split("[Messages]")[0], re.MULTILINE))
        self.assertTrue(setup["WizardStyle"].startswith("modern dynamic"))
        self.assertEqual(installer.SETUP_ENGINE, "SetupCustomStyle.e32")  # What that style makes ISCC embed.
        # A missing dark directive would bring Inno's own artwork back in dark mode.
        for key in ("WizardImageFile", "WizardImageBackColor", "WizardSmallImageFile", "WizardSmallImageBackColor"):
            self.assertEqual(setup[key], setup[key + "DynamicDark"])
        self.assertEqual(setup["MinVersion"], "10.0.15063")  # Windows 10 version 1703
        self.assertIn("\nWinVersionTooLowError=iPhone Air Mirror needs Windows 10 version 1703 or later.\n", source)

    def test_setup_errors_keep_each_cause_and_a_next_step(self):
        code = (ROOT / "scripts/installer/iPhoneAirMirror.iss").read_text(encoding="utf-8").split("[Code]")[1]
        for cause in ("The audio decoder could not start: ", "The audio decoder took too long to set up.",
                      "The audio decoder could not be checked.", "The audio decoder could not be set up (error 0x%.8x).",
                      "The audio decoder could not be set up: ", "is a link or cannot be opened:",
                      "Setup cannot read this folder:", "but is not marked as an iPhone Air Mirror installation:",
                      "This folder belongs to a different installation:",
                      "Setup could not check whether this folder belongs to iPhone Air Mirror:",
                      "Run Setup again. On Windows N, install the Media Feature Pack first."):
            self.assertIn(cause, code)
        self.assertEqual(code.count("FolderProblem("), 6)  # The function and its five causes.
        self.assertEqual(code.count("then run Setup again.')"), 5)

    @unittest.skipUnless(importlib.util.find_spec("PIL"), "Pillow is only needed to regenerate artwork")
    def test_setup_images_match_the_icon_drawing(self):
        from PIL import Image
        module = importlib.util.spec_from_file_location("icon_generator", ROOT / "scripts/Generate-Icon.py")
        generator = importlib.util.module_from_spec(module)
        module.loader.exec_module(generator)
        generated = generator.wizard_images()
        self.assertEqual(list(generated), [name for group in installer.WIZARD_IMAGES.values() for name in group])
        for name, image in generated.items():
            with Image.open(ROOT / "assets/installer" / name) as committed:
                self.assertEqual((committed.mode, committed.size), (image.mode, image.size), name)
                self.assertEqual(committed.tobytes(), image.tobytes(), name)


if __name__ == "__main__":
    unittest.main()
