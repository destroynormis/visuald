# visuald

visuald is a portable C11 library and command-line tool for reading classic
RealLive resources. The library reads caller-provided memory buffers.
The `rltool` executable handles file input and output.

Supported formats include Gameexe.ini, G00 types 0–2, NWA, classic SEEN
and OVK. Listing SEEN entries requires only the archive. Decoding requires
a caller-supplied 256-byte mask. Use only inputs you are authorized to use.
The distribution includes no game assets, keys or original mask.

visuald does not execute scenarios, decode Vorbis audio or support additional
encryption layers, KOE or NWK. See [validation](docs/validation.md) for
tested configurations and coverage limits.

## Build and test

Use CMake 3.20+ and a C11 compiler. The default header check requires
a C++17 compiler. Set `-DRL_CHECK_CXX=OFF` to run the C tests without C++.
The portable CLI tests require Python 3.8+ and default to enabled on Linux.
Use `-DRL_TEST_CLI=ON` or `OFF` to select them explicitly.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix ./build/stage
```

For Windows WinLibs profiles with spaces, use
`pwsh -File scripts/build-winlibs.ps1` from the project root. It uses Ninja
and writes to build-win. Add `-Shared` for a DLL. On all platforms,
`-DBUILD_SHARED_LIBS=ON` selects a shared build. Disable tests with
`-DBUILD_TESTING=OFF` for a C-only build.

## Integrate

Include `<visuald.h>` and link the `visuald::visuald` target. The C API retains its `rl_` prefix.

Set `CMAKE_PREFIX_PATH` to the absolute installation prefix.

```cmake
find_package(visuald 0.1 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE visuald::visuald)
```

Non-CMake consumers of the Windows shared library should define `VISUALD_SHARED` before including the public header and link the DLL import library.

The same target is available through `add_subdirectory`. See the
[standalone example](examples/read_caption.c), [API contracts](docs/api.md),
[specification](SPEC.md), [format notes](docs/formats.md) and [references](CREDITS.md).

## CLI

```sh
rltool info input.g00
rltool verify g00 first.g00 second.g00
rltool gameexe Gameexe.ini --find "#CAPTION"
rltool g00 input.g00 picture
rltool nwa input.nwa output.wav
rltool seen-list Seen.txt
rltool seen-dump Seen.txt 42 code.bin --mask mask.bin
rltool seen-dump SEEN0042.TXT - single.bin --mask mask.bin
rltool ovk-list voices.ovk
rltool ovk-extract voices.ovk existing_directory
```

For `seen-dump`, use an archive ID (0-9999) or `-` for a standalone entry.
Replace `mask.bin` with an authorized binary file of exactly 256 bytes.
The CLI checks the length but cannot authenticate the contents.
Omitting `--mask` returns exit status 2. A missing or incorrectly sized
mask file returns 1 with otherwise valid inputs.

`verify` accepts g00, nwa or ovk followed by one or more files. It decodes
images and audio in memory or checks the OVK index and signatures. The final
number on each line is the zero-based input index. Any failure returns nonzero.

Use fresh output names in a directory under your control. The tool refuses
to overwrite files. On a write or close error it attempts to remove the
incomplete file and reports any cleanup failure. Files completed earlier
in a multi-file export remain in place. Type 0 writes PPM, Type 1 PAM and
Type 2 one PAM per region. Format detection is heuristic. Input must fit
in memory and be strictly smaller than 1 GiB (1,073,741,824 bytes).

## Verification

Use Clang with `-DRL_SANITIZE=ON -DRL_FUZZ=ON` on Linux, then run
`build/fuzz_decoders -max_total_time=600 -max_len=131072`. For a portable
mutation smoke test build with `-DRL_MUTATE=ON` and run `rl_mutate 601`.
The portable driver provides no coverage feedback or memory instrumentation.

See the [MIT license](LICENSE) and [third-party notices](CREDITS.md).
