# ![visuald](docs/assets/visuald.svg)

visuald is a C11 library for reading classic RealLive resources from memory.
It parses Gameexe.ini, decodes G00 images and NWA audio, and reads SEEN
and OVK archives. The included `rltool` works with files.

[API](docs/api.md) · [Specification](SPEC.md) · [File formats](docs/formats.md) · [Compatibility and tests](docs/validation.md)

## Build and install

Use CMake 3.20 or later and a C11 compiler. For a C-only build, disable tests.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --config Release
cmake --install build --config Release --prefix ./build/stage
```

The default library is static. Add `-DBUILD_SHARED_LIBS=ON` for a shared
library. For WinLibs on Windows, see the [build script](docs/validation.md#building-on-windows).

For just the [checked size and byte reading helpers](docs/api.md#core),
configure a fresh build with `-DVISUALD_BUILD_REALLIVE=OFF` and install
to a separate prefix. This installs the header-only core without the
RealLive library, its headers or `rltool`. To keep RealLive but omit the
CLI, use `-DVISUALD_BUILD_CLI=OFF` instead.

## Link an application

Set `CMAKE_PREFIX_PATH` to the absolute path of `build/stage` when
configuring your application. For RealLive, include
[`<visuald/reallive.h>`](include/visuald/reallive.h) and link the library.

```cmake
find_package(visuald 0.1 CONFIG REQUIRED COMPONENTS reallive)
target_link_libraries(my_app PRIVATE visuald::reallive)
```

For core alone, use the `core` component, `visuald::core` and
[`<visuald/core.h>`](include/visuald/core.h). If you vendor the source,
replace `find_package` with `add_subdirectory(visuald)`. Both targets
work in either setup. A vendored build skips visuald's tests and CLI by
default, even if the parent enables testing. Set `VISUALD_BUILD_TESTS`
or `VISUALD_BUILD_CLI` to `ON` before `add_subdirectory` to opt in.
When enabling tests, call `enable_testing()` in the parent. In a standalone
build, `BUILD_TESTING` sets the default unless `VISUALD_BUILD_TESTS` is set
explicitly.

The original `<visuald.h>` and `visuald::visuald` still select RealLive.
The [example](examples/read_caption.c)
reads `#CAPTION` from an in-memory configuration and prints `"Sample"`.

For SEEN, [pass a file path or a callback](docs/api.md#decoding-seen-entries)
to supply authorized data. Applications that already hold the bytes can
keep using `rl_seen_extract_with_mask`.

## rltool

With `build/stage/bin` on your path, run these commands on your own files.
Use a fresh output prefix for images and an existing directory for OVK.

```sh
rltool info input.g00
rltool gameexe Gameexe.ini --find "#CAPTION"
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

The distribution contains no game data, keys or original mask.
See the [CLI limits](SPEC.md#rltool) for output names and error handling.

[MIT license](LICENSE) · [References and notices](CREDITS.md)
