"""Theft4-NX (U22): the level of an audio dump (audio_dump_output_s on the PC, audio_dump_s on the console), to compare
two runs of the same scene with and without the inexact audio natives. Per second: RMS (dBFS) per channel, the peak,
samples at full scale, NaN / inf. Then the whole dump. 16-bit PCM or 32-bit float WAV, any channel count.

    python wav_stats.py A.wav [B.wav]      (with B: the two side by side, second by second)
"""
import math
import struct
import sys
import wave


def read(path):
    with open(path, 'rb') as f:
        data = f.read()
    # The format chunk by hand (wave does not read float WAVs).
    assert data[:4] == b'RIFF' and data[8:12] == b'WAVE', path
    pos, fmt, frames = 12, None, None
    while pos + 8 <= len(data):
        cid, size = data[pos:pos + 4], struct.unpack('<I', data[pos + 4:pos + 8])[0]
        body = data[pos + 8:pos + 8 + size]
        if cid == b'fmt ':
            tag, ch, rate, _, _, bits = struct.unpack('<HHIIHH', body[:16])
            fmt = (tag, ch, rate, bits)
        elif cid == b'data':
            frames = body
        pos += 8 + size + (size & 1)
    tag, ch, rate, bits = fmt
    if tag == 3 or (tag == 0xFFFE and bits == 32):
        vals = struct.unpack(f'<{len(frames) // 4}f', frames[:len(frames) // 4 * 4])
    else:
        vals = [v / 32768.0 for v in struct.unpack(f'<{len(frames) // 2}h', frames[:len(frames) // 2 * 2])]
    return ch, rate, vals


def seconds(ch, rate, vals):
    out = []
    step = ch * rate
    for s in range(0, len(vals) - step + 1, step):
        block = vals[s:s + step]
        row = []
        bad = sum(1 for v in block if not math.isfinite(v))
        for c in range(ch):
            x = [v for v in block[c::ch] if math.isfinite(v)]
            rms = math.sqrt(sum(v * v for v in x) / len(x)) if x else 0.0
            row.append(20 * math.log10(rms) if rms > 0 else -200.0)
        peak = max((abs(v) for v in block if math.isfinite(v)), default=0.0)
        clip = sum(1 for v in block if math.isfinite(v) and abs(v) >= 0.999)
        out.append((row, peak, clip, bad))
    return out


def main():
    runs = [read(p) for p in sys.argv[1:3]]
    stats = [seconds(*r) for r in runs]
    for i, (ch, rate, vals) in enumerate(runs):
        allrms = [r for s in stats[i] for r in s[0]]
        print(f'{sys.argv[1 + i]}: {ch} ch, {rate} Hz, {len(vals) // ch / rate:.1f} s; mean RMS '
              f'{sum(allrms) / len(allrms):.1f} dBFS; peak {max(s[1] for s in stats[i]):.3f}; full-scale samples '
              f'{sum(s[2] for s in stats[i])}; NaN/inf {sum(s[3] for s in stats[i])}; silent seconds '
              f'{sum(1 for s in stats[i] if max(s[0]) < -90)}')
    if len(stats) == 2:
        for k in range(min(len(stats[0]), len(stats[1]))):
            a, b = stats[0][k], stats[1][k]
            print(f'{k:3d} s  ' + ' '.join(f'{x:6.1f}' for x in a[0]) + '  |  ' + ' '.join(f'{x:6.1f}' for x in b[0]))


if __name__ == '__main__':
    main()
