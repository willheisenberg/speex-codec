# speex-codec

The [Speex](https://speex.org/) speech codec for Python, **with libspeex built in**: no system
library to install. Wheels for Linux (glibc and musl/Alpine, x86_64 and aarch64) and macOS,
one per platform for every Python from 3.10 on (stable ABI).

Made for SIP door entry systems and other VoIP devices that only speak Speex, for example from
a Home Assistant integration, whose container image has no libspeex.

```python
from speex_codec import Decoder, Encoder

enc = Encoder()               # narrowband: 8 kHz, frames of 160 samples (20 ms)
dec = Decoder()

packet = enc.encode(pcm)      # pcm: 320 bytes, signed 16-bit little-endian mono
pcm = dec.decode(packet)      # one or more frames
pcm = dec.decode(None)        # lost packet: one concealed frame
```

- `Encoder(mode=0, quality=8, complexity=-1, vbr=False)`: mode 0 narrowband (8 kHz),
  1 wideband (16 kHz), 2 ultra-wideband (32 kHz); quality 0–10.
- `Decoder(mode=0, enhance=True)`: `enhance` turns on the perceptual enhancer.
- `frame_size` and `sample_rate` on both; `SPEEX_VERSION` gives the libspeex version.

Encoding and decoding release the GIL.

## Licenses

The bindings are BSD-3-Clause (`LICENSE`). Speex 1.2.1 is vendored unchanged under its revised
BSD license (`vendor/speex/COPYING`); see `vendor/README.md` for its origin and checksum.
