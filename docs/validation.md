# Validation

## Linux GCC 14.2

Manual builds used the same library and CLI source as this snapshot.
These results cover the three original portable CLI tests and the original
mutation driver inputs. The expanded CLI and fuzz checks below have not
been run on Linux.

| Build | C tests | Portable CLI tests | Mutation inputs | Duration |
| --- | --- | --- | ---: | ---: |
| Static | 7/7 | 3/3 | 1,113,117 | 2 s |
| Shared | 7/7 | 3/3 | 1,201,677 | 2 s |
| ASan and UBSan | 7/7 | 3/3 | 505,995 | 10 s |

The C++17 header check passed. The shared library exported 24 public
functions. With the file size limit set to eight bytes, the CLI removed
the incomplete output and retained an earlier completed file.
LeakSanitizer was disabled because of ptrace restrictions. These manual
runs did not exercise Linux CMake packaging, Clang or libFuzzer.

## Windows x86-64 with expanded tests

Release builds used WinLibs GCC 16.2.0, CMake 4.4.4 and Ninja.
Both installed command-line tools passed the [CLI tests](../tests/cli.ps1)
under Windows PowerShell 5.1.26100.10248 and PowerShell 7.7.0.

| Library | CTest | Installed CMake consumer | Mutation inputs in 2 s |
| --- | --- | --- | ---: |
| Static | 9/9 | Passed | 2,050,980 |
| DLL | 9/9 | Passed | 2,293,548 |

Both builds compiled the C++17 header check. The DLL exported 24 public
functions. A static build with `RL_CHECK_CXX=OFF` passed 9/9 tests without
enabling C++. A separate C-only build with `BUILD_TESTING=OFF` also succeeded.

Each Windows CTest run included the [portable CLI suite](../tests/cli.py)
with Python 3.12.16. Five tests passed, including configuration lookup,
NWA export, SEEN listing and extraction, image export and verification.
The Linux file size limit test was skipped. The same five tests passed
against both installed tools. The [fuzz harness](../fuzz/fuzz_decoders.c)
also exercises synthetic lookups and allocation failures. Mutation counts
do not measure code coverage.

## Coverage limits

- [SEEN tests](../tests/test_seen.c) use synthetic data. They cover invalid
  mask sizes, allocation limits, mask wraparound and the compatibility
  function. CLI tests cover archive entries and standalone scenarios.
  Real scenario decoding has not been verified.
- Structural checks on G00, NWA and OVK files do not establish pixel
  accuracy, sample accuracy or playback compatibility. Full G00 Type 2
  composition and real NWA inputs with levels 1–5, RLE or 8-bit samples
  remain unverified. [Synthetic NWA tests](../tests/test_nwa.c) cover
  compressed 8-bit mono samples at level 0 without RLE.
- The [CI workflow](../.github/workflows/ci.yml) defines further checks.
  A hosted CI run for this snapshot has not been verified.

## Reproducing the checks

Follow the [build instructions](../README.md#build-and-test) in separate
build directories with `BUILD_SHARED_LIBS=OFF` and `BUILD_SHARED_LIBS=ON`.
Include `-DRL_TEST_CLI=ON` for both builds.
Check the cached options and the installed library type for each build.
Run `tests/cli.ps1 -Tool <path-to-rltool.exe>` in each PowerShell version.
Build the [CMake consumer](../examples/CMakeLists.txt) against each
installation in a separate directory.
