# Changelog

## 0.2.0

visuald remains a C11 library for reading RealLive resources from memory.

- Separate the header-only checked byte and size helpers from the compiled
  RealLive library. The recommended library target is `visuald::reallive`
  with `<visuald/reallive.h>`.
- Allow library-only and header-only installations. Vendored builds leave
  visuald's own CLI and tests off unless explicitly enabled.
- Avoid unnecessary buffer initialization for dense G00 images and
  streamline OVK lookup. Add regression tests and an opt-in synthetic
  benchmark.
- Clarify input ownership, supported layouts, source requirements and
  [validation limits](docs/validation.md).

The C ABI remains version 1 with the same 25 exported functions.
`<visuald.h>` and `visuald::visuald` still select the same RealLive library;
the library base names and Linux SONAME `libvisuald.so.1` are unchanged.

When finding the installed package, replace `find_package(visuald 0.1 ...)`
with `find_package(visuald 0.2 ...)`. CMake's package compatibility policy
requires the same minor version, independently of the C ABI.

This release adds no resource formats. SEEN entry decoding still requires
authorized caller-supplied data; real scenario decoding remains unverified.
