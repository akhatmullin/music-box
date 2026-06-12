#!/usr/bin/env python3
"""
check_midi.py — Music Box MIDI validation tool.

Usage:
  python3 tools/check_midi.py                  # check all files in midi/
  python3 tools/check_midi.py path/to/file.mid  # check specific files
  python3 tools/check_midi.py --strict ...      # exit 1 on any error (for CI / hooks)

As a git pre-commit hook, install once:
  ln -s ../../tools/pre-commit-hook.sh .git/hooks/pre-commit
"""

import struct
import sys
import os
import glob
import collections
import argparse

# ---------------------------------------------------------------------------
# GM program → family name
# ---------------------------------------------------------------------------

_GM_FAMILIES = [
    (0,   'Piano'),         (8,   'Chromatic Perc'),
    (16,  'Organ'),         (24,  'Guitar'),
    (32,  'Bass'),          (40,  'Strings'),
    (48,  'Ensemble'),      (56,  'Brass'),
    (64,  'Reed'),          (72,  'Pipe/Flute'),
    (80,  'Synth Lead'),    (88,  'Synth Pad'),
    (96,  'Synth FX'),      (104, 'Ethnic'),
    (112, 'Percussive'),    (120, 'SFX'),
]

_FM_PATCH = [
    (0,   'kPiano'),        (8,   'kBells'),
    (16,  'kOrgan'),        (24,  'kGuitar'),
    (32,  'kBass'),         (40,  'kStrings'),
    (48,  'kChoir'),        (56,  'kBrass'),
    (64,  'kReed'),         (72,  'kFlute'),
    (80,  'kLead'),         (88,  'kPad'),
    (96,  'kSFX'),          (104, 'kEthnic'),
    (112, 'kPerc'),         (120, 'kSFX'),
]

def _lookup(table, prog):
    result = table[0][1]
    for start, name in table:
        if prog >= start:
            result = name
    return result

def gm_family(prog): return _lookup(_GM_FAMILIES, prog)
def fm_patch(prog):  return _lookup(_FM_PATCH,     prog)

# ---------------------------------------------------------------------------
# Variable-length quantity
# ---------------------------------------------------------------------------

def _read_vlq(data, pos):
    val = 0
    for _ in range(4):
        if pos >= len(data):
            raise ValueError('Truncated VLQ')
        b = data[pos]; pos += 1
        val = (val << 7) | (b & 0x7F)
        if not (b & 0x80):
            return val, pos
    raise ValueError('VLQ too long')

# ---------------------------------------------------------------------------
# MIDI file inspector
# ---------------------------------------------------------------------------

class MidiInfo:
    def __init__(self):
        self.format   = 0
        self.tracks   = 0
        self.division = 0
        self.channels = {}   # ch -> {'programs': set, 'vol': int, 'pan': int, 'notes': int}
        self.errors   = []
        self.warnings = []
        self.riff_wrapped = False


def _ensure_ch(info, ch):
    if ch not in info.channels:
        # 'muted_notes' counts note-ons fired while CC7==0. The player applies
        # CC7 live every render block (not latched at note-on), so such a note
        # becomes audible the moment CC7 rises again — it only loses its attack
        # transient. 'unmuted_after' records whether CC7 ever returned above 0,
        # which is what separates a cosmetic fade-in from a truly silent note.
        info.channels[ch] = {'programs': set(), 'vol': 100, 'pan': 64,
                             'notes': 0, 'muted_notes': 0,
                             'unmuted_after_mute': False, 'expression': False}


