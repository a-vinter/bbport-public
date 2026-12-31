# bbport

Historical fork based on bbport 0.7, with my own cherry-picks and a focus on NVIDIA GPUs. The upstream project has since evolved; this repository is a snapshot of that period, not the current upstream version.

In my testing, the fork was very playable on an RTX 3060 and Ryzen 7 5700X, reaching **120+ FPS in the Hunter's Dream**. I also ported an early co-op implementation during development; that experiment is not included in this public source snapshot.

This repository is archived.

Upstream: [deadinside28/bloodborne_pc](https://github.com/deadinside28/bloodborne_pc). No game files are included.

## Credits and licenses


bbport is licensed under the **GNU GPL v2 or later** ([LICENSE](LICENSE)) — it contains code
from shadPS4 (GPL-2.0-or-later). Third-party components keep their licenses:
[shadPS4](https://github.com/shadps4-emu/shadPS4) video core and shader recompiler (GPL-2.0+),
[sirit](https://github.com/shadps4-emu/sirit), [half](https://half.sourceforge.net/),
[FSR-Vulkan](https://github.com/FireBurn/FSR-Vulkan) by FireBurn (MIT; FSR 3.1 on Vulkan and the
FSR 4 v07 provider), AMD FidelityFX SDK (MIT), [LibAtrac9](https://github.com/Thealexbarney/LibAtrac9)
(MIT), [Dear ImGui](https://github.com/ocornut/imgui) (MIT), DejaVu fonts,
[dxil-spirv](https://github.com/HansKristian-Work/dxil-spirv) (MIT, used to build the
FSR 4.1.1 assets). Game patches by Kyo, Lance McDonald, auser1337, illusion, emoose and other
community members (`patches/Bloodborne.xml`). AMD's FSR 4 DLLs and model data are not
distributed here.

## Contributing

This repository is archived. Feel free to fork it, make improvements and continue maintenance independently.
