#!/usr/bin/env python3
"""Take FRIENDS, LEADERBOARDS and ACHIEVEMENTS off Case West's pause menu.

WHY THIS EXISTS
---------------
The pause menu carries its own copies of the online rows that tools/patch_title_menu.py takes
off the main menu, plus FRIENDS, which only invites players to a co-op game. None of them can do
anything in this project, for the reasons that file gives.

igpause_master.txt (data/frontend/ingame.big) is a cFEScreen layout script. The three rows stand
together between OPTIONS and QUIT, so this is one gap: the blocks go, OPTIONS and QUIT are joined,
and QUIT and BOOT move up three slots. BOOT is the co-op "remove the other player" row. It stays,
because the title looks it up and hides it by itself while there is no other player.

That is safe for the title's code:
* "LeaderBoards" and "Achievements" are never looked up as widgets of this screen.
* "Friends" is (sub_824C0128, which stores the row at +0x44 of the pause menu). Its only reader is
  sub_824EC2F0, which hides the row and gives its Y to QUIT, WITHOUT a null check, when the byte at
  82A744EE is set. That byte is the enable_prolog_experience setting (read in the function around
  824A5E4C), Case Zero's own mode, and it is off in this title. Turning it on together with this
  layer would read through a null pointer.

TWO LAYERS SHIP ingame.big: this one (assets/game_patched) and the keyboard prompts
(assets/game_kbm, the camera bar), and only one file can be served. gen_kbm_icons.py therefore
applies rewrite_pause() too, so the rows are gone with either input path.

THE SIZE: padded to exactly the shipped size, as layout.bin pins it (see patch_title_menu.py).
CW_NO_PATCHED_ASSETS=1 shows the shipped menu.

Ported to runtime/host/overlay_gen.cpp (RewritePause), byte-identical: run this, run
`cw_runtime --gen-overlays`, `diff -r` is the gate. Change both, and bump kGeneratorVersion, in
the same commit.

Needs tools/big_decompress (tools/build_big_decompress.sh).
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_pc_options import (REPO, read_big, write_big, decompress_entry,  # noqa: E402
                            lzx_encode_stream, verify_fake_lzx, find_block)
from patch_title_menu import block_field  # noqa: E402

REL = 'data/frontend/ingame.big'
SRC = os.path.join(REPO, 'assets/game', REL)            # always the package's copy
DST = os.path.join(REPO, 'assets/game_patched', REL)
ENTRY = 'igpause_master.txt'

REMOVED = ('Friends', 'LeaderBoards', 'Achievements')

# (row, field, shipped value, new value). The Y values are those of the first two rows removed.
CHANGES = (('Options', 'onDown', '"FOC:Friends"', '"FOC:Quit"'),
           ('Quit', 'onUp', '"FOC:Achievements"', '"FOC:Options"'),
           ('Quit', 'Y', '0.87472', '0.65603'),
           ('Boot', 'Y', '0.94761', '0.72893'))


def rewrite_pause(text):
    lines = text.split('\n')

    def row(name):
        hit = find_block(lines, lambda l: l.strip() == f'cFEButton {name}')
        assert hit, f'{ENTRY}: no cFEButton {name} row'
        return hit

    for name, key, old, new in CHANGES:
        _, o, c = row(name)
        i = block_field(lines, o, c, key)
        assert lines[i] == f'{key}={old}', f'{name}: {lines[i]} is not the shipped {key}={old}'
        lines[i] = f'{key}={new}'
    for name in REMOVED:
        h, _, c = row(name)
        del lines[h:c + 1]
    out = '\n'.join(lines)
    for name in REMOVED:
        assert f'"FOC:{name}"' not in out, f'{ENTRY}: something still points at {name}'
    return out


def patch_entry(entries):
    """Rewrite the pause menu entry in place. Returns (shipped, new) decompressed sizes."""
    pause = next(e for e in entries if e['name'] == ENTRY)
    text = decompress_entry(pause['stored'])
    assert len(text) == pause['size2'], f'{ENTRY}: not the size its archive entry says'
    data = rewrite_pause(text.decode('ascii')).encode('ascii')
    # Over 32 KB, so in chunks like the shipped entry; tight, or the archive outgrows its pin.
    pause['stored'] = lzx_encode_stream(data, multi_chunk=True, tight=True)
    verify_fake_lzx(pause['stored'], data)
    pause['size2'] = len(data)
    return len(text), len(data)


def write_pinned(dst, raw, data_start, names_off, entries):
    """write_big, then pad to the shipped size. Returns the size before padding."""
    write_big(dst, raw, data_start, names_off, entries, align=4)
    out = bytearray(open(dst, 'rb').read())
    built = len(out)
    if built > len(raw):
        os.remove(dst)
        sys.exit(f'GATE FAILED: {built} bytes does not fit the shipped {len(raw)} that '
                 f'layout.bin pins')
    out += b'\0' * (len(raw) - built)
    struct.pack_into('<I', out, 8, len(out))            # total_size == file size
    open(dst, 'wb').write(bytes(out))
    return built


def main():
    raw, data_start, names_off, entries = read_big(SRC)
    before = [dict(e) for e in entries]
    old, new = patch_entry(entries)
    stored = next(e['stored'] for e in entries if e['name'] == ENTRY)
    built = write_pinned(DST, raw, data_start, names_off, entries)

    # Read it back the way the runtime will: only the pause menu may differ.
    raw2, _, _, after = read_big(DST)
    assert len(raw2) == len(raw) and len(after) == len(before)
    for a, b in zip(before, after):
        want = stored if a['name'] == ENTRY else a['stored']
        assert b['name'] == a['name'] and b['hash'] == a['hash'] and b['stored'] == want, \
            f'{DST}: repack failed on {a["name"]}'
    print(f'wrote {DST} ({len(raw2)} bytes, {built} before padding; {ENTRY} '
          f'{old} -> {new} bytes, {len(stored)} compressed)')


if __name__ == '__main__':
    main()
