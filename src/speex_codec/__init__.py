"""Speex speech codec with libspeex built in.

>>> from speex_codec import Encoder, Decoder
>>> enc, dec = Encoder(), Decoder()          # narrowband: 8 kHz, 20 ms = 160 samples
>>> packet = enc.encode(b"\\x00\\x00" * enc.frame_size)
>>> len(dec.decode(packet)) == 2 * dec.frame_size
True
"""
from ._speex import SPEEX_VERSION, Decoder, Encoder

__all__ = ["SPEEX_VERSION", "Decoder", "Encoder"]