def _parse_track(data, start, end, info):
    pos = start
    tick = 0
    running = 0

    while pos < end:
        try:
            dt, pos = _read_vlq(data, pos)
        except ValueError as e:
            info.errors.append(f'VLQ error: {e}')
            return
        tick += dt

        if pos >= end:
            break
        b = data[pos]

        if b == 0xFF:                          # meta event
            pos += 1
            if pos >= end:
                info.errors.append('Truncated meta type')
                return
            pos += 1                           # skip meta type
            try:
                mlen, pos = _read_vlq(data, pos)
            except ValueError as e:
                info.errors.append(f'Meta VLQ: {e}')
                return
            pos += mlen
            running = 0
            continue

        if b in (0xF0, 0xF7):                 # sysex
            pos += 1
            try:
                slen, pos = _read_vlq(data, pos)
            except ValueError as e:
                info.errors.append(f'SysEx VLQ: {e}')
                return
            pos += slen
            running = 0
            continue

        if b & 0x80:
            status = b; running = b; pos += 1
        else:
            status = running

        if not status:
            info.errors.append(f'No running status at tick {tick}')
            return

        cmd = (status >> 4) & 0x0F
        ch  =  status       & 0x0F

        def rd():
            nonlocal pos
            if pos >= end:
                raise ValueError('Truncated event')
            v = data[pos]; pos += 1
            return v

        try:
            if cmd in (0x8, 0x9):
                note = rd(); vel = rd()
                if cmd == 0x9 and vel > 0 and ch != 9:
                    _ensure_ch(info, ch)
                    info.channels[ch]['notes'] += 1
                    if info.channels[ch]['vol'] == 0:
                        info.channels[ch]['muted_notes'] += 1
            elif cmd == 0xA:
                rd(); rd()
            elif cmd == 0xB:
                cc = rd(); val = rd()
                _ensure_ch(info, ch)
                if cc == 7:
                    info.channels[ch]['vol'] = val
                    if val > 0 and info.channels[ch]['muted_notes'] > 0:
                        info.channels[ch]['unmuted_after_mute'] = True
                elif cc == 10:
                    info.channels[ch]['pan'] = val
                elif cc == 11:
                    info.channels[ch]['expression'] = True
                elif cc in (120, 123):
                    pass  # all-notes-off, expected
            elif cmd == 0xC:
                prog = rd()
                _ensure_ch(info, ch)
                info.channels[ch]['programs'].add(prog)
            elif cmd == 0xD:
                rd()
            elif cmd == 0xE:
                rd(); rd()
            else:
                info.errors.append(f'Unknown cmd {cmd:#x} at tick {tick}')
                return
        except ValueError as e:
            info.errors.append(str(e))
            return


def inspect(path):
    info = MidiInfo()
    try:
        with open(path, 'rb') as f:
            raw = f.read()
    except OSError as e:
        info.errors.append(str(e))
        return info

    data = raw

    # RIFF-MIDI wrapper detection
    if (len(data) >= 20
            and data[0:4] == b'RIFF'
            and data[8:12] == b'RMID'
            and data[12:16] == b'data'):
        data = data[20:]
        info.riff_wrapped = True

    if len(data) < 14 or data[0:4] != b'MThd':
        info.errors.append('Not a valid MIDI file (missing MThd header)')
        return info

    hdr_len   = struct.unpack_from('>I', data, 4)[0]
    info.format   = struct.unpack_from('>H', data, 8)[0]
    num_tracks    = struct.unpack_from('>H', data, 10)[0]
    info.division = struct.unpack_from('>H', data, 12)[0]
    info.tracks   = num_tracks

    if info.division & 0x8000:
        info.errors.append('SMPTE timecode not supported by player')
        return info

    if info.format not in (0, 1):
        info.warnings.append(f'MIDI format {info.format} — only 0 and 1 are tested')

    pos = 8 + hdr_len  # skip to first track (header length field includes format/ntrk/div)
    for t in range(num_tracks):
        if pos + 8 > len(data) or data[pos:pos+4] != b'MTrk':
            info.errors.append(f'Expected MTrk at offset {pos} (track {t})')
            break
        tlen  = struct.unpack_from('>I', data, pos + 4)[0]
        start = pos + 8
        end   = start + tlen
        if end > len(data):
            info.errors.append(f'Track {t} overflows file')
            break
        _parse_track(data, start, end, info)
        pos = end

    return info

# ---------------------------------------------------------------------------
# Reporting
# ---------------------------------------------------------------------------

RESET  = '\033[0m'
BOLD   = '\033[1m'
RED    = '\033[31m'
YELLOW = '\033[33m'
GREEN  = '\033[32m'
CYAN   = '\033[36m'
DIM    = '\033[2m'

def _color(text, code): return f'{code}{text}{RESET}'

