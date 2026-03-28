# cuVSLAM Optimization — Decision Log

Tracks key decisions made during the Jetson Orin Nano optimization work.

---

## 001 — Build natively on Jetson, not in Docker container
**Date:** 2026-03-27
**Decision:** Build and test cuVSLAM directly on the Jetson Orin Nano, not inside the provided Docker containers.
**Reason:**
- The Dockerfiles (`docker/Dockerfile.realsense-cu12`) use an x86 base image (`nvidia/cuda:12.6.0-devel-ubuntu22.04`), not suited for aarch64 Jetson. On Jetson aarch64, `run_docker.sh` already needs workarounds like mounting host CUDA because container headers are incomplete — this signals the container path isn't first-class on this platform.
- Optimization work requires direct, low-level access to `tegrastats`, `nvml`, GPU memory profiling, and real thermal behavior. A container layer would obscure power draw readings, thermal throttling events, and true memory usage — all critical metrics for our baseline and phase comparisons.

---

## 002 — Use CMAKE_CUDA_ARCHITECTURES instead of hardcoded -arch flag
**Date:** 2026-03-27
**Decision:** Replace the hardcoded `-arch=all` in `libs/cuda_modules/cuda_kernels/CMakeLists.txt` with CMake's native `CMAKE_CUDA_ARCHITECTURES` variable, passed through the build script via `--cuda_arch=`.
**Reason:**
- `-arch=all` was hardcoded because the original authors noted `CMAKE_CUDA_ARCHITECTURES` had "unusable default values." We resolved this by setting a proper default (`all`) in the top-level `CMakeLists.txt` and enabling the `CUDA_ARCHITECTURES` target property. This is the idiomatic CMake approach and avoids raw nvcc flags that bypass CMake's architecture management.
- Hardcoding `sm_87` would break builds on other platforms. Since the goal is to contribute these changes back upstream, the architecture must be configurable. Any user can now pass `--cuda_arch=87` from the build script or `-DCMAKE_CUDA_ARCHITECTURES=87` directly to cmake without touching any CMake files.
**Usage:** `./build_release.sh --cuda_arch=87` for Orin Nano, or omit for default (`all`).

---

## 003 — Work on feature branches, not main
**Date:** 2026-03-27
**Decision:** All optimization changes go on feature branches (first: `feature/arm-build-optimization`).
**Reason:**
- Intent is to contribute back upstream if results are positive. Clean branch history with isolated feature branches makes PRs reviewable and allows each optimization phase to be evaluated independently.
- If a phase fails its acceptance criteria, the branch can be abandoned without polluting main. This matches the gated phase approach in the quantization plan — each phase must pass before proceeding.

---

## 004 — Capture FP32 baseline before any CUDA kernel changes
**Date:** 2026-03-27
**Decision:** Phase 1 (build system) is architecture targeting only — no `--use_fast_math`, no kernel modifications. Baseline metrics must be captured first.
**Reason:**
- Need an unmodified FP32 baseline (ATE, track rate, timing, memory, power) to compare against. Mixing build flag changes with kernel changes would make it impossible to attribute performance gains or accuracy regressions to specific changes.
- `--use_fast_math` will be introduced separately after baseline capture. Even though it's low risk for image processing (no denormals in practice), isolating it lets us measure its exact impact on both performance and numerical output before layering on BF16/INT8 changes.

---

## 005 — Native Jetson build requires CUDA dev packages beyond JetPack defaults
**Date:** 2026-03-27
**Decision:** Install CUDA dev packages (`libcublas-dev-12-6`, `libcusolver-dev-12-6`) on the Jetson for native builds. Document the build-time vs run-time dependency distinction.
**Reason:**
- JetPack ships CUDA runtime libraries (e.g. `libcublas.so.12.6.1.4`) but not the dev counterparts. The runtime `.so` files are sufficient for executing CUDA code, but cmake's `find_package(CUDAToolkit)` needs the dev packages to create imported targets like `CUDA::cublas` and `CUDA::cusolver`. Without them, the cmake configure step fails.
- The dev packages provide three things the runtime packages don't: (1) headers like `cublas_v2.h` for compilation, (2) unversioned symlinks (`libcublas.so` → `libcublas.so.12`) that the linker needs at build time, and (3) cmake config files that define the imported targets.

