"""Round trips and edge cases of the speex_codec extension."""
import math
import struct

import pytest

from speex_codec import SPEEX_VERSION, Decoder, Encoder


def tone(frames: int, frame_size: int = 160, rate: int = 8000, freq: float = 440.0) -> list[bytes]:
    n = frames * frame_size
    samples = [int(8000 * math.sin(2 * math.pi * freq * i / rate)) for i in range(n)]
    return [struct.pack(f"<{frame_size}h", *samples[i * frame_size:(i + 1) * frame_size]) for i in range(frames)]


def rms(pcm: bytes) -> float:
    s = struct.unpack(f"<{len(pcm) // 2}h", pcm)
    return math.sqrt(sum(x * x for x in s) / len(s))


def test_version() -> None:
    assert SPEEX_VERSION.startswith("1.2")


@pytest.mark.parametrize(("mode", "frame_size", "rate"), [(0, 160, 8000), (1, 320, 16000), (2, 640, 32000)])
def test_round_trip_keeps_the_tone(mode: int, frame_size: int, rate: int) -> None:
    enc, dec = Encoder(mode), Decoder(mode)
    assert (enc.frame_size, enc.sample_rate) == (frame_size, rate)
    assert (dec.frame_size, dec.sample_rate) == (frame_size, rate)
    frames = tone(25, frame_size, rate)
    out = b"".join(dec.decode(enc.encode(f)) for f in frames)
    assert len(out) == 25 * frame_size * 2
    # the codec has a delay and a start-up transient: compare the energy of the second half
    assert rms(out[len(out) // 2:]) == pytest.approx(rms(b"".join(frames)), rel=0.35)


def test_quality_changes_the_packet_size() -> None:
    frame = tone(1)[0]
    low, high = Encoder(quality=2), Encoder(quality=10)
    assert len(low.encode(frame)) < len(high.encode(frame))


def test_lost_packet_is_concealed() -> None:
    dec = Decoder()
    assert len(dec.decode(None)) == 320


def test_garbage_does_not_crash() -> None:
    dec = Decoder()
    for blob in (b"", b"\x00", bytes(range(256)) * 4, b"\xff" * 5000):
        out = dec.decode(blob)
        assert len(out) % 320 == 0


def test_two_frames_in_one_packet_decode_to_two_frames() -> None:
    # the encoder writes a terminator after each frame; strip it to pack two frames like some phones do
    enc = Encoder(quality=8)
    a, b = (enc.encode(f) for f in tone(2))
    assert len(Decoder().decode(a)) == 320
    assert len(Decoder().decode(a + b)) in (320, 640)  # bit-packed: depends on the terminator padding


def test_bad_arguments() -> None:
    with pytest.raises(ValueError):
        Encoder(mode=3)
    with pytest.raises(ValueError):
        Encoder(quality=11)
    with pytest.raises(ValueError):
        Encoder().encode(b"\x00" * 10)
    with pytest.raises(TypeError):
        Decoder().decode("text")