def report(path, info, midi_root):
    rel = os.path.relpath(path, midi_root) if midi_root else path
    status = (_color('FAIL', RED) if info.errors
              else _color('WARN', YELLOW) if info.warnings
              else _color('OK',   GREEN))

    print(f'\n  {BOLD}{rel}{RESET}  [{status}]')
    if info.riff_wrapped:
        print(f'    {DIM}(RIFF-MIDI wrapper detected and handled){RESET}')
    if info.errors:
        for e in info.errors:
            print(f'    {_color("ERROR", RED)}: {e}')
        return

    print(f'    {DIM}Format {info.format}  |  '
          f'{info.tracks} tracks  |  '
          f'division {info.division} ticks/beat{RESET}')

    melodic = {ch: v for ch, v in info.channels.items() if ch != 9}
    if not melodic:
        info.warnings.append('No melodic note events found — file may be empty or drums-only')

    for ch in sorted(melodic):
        c      = info.channels[ch]
        progs  = sorted(c['programs'])
        vol    = c['vol']
        pan    = c['pan']
        notes  = c['notes']
        muted  = c['muted_notes']

        if progs:
            prog_str = ', '.join(
                f'{p} {DIM}({gm_family(p)} → {fm_patch(p)}){RESET}'
                for p in progs)
        else:
            prog_str = f'0 {DIM}(Piano → kPiano, default){RESET}'

        # A muted note is only truly lost if CC7 never rises again afterwards;
        # otherwise the live-applied volume brings it back (minus its attack).
        recovered = c['unmuted_after_mute'] and vol > 0
        expr_tag  = f' {_color("[expr]", CYAN)}' if c['expression'] else ''

        vol_flag = f' {_color("← SILENT (final vol=0)", RED)}' if vol == 0 else (
                   f' {_color("← QUIET", YELLOW)}' if vol < 30 else '')
        if muted > 0 and not recovered:
            mute_flag = f' {_color(f"← {muted} notes inaudible (CC7=0, never restored)", YELLOW)}'
        elif muted > 0:
            mute_flag = f' {_color(f"({muted} fade-in notes start at CC7=0)", DIM)}'
        else:
            mute_flag = ''

        print(f'    ch{ch:2d}  vol={vol:>3}  pan={pan:>3}  notes={notes:>4}  '
              f'prog={prog_str}{expr_tag}{vol_flag}{mute_flag}')

        if vol == 0:
            info.warnings.append(f'ch{ch}: final CC7=0, channel will be permanently silent')
        if muted > 0 and not recovered:
            info.warnings.append(f'ch{ch}: {muted} note(s) fired while CC7=0 and never restored — inaudible')

    for w in info.warnings:
        print(f'    {_color("WARN", YELLOW)}: {w}')

# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser(description='Validate Music Box MIDI files')
    ap.add_argument('files', nargs='*', help='MIDI files to check (default: all in midi/)')
    ap.add_argument('--strict', action='store_true',
                    help='Exit with code 1 if any file has errors (for CI / pre-commit)')
    args = ap.parse_args()

    script_dir = os.path.dirname(os.path.abspath(__file__))
    midi_root  = os.path.join(os.path.dirname(script_dir), 'midi')

    if args.files:
        paths = args.files
    else:
        paths = sorted(glob.glob(os.path.join(midi_root, '**', '*.mid'), recursive=True))

    if not paths:
        print('No MIDI files found.')
        sys.exit(0)

    print(f'\n{BOLD}Music Box — MIDI check ({len(paths)} file{"s" if len(paths) != 1 else ""}){RESET}')

    total_errors = 0
    total_warns  = 0
    for path in paths:
        info = inspect(path)
        report(path, info, midi_root)
        total_errors += len(info.errors)
        total_warns  += len(info.warnings)

    print(f'\n  {BOLD}Summary:{RESET} '
          f'{_color(f"{total_errors} error(s)", RED if total_errors else DIM)}  '
          f'{_color(f"{total_warns} warning(s)", YELLOW if total_warns else DIM)}\n')

    if args.strict and total_errors > 0:
        sys.exit(1)

if __name__ == '__main__':
    main()
