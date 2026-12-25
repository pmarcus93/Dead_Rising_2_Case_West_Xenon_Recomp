#!/usr/bin/env python3
"""Take JOIN CO-OP GAME, LEADERBOARDS and ACHIEVEMENTS off Case West's main menu.

WHY THIS EXISTS
---------------
All three rows are the title's own and none can do anything here. JOIN CO-OP GAME and
LEADERBOARDS need the online service, and no online functionality is planned in this project.
ACHIEVEMENTS asks the console for its own achievements screen (XamShowAchievementsUI), which
does not exist outside an Xbox 360.

title.txt (data/frontend/mainmenu.big) is a cFEScreen layout script. The three blocks are
removed, the onUp/onDown focus chain is joined across the gaps, and the rows below move up into
the slots that came free. PICTURES sits between the removed rows and stays, so this is not one
gap as in Case Zero: PICTURES moves up one slot, and OPTIONS and everything after it three.

That is safe for the title's code. Widgets are looked up by a hash of their name (sub_827815D0):
* "Leaderboard" (hash 9F455B81) is nowhere in the image, as a string or as a hash.
* "Achievements" is hashed once, at startup, into a global that two handlers only compare with
  the action a pressed row raises (ACT:Achievements).
* "JoinGame" is the name of a SCREEN as well as of this row. The code uses it for the screen
  table, for opening that screen and for the pressed row's action. It never looks up the widget.
* The title screen looks up StartGame, DebugEnter, DebugJump, TrialUnlock and ExitToArcade, and
  all five stay. When it hides TrialUnlock (sub_824C8220) it copies that row's Y to ExitToArcade
  instead of using a number of its own.

The online screens, the code behind them and the title's own awarding of achievements are
untouched. So is the "Demo" menu of the same file, which the retail title never shows.

THE LAYER is assets/game_patched, not game_kbm: the menu must not depend on whether the keyboard
prompts are on. THE SIZE: layout.bin pins every file's size and the loader reads by that size,
so the new archive is padded to exactly the shipped size, as for this title's fecmn.tex and
str_*.bcs. No layout.bin has to be written. CW_NO_PATCHED_ASSETS=1 shows the shipped menu.

Ported to runtime/host/overlay_gen.cpp (RewriteTitle), byte-identical: run this, run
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

REL = 'data/frontend/mainmenu.big'
SRC = os.path.join(REPO, 'assets/game', REL)            # always the package's copy
DST = os.path.join(REPO, 'assets/game_patched', REL)

REMOVED = ('JoinGame', 'Leaderboard', 'Achievements')

# The shipped rows' Y values, top to bottom, from StartGame to ExitToArcade. Copied, not
# computed, so a diff against the shipped file shows only values the title already uses.
SLOT_Y = ['0.48611', '0.54167', '0.59722', '0.65278', '0.70833', '0.76389', '0.81944', '0.87499']

# (row, its shipped slot, its new slot)
MOVES = (('Pictures', 2, 1), ('Options', 5, 2), ('TrialUnlock', 6, 3), ('ExitToArcade', 7, 4))

# (row, field, shipped value, new value)
LINKS = (('StartGame', 'onDown', '"FOC:JoinGame"', '"FOC:Pictures"'),
         ('Pictures', 'onUp', '"FOC:JoinGame"', '"FOC:StartGame"'),
         ('Pictures', 'onDown', '"FOC:Leaderboard"', '"FOC:Options"'),
         ('Options', 'onUp', '"FOC:Achievements"', '"FOC:Pictures"'))


def block_field(lines, open_line, close_line, key):
    """Line index of `key=` at depth 1 of the block (its own field, not a child's)."""
    depth = 0
    for i in range(open_line, close_line + 1):
        s = lines[i].strip()
        if s == '{':
            depth += 1
        elif s == '}':
            depth -= 1
        elif depth == 1 and s.startswith(key + '='):
            return i
    raise AssertionError(f'no {key}= at depth 1 in block at line {open_line}')


def rewrite_title(text):
    lines = text.split('\n')

    def row(name):
        hit = find_block(lines, lambda l: l.strip() == f'cFEButton {name}')
        assert hit, f'title.txt: no cFEButton {name} row'
        return hit

    def field(name, key, old, new):
        _, o, c = row(name)
        i = block_field(lines, o, c, key)
        assert lines[i] == f'{key}={old}', f'{name}: {lines[i]} is not the shipped {key}={old}'
        lines[i] = f'{key}={new}'

    for link in LINKS:
        field(*link)
    for name, old, new in MOVES:
        field(name, 'Y', SLOT_Y[old], SLOT_Y[new])
    for name in REMOVED:
        h, _, c = row(name)
        del lines[h:c + 1]
    out = '\n'.join(lines)
    for name in REMOVED:
        assert f'"FOC:{name}"' not in out, f'title.txt: something still points at {name}'
    return out


def main():
    raw, data_start, names_off, entries = read_big(SRC)
    before = [dict(e) for e in entries]
    title = next(e for e in entries if e['name'] == 'title.txt')
    text = decompress_entry(title['stored'])
    assert len(text) == title['size2'], 'title.txt: not the size its archive entry says'
    data = rewrite_title(text.decode('ascii')).encode('ascii')
    # Two chunks, like the shipped entry: the text is still over 32 KB.
    title['stored'] = lzx_encode_stream(data, multi_chunk=True)
    verify_fake_lzx(title['stored'], data)
    title['size2'] = len(data)

    write_big(DST, raw, data_start, names_off, entries, align=4)
    out = bytearray(open(DST, 'rb').read())
    built = len(out)
    if built > len(raw):
        os.remove(DST)
        sys.exit(f'GATE FAILED: {built} bytes does not fit the shipped {len(raw)} that '
                 f'layout.bin pins')
    out += b'\0' * (len(raw) - built)
    struct.pack_into('<I', out, 8, len(out))            # total_size == file size
    open(DST, 'wb').write(bytes(out))

    # Read it back the way the runtime will: only title.txt may differ.
    raw2, _, _, after = read_big(DST)
    assert len(raw2) == len(raw) and len(after) == len(before)
    for a, b in zip(before, after):
        want = title['stored'] if a['name'] == 'title.txt' else a['stored']
        assert b['name'] == a['name'] and b['hash'] == a['hash'] and b['stored'] == want, \
            f'{DST}: repack failed on {a["name"]}'
    print(f'wrote {DST} ({len(raw2)} bytes, {built} before padding; title.txt '
          f'{len(text)} -> {len(data)} bytes, {len(title["stored"])} compressed)')


if __name__ == '__main__':
    main()
