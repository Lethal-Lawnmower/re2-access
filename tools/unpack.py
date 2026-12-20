#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Takes files out of the player's own installed game, for local study. The output is game data: keep it in private/, never publish.
  unpack.py GAME_DIR LIST OUT_DIR ENDING [ENDING ...]     for example .msg.17 .gui.430027
LIST: text file with one path per line. Only plain pak files (version 4.0, no encryption) are read. Needs Python 3.14."""
import compression.zstd as zstd, pathlib, struct, sys, zlib


def name_hash(text, seed=0xFFFFFFFF):
    """MurmurHash3, 32 bit, over UTF-16."""
    data, h, mask = text.encode('utf-16-le'), seed, 0xFFFFFFFF
    end = len(data) & ~3
    for (k,) in struct.iter_unpack('<I', data[:end]):
        k = k * 0xCC9E2D51 & mask; k = (k << 15 | k >> 17) & mask; k = k * 0x1B873593 & mask
        h ^= k; h = (h << 13 | h >> 19) & mask; h = (h * 5 + 0xE6546B64) & mask
    if data[end:]:
        k = int.from_bytes(data[end:], 'little')
        k = k * 0xCC9E2D51 & mask; k = (k << 15 | k >> 17) & mask; h ^= k * 0x1B873593 & mask
    h ^= len(data)
    for shift, factor in ((16, 0x85EBCA6B), (13, 0xC2B2AE35)): h ^= h >> shift; h = h * factor & mask
    return h ^ h >> 16


def key(path): return name_hash(path.lower()) | name_hash(path.upper()) << 32


def main():
    game, names, out, endings = pathlib.Path(sys.argv[1]), sys.argv[2], pathlib.Path(sys.argv[3]), tuple(sys.argv[4:])
    wanted = {key(line): line for line in map(str.strip, open(names, encoding='utf-8')) if line.endswith(endings)}
    found, skipped = {}, 0
    paks = [game / 're_chunk_000.pak', *sorted(game.glob('re_chunk_000.pak.patch_*.pak')), *sorted(game.glob('re_dlc_*.pak'))]
    for pak in paks:  # later ones replace earlier ones
        if pak.stat().st_size < 16: continue
        with pak.open('rb') as f:
            magic, major, minor, feature, count, _ = struct.unpack('<4sBBHII', f.read(16))
            if magic != b'KPKA' or (major, minor, feature) != (4, 0, 0):
                print(f'{pak.name}: version {major}.{minor}, feature {feature}: not read'); continue
            for low, high, offset, packed, size, flags, _ in struct.iter_unpack('<IIqqqqQ', f.read(count * 48)):
                if low | high << 32 in wanted: found[low | high << 32] = pak, offset, packed, size, flags
        print(f'{pak.name}: {count} files')
    for k, (pak, offset, packed, size, flags) in found.items():
        if flags >> 16 & 0xFF: skipped += 1; continue  # encrypted: left alone
        with pak.open('rb') as f: f.seek(offset); data = f.read(packed or size)
        kind = flags & 15
        data = zstd.decompress(data) if kind == 2 else zlib.decompress(data, -15) if kind == 1 else data
        target = out / wanted[k]; target.parent.mkdir(parents=True, exist_ok=True); target.write_bytes(data)
    print(f'wanted {len(wanted)}, written {len(found) - skipped}, encrypted and skipped {skipped}')


main()
