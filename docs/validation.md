# Compatibility and tests

The tests use synthetic inputs. Successful decoding alone does not establish
pixel accuracy, sample accuracy or playback compatibility.

| Format | Coverage and limits |
| --- | --- |
| [Gameexe.ini](../tests/test_gameexe.c) | Directive parsing and lookup operate on bytes. No character set detection or conversion. |
| [G00](../tests/test_g00.c) | Types 0–2. Full type 2 composition against reference images remains unverified. Embedded JPEG is unsupported. |
| [NWA](../tests/test_nwa.c) | Includes compressed 8-bit mono and 16-bit stereo at level 0 without RLE. Real files with levels 1–5, RLE or 8-bit samples remain unverified. |
| [SEEN](../tests/test_seen.c) | Synthetic inputs cover provider errors, size checks, wraparound, allocation limits and the legacy API. CLI tests cover archives and standalone entries. Real scenario decoding remains unverified. |
| [OVK](../tests/test_ovk.c) | Directory and Ogg signatures only. No Vorbis decoding or playback. |

visuald does not execute scenarios, handle additional encryption layers or
encode assets. KOE, NWK, GAN, ANM, PDT, OMV, AVG32 and SiglusEngine are
outside the supported formats.

For example, the [G00 tests](../tests/test_g00.c) check the full RGBA result
on filled memory, transparent gaps in a tiled region and cleanup after a bad
palette index. The [OVK tests](../tests/test_ovk.c) distinguish the first
duplicate from later entries and reject a malformed final entry. The
[CLI tests](../tests/cli.py) check list order and that malformed directories
produce no partial listing.

## Running the tests

Use a separate directory from the [C-only build](../README.md#build-and-install).
The header check needs C++17 unless disabled with `-DRL_CHECK_CXX=OFF`.
The [portable CLI tests](../tests/cli.py) require Python 3.8 or later and
default to enabled on Linux. The file size limit test requires Linux.

```sh
cmake -S . -B check -DCMAKE_BUILD_TYPE=Release -DRL_TEST_CLI=ON
cmake --build check --config Release
ctest --test-dir check -C Release --output-on-failure
cmake --install check --config Release --prefix ./check/stage
cmake -S examples -B consumer -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$PWD/check/stage"
cmake --build consumer --config Release
```

Repeat with `-DBUILD_SHARED_LIBS=ON` in fresh build and install directories.
For the [example](../examples/CMakeLists.txt), put the installed DLL directory
on `PATH` when running on Windows.

## Testing the modules

The [consumer checks](../tests/consumer/CMakeLists.txt) link core, RealLive
and the original target independently. From the repository root, use the
installation above or add `-DVENDOR=ON` in a fresh directory to test
`add_subdirectory` instead.

```sh
cmake -S tests/consumer -B clients -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$PWD/check/stage"
cmake --build clients --config Release
ctest --test-dir clients -C Release --output-on-failure
```

For a core-only installation, configure visuald with
`-DVISUALD_BUILD_REALLIVE=OFF` in a fresh build directory. Use a separate
prefix and pass `-DEXPECT_REALLIVE=OFF` to the consumer checks. This also
checks that the package defines no RealLive targets. Enable
`-DBUILD_TESTING=ON` to run the [core tests](../tests/test_core.c)
in the library build. These tests require only C11.

Configure the main project with `-DVISUALD_BUILD_CLI=OFF` to test and
install RealLive without a CLI. The vendored consumer fixture declares
its own test and tool targets to check that visuald does not collide with
their names. For explicit opt-in, set `VENDOR`, `VISUALD_BUILD_TESTS` and
`VISUALD_BUILD_CLI` to `ON`.

## Synthetic benchmarks

Configure a Release build with `-DVISUALD_BUILD_BENCHMARKS=ON` and run the
resulting `visuald_bench` executable. It emits CSV for 1024 x 1024 G00,
uncompressed NWA, and Gameexe/OVK lookups in 16, 256 and 4096 rows.
The first batch warms up; the following seven batches are reported. The
decoder checks every output byte or sample outside the timed batch; lookup
checks its result on each iteration. Compare operation counts, checksums,
allocation calls and peak requested bytes before comparing times. For
lookup, parsing is excluded and peak bytes are relative to the live data
at the start of lookup. These counts do not measure process memory.

Use the same compiler, build flags, runner and CPU for both versions,
and alternate which library runs first. The timer is the C runtime's
`clock()`; its interpretation and resolution vary by platform. Compare
medians within a toolchain, not absolute times across systems.

## Building on Windows

For WinLibs and Ninja, especially when the compiler path contains spaces,
run `pwsh -File scripts/build-winlibs.ps1`. This builds and tests in
`build-win`. Append `-Shared -BuildDir build-dll` for a DLL. To check an
installed tool, run `pwsh -File tests/cli.ps1 -Tool ./check/stage/bin/rltool.exe`.

## Decoder checks

The [contract tests](../tests/test_contracts.c) exercise invalid arguments
and allocation failures. For a short mutation run, configure with
`-DRL_MUTATE=ON`, build and run `./rl_mutate 2` from the build
directory. The argument is a duration in seconds. The driver provides neither
coverage feedback nor memory instrumentation.

For [libFuzzer](../fuzz/fuzz_decoders.c) on Linux, configure a separate
Clang build in `fuzz-build` with `-DRL_SANITIZE=ON -DRL_FUZZ=ON`. Build
and run `fuzz-build/fuzz_decoders -max_total_time=600 -max_len=131072`.
The [CI workflow](../.github/workflows/ci.yml) lists platform jobs.

## Release evidence

For [v0.1.0](https://github.com/destroynormis/visuald/releases/tag/v0.1.0),
the [CI run](https://github.com/destroynormis/visuald/actions/runs/53038104677)
at revision f408252ed6e0099b1f5436e0ae6060b9e89a4dd6 passed all eight jobs.
The libFuzzer run completed 21,502,165 iterations in 601 seconds. These
are historical results, not validation of later revisions.

The released x64 Linux static and shared variants of the CLI require
symbols versioned GLIBC_2.34; the shared library requires GLIBC_2.14.
These symbol versions are not a guarantee of compatibility with any
particular distribution. The Windows CLI depends on the Microsoft Visual C++
runtime (VCRUNTIME140.dll) and Universal CRT. In both packages, static
means linked to visuald statically, not independent of system runtimes.
