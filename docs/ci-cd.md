# CI/CD, releases, and deployment

## GitHub Actions workflows

| Workflow | When | What it does |
|---|---|---|
| `ci.yml` | push to `master`, every PR | Formatting; the reference of the public API; build and tests on every platform (table below); ASan + UBSan; clang-tidy; coverage (minimum 85%); 60 s of fuzzing. |
| `benchmarks.yml` | push to `master`, every PR | Runs the benchmarks of `master` before the change and after it, in turns on the same runner. Fails, and comments on the PR, if anything gets more than 50% slower. On `master`, also stores the times in the `gh-pages` branch. |
| `nightly.yml` | every night | 30 minutes of fuzzing with a persistent corpus. |
| `package.yml` | called by `release.yml`, or by hand | Builds the Conan bundles for every target, the `cppi-run` binaries and the reference, and keeps them as workflow artifacts (see [Packages](#packages)). |
| `release.yml` | push to `master`, or of a `vX.Y.Z` tag | If the version in `CMakeLists.txt` is not published: runs `package.yml`, creates the tag and a GitHub Release with its files, and uploads the Conan package to the remote if one is configured. |

### Platform matrix

All warnings are errors (`CPPI_WARNINGS_AS_ERRORS=ON`).

macOS and Windows runners are not in CI yet, so build and test on those platforms locally before a release.

| Platform | Runner | How it is tested |
|---|---|---|
| Linux x64 (GCC Debug and Release, Clang Release) | `ubuntu-24.04` | Native tests (Clang Debug runs in the sanitizers job) |
| Linux arm64 | `ubuntu-24.04-arm` | Native tests |
| Linux x86 32-bit | `ubuntu-24.04` + multilib | Native tests (catches pointer-width bugs that would affect armv7 and WebAssembly) |
| Android x86_64 | `ubuntu-24.04` + API 30 emulator | Unit tests inside the emulator |
| Android arm64-v8a, armeabi-v7a | `ubuntu-24.04` + NDK | Cross-compilation |
| WebAssembly (Emscripten) | `ubuntu-24.04` | Tests and golden cases under Node.js (without the thread tests) |

`actionlint` validates the workflows.

Every job uses the composite action `.github/actions/setup-conan`, which installs Conan, detects the profile, and restores the package cache. It also installs [ccache](https://ccache.dev/) and restores its cache (one per job and configuration, 250 MB at most), so a run recompiles only the files that changed since the previous run; `CMAKE_CXX_COMPILER_LAUNCHER` in the environment makes CMake use it. A build tree configured before that variable was set keeps compiling without ccache, which only matters locally.

### What blocks a merge

In GitHub (*Settings → Branches → Branch protection* for `master`), make these checks required:

- `CI result`, which fails when any job of `ci.yml` fails or is cancelled
- `benchmark`

Do not require the individual jobs of `ci.yml`. A pull request that only touches documentation (`docs/`, Markdown files, `LICENSE`) skips every build, though not the reference, and a skipped matrix job never reports its per-configuration names, so those checks would stay pending. `CI result` and `benchmark` report as passed when skipped. Pushes to `master` always build.

## Versioning

- [SemVer](https://semver.org/). From 1.0.0 the public API (`include/cppi/`, the diagnostic codes and their arguments, the feature keys) follows SemVer: breaking changes only in a major version. Versions `0.x` were pre-releases and could change the API between minor versions.
- **Single source for the version:** `project(VERSION ...)` in `CMakeLists.txt`. `conanfile.py` reads it from there and `cppi/version.hpp` is generated from it.
- Commits follow [Conventional Commits](https://www.conventionalcommits.org/) (`feat:`, `fix:`, `perf:`, `docs:`...) so the release notes read on their own.

## How to publish a release

1. In a pull request, update `VERSION` in `CMakeLists.txt` and add the entry to `CHANGELOG.md`.
2. Merge it into `master` with CI green.

`release.yml` does the rest: it finds a version that is not published, builds and tests its packages, and then `github-actions[bot]` creates the tag and the release. If a job fails, nothing is published; run it again from the Actions page. Merging anything else publishes nothing.

Pushing the tag by hand (`git tag v1.1.0`, `git push origin v1.1.0`) also publishes, for example a fix of an older version that is not in `master`. If the tag does not match the project version, it fails without publishing anything.

The release text is the version's section of `CHANGELOG.md` followed by GitHub's generated notes; `0.x` versions are marked as pre-releases; 1.0.0 and later are not.

## Packages

`package.yml` builds, for each target, the Conan package the way a game consumes it (static, `with_tools=False`) and saves it with `conan cache save`. A bundle holds cppi's recipe and sources, its binaries for that target, and the binaries of tree-sitter and tree-sitter-cpp, so `conan cache restore` makes `cppi/<version>` available without a Conan remote. The recipe and sources come along, so a configuration without binaries in the bundle (another compiler version, another build type) builds from them with `--build=missing`.

| File | Contents |
|---|---|
| `cppi-<version>-conan-all.tgz` | Every target below in one bundle |
| `cppi-<version>-conan-<target>.tgz` | One target |
| `cppi-run-<version>-linux-x86_64.tar.gz`, `…-linux-arm64.tar.gz` | The console tool, with the examples |
| `cppi-<version>-reference.tar.gz` | The reference of the public API as Doxygen's pages, with [the guide for games](integrating.md), [the catalog of diagnostics](diagnostics.md) and the changelog |
| `SHA256SUMS` | Checksums of every file |

| Target | Profile | Build type |
|---|---|---|
| `linux-x86_64-release`, `linux-x86_64-debug` | `ci` (GCC 13 of `ubuntu-24.04`) | Release, Debug |
| `linux-arm64-release` | `ci` on `ubuntu-24.04-arm` | Release |
| `android-arm64-release`, `android-armv7-release`, `android-x86_64-release` | `android-*` | Release |
| `web-godot-release` | `emscripten-godot` (emsdk 4.0.10, `-fPIC -fwasm-exceptions`, for a Godot 4.5 web export with GDExtension) | Release |

Conan picks a binary by its settings and options (the package ID); compiler flags are not part of it. `emscripten-godot` must therefore stay equal to the game's web profile (`conan/profiles/web` in cppi-farm): a binary built with another exception model would be found and linked without any warning. When Godot moves to another emsdk, change both profiles and `emsdk` in `package.yml`.

To build a bundle locally (the same script the workflow runs):

```bash
tools/conan-bundle.sh conan/profiles/ci Release dist/cppi-linux-x86_64-release.tgz
```

[cppi's site](https://cppi-site.vercel.app) shows the reference of every version. Once a day it looks for new ones and takes this file from their releases, so publishing a version is enough. To see it before that, with Doxygen installed:

```bash
tools/reference.sh dist   # dist/cppi-<version>-reference.tar.gz
```

It fails if a comment or a document has a mistake, such as a parameter that does not exist or a link that leads nowhere.

The releases up to 1.0.1 are older than this file, but the site has their reference too: the same script made it from the source tree of each one (`tools/reference.sh dist <tree>`).

### Using the packages from a game

```bash
gh release download v1.2.0 --repo kevin-mcm/cppi --pattern 'cppi-*-conan-all.tgz' --dir build/cppi
conan cache restore build/cppi/cppi-1.2.0-conan-all.tgz
conan install . --build=missing ...   # finds cppi/1.2.0 in the cache
```

To try a cppi branch in the game before a release, run *Package* on that branch (Actions → Package → Run workflow, or `gh workflow run package.yml --repo kevin-mcm/cppi --ref <branch>`) and download its artifact:

```bash
gh run download <run-id> --repo kevin-mcm/cppi --name cppi-1.2.0 --dir build/cppi
```

The version does not change between releases, so a restored bundle replaces the recipe revision of `cppi/<version>` that was in the cache; restore the release's bundle to go back. Artifacts are kept for 90 days.

## Deploying the Conan package

GitHub Packages does not support Conan, so the package is published to our own Conan remote. Options:

- **JFrog Artifactory** (self-hosted Community Edition, or the cloud with a free plan).
- **GitLab Package Registry** (supports Conan 2).
- **Cloudsmith** or another compatible service.

Configure these repository *secrets*:

| Secret | Example |
|---|---|
| `CONAN_REMOTE_URL` | `https://my-company.jfrog.io/artifactory/api/conan/conan-local` |
| `CONAN_LOGIN_USERNAME` | deploy user or token |
| `CONAN_PASSWORD` | password or token |

Without `CONAN_REMOTE_URL`, the release is still created and the upload step is skipped with a notice. With it, the recipe and every target's binaries in `cppi-<version>-conan-all.tgz` are uploaded.

The game consumes the package by adding that remote:

```bash
conan remote add cppi-remote <URL>
```

## Performance

The same code can take twice as long on one runner as on another, so `benchmarks.yml` builds both versions and `bench/compare.py` runs them in turns on the same one. To compare two builds by hand, give it the `cppi_bench` of each:

```bash
python3 bench/compare.py before/build/Release/bench/cppi_bench build/Release/bench/cppi_bench
```

On `master`, [github-action-benchmark](https://github.com/benchmark-action/github-action-benchmark) also stores the times. Enable GitHub Pages from the `gh-pages` branch, which the first run creates, to see the charts at `https://<user>.github.io/<repo>/dev/bench/`. They are only a look at the long run: each point comes from whatever runner measured it.

## Reproducing CI locally

```bash
# arm64 without ARM hardware: cross-compilation + qemu (g++-aarch64-linux-gnu, qemu-user)
conan install . -pr:h conan/profiles/linux-aarch64-cross -pr:b default -s build_type=Release --build=missing \
  -c "tools.cmake.cmake_layout:build_folder_vars=['settings.arch']"
cmake --preset conan-armv8-release && cmake --build --preset conan-armv8-release && ctest --preset conan-armv8-release

# 32-bit (g++-multilib)
conan install . -pr:h conan/profiles/linux-x86 -pr:b default -s build_type=Debug --build=missing \
  -c "tools.cmake.cmake_layout:build_folder_vars=['settings.arch']"
cmake --preset conan-x86-debug && cmake --build --preset conan-x86-debug && ctest --preset conan-x86-debug

# Validate the workflows
actionlint
```

```bash
# Sanitizers (requires Clang with compiler-rt)
conan install . -pr:h conan/profiles/linux-clang -pr:b default -s build_type=Debug --build=missing
cmake --preset conan-debug -DCPPI_WARNINGS_AS_ERRORS=ON "-DCPPI_SANITIZERS=address;undefined"
cmake --build --preset conan-debug && ctest --preset conan-debug

# Formatting and static analysis
find include src tools tests bench fuzz \( -name '*.cpp' -o -name '*.hpp' \) | xargs clang-format -i
run-clang-tidy -p build/Debug -quiet $(find src tools -name '*.cpp')

# Update the golden cases after intentionally changing a message
CPPI_UPDATE_GOLDEN=1 cmake --preset conan-debug && ctest --preset conan-debug -L golden
cmake --preset conan-debug   # back to verification mode
```
