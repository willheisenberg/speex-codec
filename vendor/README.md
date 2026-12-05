# Vendored Speex

`speex/` holds the codec part of [Speex](https://speex.org/) **1.2.1** (`libspeex/` and
`include/speex/`), unchanged, from the official release tarball:

- URL: https://downloads.xiph.org/releases/speex/speex-1.2.1.tar.gz
- SHA-256: `4b44d4f2b38a370a2d98a78329fefc56a0cf93d1c1be70029217baae6628feea`
  (same as the Homebrew formula)

Only the sources listed in `libspeex/Makefile.am` for the codec are kept (no Vorbis
psychoacoustic model, no FFT, no tools). `include/speex/speex_config_types.h` replaces the
file that `configure` generates.

Speex is released under the revised BSD license, see `speex/COPYING`.
