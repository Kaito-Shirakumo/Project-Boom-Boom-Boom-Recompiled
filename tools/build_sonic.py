"""Build the SONIC game and the original setup GUI using the Windows release SDK."""
import concurrent.futures
import json
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys

os.chdir(Path(__file__).resolve().parents[1])
title = "Sonic Boom: Rise of Lyric Recompiled"
exe = title.replace(":","") + ".exe"
# Use distinct Windows application names for the GUI and Vulkan process.
from installer import sonic_setup
game_exe = Path(sonic_setup.EXE).name
out = Path("sdk/sonic")
bin_dir = out / "bin"
build = Path("build/sonic")
gen = Path("build/sonic-gen")
sdk = json.loads(Path("sdk/manifest.json").read_text())
game = Path(os.environ["SONIC_GAME_DIR"]) if os.getenv("SONIC_GAME_DIR") else next(
    (p for p in Path(".").glob("Sonic*") if (p/"meta/meta.xml").is_file()), None)
if not game:
    sys.exit("Set SONIC_GAME_DIR to the extracted Loadiine folder.")
from recomp.builds import all_builds
digest = next(b.sha256 for b in all_builds() if b.name == "SONIC")
game, tid = sonic_setup.validate(game, digest)
rpx = game/"code/main.rpx"
if not rpx.is_file():
    rpx = game/"code/WiiULauncher.rpx"
toolchain = Path("data/toolchain") / (sdk["toolchain"]+"-ucrt-x86_64") / "bin"
os.environ["PATH"] = str(toolchain.resolve()) + os.pathsep + os.environ["PATH"]
cc = "x86_64-w64-mingw32-clang"
cxx = cc + "++"
headers = Path(os.environ.get("SDL3_INCLUDE", "sdk/include"))
vk_headers = Path(os.environ.get("VULKAN_INCLUDE", Path(os.environ.get("VULKAN_SDK","sdk")) / "Include"))
if not (vk_headers / "vulkan/vulkan.h").is_file():
    sys.exit("Set VULKAN_INCLUDE to the directory containing vulkan/vulkan.h")
if not (headers / "SDL3/SDL.h").exists():
    sys.exit("Set SDL3_INCLUDE to the directory containing SDL3/SDL.h")
for directory in (bin_dir, build, gen):
    directory.mkdir(parents=True,exist_ok=True)

def run(*cmd):
    sp.run(cmd,check=True)

def resource(kind):
    text = Path("cmake/windows/app.rc.in").read_text()
    text = text.replace("Wind Waker HD Recomp",title).replace(
        "Native PC port; contains no game files or game code.", "SONIC local build.")
    text = text.replace('"CompanyName", "ZeldaWWHDRecomp"', '"CompanyName", "' + title + '"')
    text = text.replace("SONIC local build. https://github.com/ZeldaWWHDRecomp/ZeldaWWHDRecomp", title)
    fields = dict(ORIGINAL=exe if kind == "gui" else game_exe, INTERNAL=title, DESCRIPTION=title,
                  VERSION_STRING=sdk["version"], VERSION_COMMAS="0,6,2,0",
                  MANIFEST_LINE=f'1 24 "cmake/windows/{kind}.manifest"')
    for key, value in fields.items():
        text = text.replace("@WWHD_RC_"+key+"@",value)
    rc = build / (kind+".rc")
    rc.write_text(text)
    obj = rc.with_suffix(".res")
    run("x86_64-w64-mingw32-windres","-I.",rc,"-O","coff","-o",obj)
    return obj.as_posix()

from sonic_guest import compile_all
if "--runtime-only" not in sys.argv:
    run(sys.executable,"tools/recomp/recomp.py",rpx,gen,"--preserve-registers")
guest_dir = Path("build/sonic" if "--debug-guest" in sys.argv else "build/sonic-opt")
compile_all(gen,guest_dir,cc)

for name in ("object","piece"):
    run("cmake","-DDIR="+str(Path(f"runtime/assets/game_{name}s").resolve()),
        "-DOUT="+str((gen/f"game_{name}_recipes.inc").resolve()),"-P",
        f"cmake/EmbedGame{name.title()}Recipes.cmake")

imgui = "runtime/third_party/imgui"
flags = ["-std=c++20","-DNDEBUG","-DSONIC_BOOM","-DIMGUI_DISABLE_OBSOLETE_FUNCTIONS","-DIMGUI_DISABLE_DEMO_WINDOWS","-O1","-w","-I"+str(headers),"-I"+imgui,"-I"+imgui+"/backends"]
replacements = ["hle/system_stubs","gfx/display_modes","main","threads","background_shaders","game_languages","hle/coreinit_misc","hle/fs","hle/ax","mods/one_screen","gfx/vulkan/present","gfx/vulkan/backend","gfx/vulkan/shaders","gfx/vulkan/pipeline_worker","gfx/vulkan/surfaces","gfx/vulkan/buffer_cache","hle/coreinit_mem","gfx/vulkan/overlay_sdl","overlay/overlay","report_header"]
replacements.append("platform/input_sdl")
runtime = replacements + ["platform/sonic_title","hle/sonic","hle/proc_ui"]
gui = ["tools/installer/gui/setup_gui.cpp","tools/installer/gui/console_setup_win.cpp",
       imgui+"/backends/imgui_impl_sdl3.cpp",imgui+"/backends/imgui_impl_sdlrenderer3.cpp",
       "cmake/windows/utf8_startup.cpp"]

