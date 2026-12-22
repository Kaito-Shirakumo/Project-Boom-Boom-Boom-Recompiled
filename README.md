# Sonic Boom: Rise of Lyric Recompiled

Experimental Windows build for title 0005000010177800. Run
`Sonic Boom Rise of Lyric Recompiled.exe` with your extracted Loadiine folder
(`code/main.rpx` or `code/WiiULauncher.rpx`, `content`, `meta`).
Use `--setup` to change folders. F1 opens settings. The display is locked to GamePad Only. Automatic GPU selection prefers a usable discrete GPU.
The launcher writes `latest.log` beside the executable.
The startup progress bar covers locally cached shaders and Vulkan pipelines.
New draw combinations compile when first used and can be cached for later runs.
Language selection uses the installed Sonic_Crytek localization streams.

Build with `python tools/build_sonic.py` using the local SDK and toolchain.
Set `SONIC_GAME_DIR` to select a dump outside this folder.
Keep locally generated game code and dumps private.

## Credits & Upstream Sources
* **Base Project:** [**ZeldaWWHDRecomp**](https://github.com "ZeldaWWHDRecomp GitHub") — All core Wii U HLE services, GX2-to-Vulkan translation, audio mixing, frame interpolation, and launcher/ImGui architecture originate from the Wind Waker HD Recompilation project.
* **AI Assistance:** Adapted, debugged, and polished with **ChatGPT Codex**.

## Legal Notice
This repository and release archive contain **no copyrighted Nintendo game files, ROMs, or keys**. You must supply your own legally dumped copy of *Sonic Boom: Rise of Lyric*.