**How the linking works:**
```
Build time (needs -dev packages):
  .cu source → #include <cublas_v2.h>  (header from dev pkg)
  linker     → resolves libcublas.so   (unversioned symlink from dev pkg)
             → records SONAME "libcublas.so.12" into output binary

Run time (needs runtime packages only):
  dynamic linker → resolves libcublas.so.12  (SONAME symlink from runtime pkg)
                 → loads libcublas.so.12.6.1.4  (actual library)
```

**Required packages for native Jetson Orin Nano build (CUDA 12.6):**
```bash
sudo apt-get install cmake libcublas-dev-12-6 libcusolver-dev-12-6
```
These are in addition to the JetPack defaults (`build-essential`, `gcc`, `make`, CUDA runtime).

---

## 006 — Document native Jetson build steps in README
**Date:** 2026-03-27
**Decision:** Add a "Build natively on Jetson" section to README.md covering the full native build workflow, alongside the existing remote ARM build instructions.
**Reason:**
- The existing README covered x86 local builds and remote ARM builds (via SSH + copy scripts), but had no section for building directly on the Jetson itself. This is the primary workflow for our optimization work and likely common for other Jetson developers.
- Three gaps caused build failures that weren't documented: (1) `libcublas-dev` and `libcusolver-dev` not installed by JetPack, (2) no explicit `git lfs pull` step for test data, (3) no mention of the `--cuda_arch` flag for targeting a specific GPU architecture. All three are now covered in the new section.

---

## 007 — Fix GTEST_FILTER to catch both speedup test naming conventions
**Date:** 2026-03-27
**Decision:** Change the test filter in `build_release.sh` from `GTEST_FILTER=-*SpeedUp*` to `GTEST_FILTER=-*SpeedUp*:*Speedup*` to exclude all performance comparison tests.
**Reason:**
- The codebase has two naming conventions for speedup tests: `*SpeedUp*` (capital U, used in gftt, sba, convolutor, gradient_pyramid tests) and `*Speedup*` (lowercase u, used in image_pyramid tests). The original filter only matched the first convention.
- `image_pyramid_test.cpp` has three `*Speedup` tests (lines 111, 231, 272) that assert CUDA is faster than CPU. These fail on Orin Nano because CUDA kernel launch overhead can exceed CPU time for small inputs — a known issue on resource-constrained devices, which is why the filter exists in the first place. GTest's filter is case-sensitive, so both patterns are needed.

---

## 008 — Skip clang-format pre-commit hook on Jetson
**Date:** 2026-03-28
**Decision:** Use `SKIP=clang-format` when committing on Jetson Orin Nano. All other pre-commit hooks run normally.
**Reason:**
- The `.pre-commit-config.yaml` uses `mirrors-clang-format` which has no prebuilt binary for aarch64. Pre-commit falls back to compiling LLVM/Clang from source, which takes 30-60+ minutes on Orin Nano's 6 A78AE cores and pins all CPUs at 100%.
- The clang-format hook only applies to C/C++/CUDA files. Our current changes (CMakeLists.txt, shell script, markdown) aren't affected. For future CUDA kernel changes, consider installing clang-format via `sudo apt-get install clang-format-15` and configuring pre-commit to use the system binary instead of building its own.

---

## 009 — Fine-grained PAT for fork remote, short expiry
**Date:** 2026-03-28
**Decision:** Created a fine-grained GitHub Personal Access Token scoped to the `raghavduddala/cuVSLAM` fork repo for pushing branches. Token is embedded in the fork remote URL.
**Reason:**
- GitHub no longer accepts passwords for git operations over HTTPS. A fine-grained PAT scoped to a single repo is the least-privilege option.
- The token has a short expiry — will need to be regenerated and the remote URL updated (`git remote set-url fork ...`) when it expires. A 403 error on push means the token has expired.
- The PAT is stored in plain text in `.git/config`. Do not share or commit this file.
