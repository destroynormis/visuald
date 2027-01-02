# ![visuald](docs/assets/visuald.svg)

visuald is a C11 library for reading RealLive resource formats from memory.
It parses Gameexe.ini, decodes G00 images and NWA audio, and reads SEEN
and OVK archives. The optional `rltool` command works with files.

visuald does not execute scenarios, encode resources or support other engines.
SEEN entry decoding requires authorized data supplied by the caller.

[API](docs/api.md) · [Specification](SPEC.md) · [File formats](docs/formats.md) · [Compatibility and tests](docs/validation.md) · [Changelog](CHANGELOG.md)

## Build and install

Use CMake 3.20 or later and a C11 compiler. From the repository root,
build and install without tests:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --config Release
cmake --install build --config Release --prefix ./build/stage
```

The default library is static. For a shared build use
`-DBUILD_SHARED_LIBS=ON`; to omit the CLI use `-DVISUALD_BUILD_CLI=OFF`.
Use fresh build directories and installation prefixes for different options.
For WinLibs on Windows, see the [build script](docs/validation.md#building-on-windows).

## Link an application

Set `CMAKE_PREFIX_PATH` to the absolute path of `build/stage` when
configuring your application. Include
[`<visuald/reallive.h>`](include/visuald/reallive.h) and link your target:

```cmake
find_package(visuald 0.2 CONFIG REQUIRED COMPONENTS reallive)
target_link_libraries(my_app PRIVATE visuald::reallive)
```

If you vendor the source, replace `find_package` with
`add_subdirectory(visuald)`. A vendored build skips visuald's own tests
and CLI by default. See the [package options](docs/validation.md#testing-the-modules)
for explicit opt-in and header-only utility builds.

The original `<visuald.h>` and `visuald::visuald` still select the same
RealLive library. The [example](examples/read_caption.c) reads `#CAPTION`
from an in-memory configuration and prints `"Sample"`. See
[how to build and run it](docs/validation.md#running-the-tests).

For SEEN, [pass a file path or a callback](docs/api.md#decoding-seen-entries)
to supply authorized data. Applications that already hold the bytes can
use `rl_seen_extract_with_mask`.

## rltool

Try the installed tool on a synthetic configuration. On Unix-like systems:

```sh
printf '#CAPTION = "Sample"\n' > build/sample.ini
./build/stage/bin/rltool gameexe build/sample.ini --find '#CAPTION'
```

On Windows (PowerShell):

```powershell
'#CAPTION = "Sample"' | Set-Content -Encoding ascii build/sample.ini
.\build\stage\bin\rltool.exe gameexe build/sample.ini --find '#CAPTION'
```

Both print `"Sample"`, including the quotes. With the installed `bin`
directory on your path, run these commands on your own files.
Use a fresh output prefix for images and an existing directory for OVK.

```sh
rltool info input.g00
rltool g00 input.g00 picture
rltool nwa input.nwa output.wav
rltool verify g00 first.g00 second.g00
rltool ovk-list voices.ovk
rltool ovk-extract voices.ovk voices
rltool seen-list Seen.txt
```

Listing SEEN entries needs no mask. To decode archive entry 42 or a
standalone scenario, supply an authorized **256-byte binary mask**.
The right length does not guarantee correct output. visuald does not
search installed games. Real scenario decoding remains unverified.

```sh
rltool seen-dump Seen.txt 42 code.bin --mask mask.bin
rltool seen-dump SEEN0042.TXT - single.bin --mask mask.bin
```

See the [CLI limits](SPEC.md#rltool) for output names and error handling.
The distribution contains no game data, keys or original mask.

[MIT license](LICENSE) · [References and notices](CREDITS.md)
