# Milestone 1 - PS3 audit

## Upstream version audited

The upstream repository was cloned at commit
`c5feb1e45e8a57424584cf29553b0d9cbbc7e735` (`main`, 2026-12-22).

## What must be ported

- `src/platform/platform_sdl3.cpp`: SDL3 windowing, events, pad input,
  audio, mouse, timing and system helpers.
- `src/rhi/vulkan/rhi_vulkan.cpp` plus Vulkan headers/Volk/VMA:
  Linux Vulkan graphics backend. PS3 requires a PSL1GHT/RSX implementation.
- `src/render/`: Vulkan/D3D11/Metal-specific shader, presenter and render
  paths. PS3 needs Cg shaders and RSX draw/texture paths.
- `third_party/PS2Recomp/ps2xRuntime`: PS2 EE R5900, GS, VIF1, VU1,
  IOP/SPU2 and memory emulation/runtime support.
- `CMakeLists.txt`: host toolchain rules, x86/ARM CPU assumptions,
  ThinLTO, LLD, AVX/SSE options and generated-game target setup.
- Host build scripts: recompile, dependency fetch and generated-code build
  currently expect Linux, macOS or Windows; none target PPU/RSX.

## Primary blockers

1. **No generated code in the upstream repository.** Recompilation depends on
   the caller's USA 1.03 `SLUS_209.46` disc image.
2. **Endianness.** The PS2 runtime uses guest memory layouts and PS2 addresses.
   The PPU is big-endian and RSX is also byte-order sensitive.
3. **Clang host assumptions.** The upstream project requires Clang 19+,
   `ld.lld`, C++20, host CPU optimization and generated EE output.
4. **Vulkan/SDL dependency surface.** SDL3, Dear ImGui, Vulkan/Volk/VMA,
   Metal/D3D11 and x86/ARM-specific timing and memory code are not PS3 APIs.
5. **Memory budget.** Only about 256 MB main RAM is safely usable for the
   PPU plus game/runtime; RSX and texture memory also need tight budgeting.
6. **Guest calling convention and JIT-like code.** `PS2_GUEST_CC`,
   `preserve_none`, 128-byte SIMD, PS2 VU microcode and GS emulation require
   PPU-specific adaptation or removal.
7. **Toolchain unavailable locally.** This environment has no PS3DEV/PSL1GHT
   compiler installed. CI must provide it.

## Explicitly excluded

- No import or fetch of a disc image
- No packaging or distribution of recompiled game code
- No bundling of `.iso`, `.elf`, generated C++, textures or sounds
- No game executable in any release artifact