def compile_host(src):
    obj = build / (Path(src).stem+".o")
    deps = [Path(src)]
    if "sonic_options.h" in Path(src).read_text(encoding="utf8"):
        deps.append(Path("runtime/src/sonic_options.h"))
    if src.endswith("/vulkan/surfaces.cpp"):
        deps.append(Path("runtime/src/sonic_prompts.h"))
    if src.endswith("/hle/sonic.cpp"):
        deps.append(Path("runtime/src/hle/sonic_ui.h"))
    if obj.exists() and obj.stat().st_mtime > max(p.stat().st_mtime for p in deps):
        return obj.as_posix()
    extra = []
    if "/vulkan/" in src or src.endswith(("/gx2/gx2_core.cpp","/overlay/overlay.cpp")):
        extra = ["-O2","-I"+str(vk_headers),"-DVK_NO_PROTOTYPES","-DENABLE_VULKAN=1",
                 '-DWWHD_PIPELINE_RUNTIME_ID="db90d8a2cbe4effd836ecb5af7e04b209f3d6a98c1b83e25eb0e193e6a3f7b82"',
                 "-DWWHD_VK_SMOOTH=1","-DWWHD_HDR_OUTPUT=1","-include","runtime/third_party/cemu/cemu_shim.h",
                 "-Iruntime/third_party/cemu","-Iruntime/third_party/cemu/Cafe",
                 "-Iruntime/third_party/fmt/include","-Iruntime/third_party/xxhash","-Iruntime/third_party/stb"]
    run(cxx,*flags,*extra,"-DWWHD_SDL_HOST=1","-DWWHD_HAS_VULKAN=1","-Iruntime/src",
        "-Isdk/include","-Iruntime/include","-Ibuild/sonic-gen","-c",src,"-o",obj)
    return obj.as_posix()

with concurrent.futures.ThreadPoolExecutor(8) as pool:
    objects = list(pool.map(compile_host,["runtime/src/"+n+".cpp" for n in runtime]+gui))
run(cxx,"-static","-mwindows",*objects[len(runtime):],resource("gui"),
    "sdk/lib/libimgui.a","sdk/lib/libSDL3.dll.a","-o",exe)
shutil.copy2("sdk/runtime/SDL3.dll","SDL3.dll")
link = [a.replace("{sdk}","sdk") for a in sdk["link"]]
for name,obj in zip(replacements,objects):
    link[link.index("sdk/obj/runtime_src_"+name.replace("/","_")+".cpp.obj")] = obj
link[link.index("sdk/obj/generated_wwhd.rc.res")] = resource("console")
# Old SDK features still reference WWHD-only functions. Never execute one
# at an unrelated SONIC address. Fail explicitly if a legacy hook is reached.
refs = sp.check_output(["llvm-nm","-u",*[x for x in link if x.endswith(".obj")]],text=True)
guards = build/"legacy.c"
symbols = sorted(set(re.findall(r"\bU (f_([0-9A-F]{8})(?:_orig)?)\b",refs)))
guards.write_text('#include "ppc.h"\n' + "".join(
    f"void {name}(Cpu*c){{ppc_unimplemented(c,0x{addr},0);}}\n" for name,addr in symbols))
run(cc,"-Isdk/include","-c",guards,"-o",build/"legacy.o")
# SDK objects include the upstream editor, randomizer and gameplay mods.
# Link these as a library so only dependencies of the Sonic host are pulled in.
optional = [a for a in link if a.endswith(".cpp.obj") and
            a.startswith(("sdk/obj/runtime_src_mods_", "sdk/obj/runtime_src_editor_",
                          "sdk/obj/runtime_src_overlay_editor_", "sdk/obj/runtime_src_overlay_randomizer_"))]
if optional:
    archive = build / "sdk_support.a"
    archive.unlink(missing_ok=True)
    run("llvm-ar","rcs",archive,*optional)
    link = [a for a in link if a not in optional] + [archive.as_posix()]
guest = [(guest_dir/(f.stem+".o")).as_posix() for f in sorted(gen.glob("*.c"))]
link[link.index("{gamecode}")] = " ".join(guest+objects[len(replacements):len(runtime)]+[(build/"legacy.o").as_posix()])
link[link.index("{out}")] = '"'+(bin_dir/game_exe).as_posix()+'"'
for name in ["imp_vpad_VPADRead","imp_gx2_GX2SetSwapInterval","SDL_CreateWindow","SDL_SetWindowTitle"]:
    link.append("-Wl,--wrap="+name)
rsp = build/"link.rsp"
link.extend(["-lmfplat","-lmfuuid","-lole32"])
rsp.write_text(" ".join(link))
run(cxx,"@"+str(rsp))
for f in sdk["runtime_files"]:
    shutil.copy2(Path("sdk/runtime")/f,bin_dir/f)
shutil.copy2("portable.txt",bin_dir/"portable.txt")
shutil.copytree("runtime/assets/sci",out/"runtime/assets/sci",dirs_exist_ok=True)
run(bin_dir/game_exe,"--build-identity")
digest = re.search(r'g_guest_build_rpx_sha256\[\] = "([0-9a-f]{64})"', (gen/"table.c").read_text()).group(1)
game, tid = sonic_setup.validate(game, digest)
(out/"rpx.sha256").write_text(digest)
sonic_setup.install(out, Path("data-sonic"), game, tid, sdk["version"])
