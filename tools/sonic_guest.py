from pathlib import Path
import concurrent.futures, subprocess, os

def compile_all(gen, build, cc):
    # Keep generated sources pristine, including for --runtime-only builds.
    build.mkdir(exist_ok=True,parents=True)
    overrides = {}
    def patch_unit(entry, header, edits):
        src = next(p for p in sorted(gen.glob("code_*.c")) if entry in p.read_bytes())
        patched = build / src.name
        overrides[src] = patched
        deps = [src, Path("runtime/src") / header, Path(__file__)]
        if header == "sonic_controls.h":
            deps.append(Path("runtime/src/sonic_stream.h"))
        if patched.exists() and patched.stat().st_mtime > max(p.stat().st_mtime for p in deps):
            return
        source = src.read_text()
        for before, after in [('#include "funcs.h"', f'#include "funcs.h"\n#include "{header}"'), *edits]:
            if source.count(before) != 1:
                raise ValueError(f"Unexpected Sonic code in {src} at {before}")
            source = source.replace(before, after)
        patched.write_text(source)

    patch_unit(b"void f_02466CCC(", "sonic_lua_jump.h", [
        ('ppc_dispatch(c); } /* 02466D1C:', 'sonic_lua_dispatch(c); } /* 02466D1C:'),
        ('f_04162ADC(c); /* 02466C8C:', 'sonic_lua_throw(c); /* 02466C8C:'),
    ])
    patch_unit(b"void f_031DADC4(", "sonic_parallel.h", [
        ('L_031DAE08: ;', 'L_031DAE08: ;\n    if (parallel_wait(c->r[31])) goto L_031DAE38;'),
        ('/* 031E50A0: 38600001 */', '/* 031E50A0: 38600001 */\n    parallel_approach(c->r[26], c->r[23]);'),
    ])

    # UpdateMovement_NewRoad: choose the step before the native lane lock,
    # camera direction and road safety checks. Leave stick movement untouched.
    patch_unit(b"void f_03204F30(", "sonic_controls.h", [
        # CheckRoadZipLaunch result, before the next VPAD poll.
        ("/* 0320555C: 7C741B78 */", "/* 0320555C: 7C741B78 */ sonic_road_gas(c->r[30], c->r[20]);"),
        ("L_03206250: ;", "L_03206250: ;\n    if (sonic_road_step(c)) goto L_032062E8;"),
    ])
    patch_unit(b"void f_032568DC(", "sonic_controls.h", [
        ("/* 032568E0: 90831B48 */", "/* 032568E0: 90831B48 */ if (c->r[4] != 0x44) sonic_road_cancel(c->r[3]);"),
    ])
    patch_unit(b"void f_0308C598(", "sonic_controls.h", [
        ("PPC_ENTER(0x0308C598u);", "PPC_ENTER(0x0308C598u); sonic_scanner_update(c);"),
    ])
    # The NavBar has a single graphic (HUD_VisionIcon) and its touch root.
    patch_unit(b"void f_03095118(", "sonic_controls.h", [
        (f"PPC_ENTER(0x{addr}u);", f"PPC_ENTER(0x{addr}u); return;")
        for addr in ("03095118", "03094C54")
    ])
    patch_unit(b"void f_02D50B0C(", "sonic_controls.h", [
        ("/* 02D4F978: 7CEC5A14 */", "/* 02D4F978: 7CEC5A14 */ sonic_prompt_text(ld32(c->r[1]+8), c->r[7]);"),
        ("PPC_ENTER(0x02D50B0Cu);", "PPC_ENTER(0x02D50B0Cu); sonic_tutorial(c->r[4], c->r[5]);"),
        ("L_02D4E7A0: ;", "L_02D4E7A0: ;\n    sonic_stream_batch(c);"),
    ])
    patch_unit(b"void f_03F9A120(", "sonic_controls.h", [
        ("/* 03FA16FC: 81230008 */", "/* 03FA16FC: 81230008 */ if (c->r[6]>6695 && c->r[6]<=10791) sonic_control_layout(c->r[9],c->r[6],c->r[25]);"),
        # Reserve space in the Scaleform action allocation only. Both reads
        # still consume exactly the original number of bytes.
        ("/* 03F9A154: 38C00000 */", "/* 03F9A154: 38C00000 */ c->r[5] = sonic_actions_capacity(c->r[5]);"),
        ("/* 03F9C550: 7FE5FB78 */", "/* 03F9C550: 7FE5FB78 */ c->r[5] = sonic_actions_capacity(c->r[5]);"),
        ("/* 03F9A16C: 4BEF0F55 */", "/* 03F9A16C: 4BEF0F55 */ sonic_logbook(c->r[30]);"),
        ("/* 03F9C570: 93FD000C */", "/* 03F9C570: 93FD000C */ sonic_logbook(c->r[29]);"),
    ])
    # Cry3DEngine CVar registration: caster distance 0.45 -> 0.54, cascade
    # range 3 -> 3.45. Leave the number, step and resolution of maps intact.
    patch_unit(b"void f_0250E2E0(", "sonic_controls.h", [
        ("/* 0250FAC0: C02C5AFC */", "/* 0250FAC0: C02C5AFC */ c->f[1].ps0 = 0.54f;"),
        ("/* 0250FBC4: C02C5B04 */", "/* 0250FBC4: C02C5B04 */ c->f[1].ps0 = 3.45f;"),
    ])

    def compile_guest(src):
        src = overrides.get(src, src)
        obj = build/(src.stem+".o")
        if obj.exists() and obj.stat().st_mtime > max(Path("runtime/src/sonic_poll.h").stat().st_mtime,src.stat().st_mtime,(gen/"funcs.h").stat().st_mtime):
            return
        flags = ["-Isdk/include","-I"+str(gen),"-O1","-DNDEBUG","-std=gnu11",
                 "-ffp-contract=off","-fno-strict-aliasing","-fwrapv","-w","-c"]
        if src.name.startswith("code_"):
            flags += ["-include","runtime/src/sonic_poll.h","-Iruntime/src"]
        subprocess.run([cc,*flags,src,"-o",obj],check=True)
        print(src,flush=True)
    with concurrent.futures.ThreadPoolExecutor(min(16,os.cpu_count() or 2)) as pool:
        list(pool.map(compile_guest,gen.glob("*.c")))

if __name__=="__main__":
    compile_all(Path("build/sonic-gen"),Path("build/sonic-opt"),next(Path().glob("data/toolchain/*/bin/x86_64-w64-mingw32-clang.exe")))

