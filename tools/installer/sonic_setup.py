"""Loadiine validation and installation for the local Sonic Windows build."""
import filecmp
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import uuid
import xml.etree.ElementTree as ET

TITLE_IDS = {"0005000010177800", "0005000010177900", "0005000010175900"}
UPDATE_REQUIRED = ("Before playing, merge the official Sonic Boom: Rise of Lyric Wii U update "
                   "(v1.1.0 or later) into the Loadiine folder. "
                   "meta/meta.xml must contain title_version 16 or higher.")
EXE = "bin/sonic.exe"


def validate(path, digest):
    if not path:
        raise ValueError("Choose the extracted Sonic Boom: Rise of Lyric folder.")
    root = Path(path).resolve()
    if root.name.lower() in ("main.rpx", "wiiulauncher.rpx") and root.is_file():
        root = root.parent
    if root.name.lower() == "code" and not (root / "code").is_dir():
        root = root.parent
    rpx = root / "code/main.rpx"
    if not rpx.is_file():
        rpx = root / "code/WiiULauncher.rpx"
    if not rpx.is_file():
        raise ValueError("Missing code/main.rpx or code/WiiULauncher.rpx. Choose your Sonic Boom: Rise of Lyric folder.")
    for name in ("content", "meta"):
        if not (root / name).is_dir() or not any((root / name).iterdir()):
            raise ValueError(f"Missing or empty {name} folder.")
    tid = validate_metadata(root)
    if hashlib.sha256(rpx.read_bytes()).hexdigest() != digest:
        raise ValueError("This main.rpx differs from the Sonic build. Use the matching dump for this executable.")
    return root, tid


def validate_metadata(root):
    ids = set()
    for name in ("meta/meta.xml", "code/app.xml"):
        xml = root / name
        if not xml.exists() and name == "code/app.xml":
            continue
        try:
            tree = ET.parse(xml)
        except (OSError, ET.ParseError) as error:
            raise ValueError(f"Cannot read {name}. " + UPDATE_REQUIRED) from error
        values = {(e.text or "").strip().upper().replace("-", "") for e in tree.iter()
                  if e.tag.split("}")[-1] == "title_id"}
        if name == "code/app.xml":
            # The merged update retains its update ID in app.xml.
            values = {"00050000" + v[8:] if v.startswith("0005000E") else v for v in values}
        if len(values) != 1 or not values <= TITLE_IDS:
            raise ValueError(f"Missing or unsupported Sonic Boom: Rise of Lyric title ID in {name}.")
        if name == "meta/meta.xml":
            versions = [(e.text or "").strip() for e in tree.iter()
                        if e.tag.split("}")[-1] == "title_version"]
            if (len(versions) != 1 or not versions[0].isascii() or
                    not versions[0].isdecimal() or int(versions[0]) < 16):
                raise ValueError(UPDATE_REQUIRED)
        ids.update(values)
    if len(ids) != 1:
        raise ValueError("The title IDs in code/app.xml and meta/meta.xml do not match.")
    return ids.pop()


def publish(dest, source=None, state=None):
    stage = dest.with_name(uuid.uuid4().hex + ".tmp")
    try:
        if source is not None:
            shutil.copyfile(source, stage)
        else:
            stage.write_text(json.dumps(state, indent=2), encoding="utf-8")
        stage.replace(dest)
    finally:
        stage.unlink(missing_ok=True)


def install(package, data, game, title_id, version):
    # Publish install.json last. Leave saves, settings and live shader caches alone.
    for source in package.rglob("*"):
        if not source.is_file() or source == package / "rpx.sha256":
            continue
        # A local rebuild can leave previous versioned runtimes in bin.
        # Publish only the selected game binary and leave older installs alone.
        if source.match("sonic*.exe") and source != package / EXE:
            continue
        dest = data / source.relative_to(package)
        dest.parent.mkdir(parents=True, exist_ok=True)
        if dest.exists() and (dest.samefile(source) or filecmp.cmp(dest, source, shallow=False)):
            continue
        if dest.exists() and dest.name.endswith(".recipes") and dest.stat().st_size >= source.stat().st_size:
            continue
        publish(dest, source=source)
    state = dict(version=version, exe=EXE, game_dir=str(game), title_id=title_id)
    publish(data / "install.json", state=state)
    return dict(state, exe=str(data / EXE))


def wizard(pkg, data, emit):
    pkg, data = Path(pkg), Path(data).resolve()
    package = pkg / "sdk/sonic"
    try:
        version = json.loads((pkg / "sdk/manifest.json").read_text(encoding="utf-8"))["version"]
        digest = (package / "rpx.sha256").read_text().strip()
        if not (package / EXE).is_file():
            raise ValueError("Missing Sonic runtime in sdk/sonic. Rebuild the local Windows package.")
    except (OSError, ValueError, KeyError) as error:
        emit(dict(event="fatal", message=str(error)))
        return 1
    installed = None
    problem = ""
    try:
        state = json.loads((data / "install.json").read_text(encoding="utf-8"))
        try:
            game, _ = validate(data / state["game_dir"], digest)
        except ValueError as error:
            problem = str(error)
            raise
        if state["exe"] == EXE and (data / EXE).is_file():
            installed = dict(state, exe=str(data / EXE), game_dir=str(game))
    except (OSError, ValueError, KeyError, TypeError, ET.ParseError):
        pass
    emit(dict(event="hello", version=version, platform="windows", portable=True,
              package=str(pkg), data_dir=str(data), installed=installed, game_error=problem,
              game_files=bool(installed), game_dir=installed["game_dir"] if installed else ""))
    for line in sys.stdin:
        req = json.loads(line)
        cmd = req.get("cmd")
        if cmd == "quit":
            break
        reply = dict(event="reply", cmd=cmd, id=req.get("id"), ok=True)
        try:
            path = req.get("path")
            if cmd == "install" and req.get("source") == "installed" and installed:
                path = installed["game_dir"]
            game, tid = validate(path, digest)
            if cmd == "probe":
                reply.update(kind="folder", path=str(game), title="Sonic Boom: Rise of Lyric", in_place=True)
            elif cmd == "install":
                emit(dict(event="plan", steps=[dict(id="runtime", title="Install Sonic Boom: Rise of Lyric Recompiled")]))
                installed = install(package, data, game, tid, version)
                reply.update(installed, data_dir=str(data))
            else:
                raise ValueError("Unsupported setup request.")
        except (OSError, ValueError, ET.ParseError) as error:
            reply.update(ok=False, problem="invalid", message=str(error))
        emit(reply)
    return 0


if __name__ == "__main__":
    # Recheck the live folder on direct launch and when leaving setup.
    try:
        validate_metadata(Path(sys.argv[1]))
    except ValueError as error:
        sys.exit(str(error))
