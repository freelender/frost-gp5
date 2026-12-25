"""Make the pedal screen captures for docs/Pedal Screens.md from the firmware's own drawing code.

Builds the controller code for the PC (tools/doc_screens_host.c), drives it with the real gestures (PARA turn and
press, footswitch), checks that each capture shows the screen it should, and writes assets/docs/screen-*.png (4x, with
a 12 px border, like the other pedal pictures). Needs a C compiler (tools/host.py) and Node.js (the website's store
code writes the preset name and the setlist).

    python tools/doc_screens.py
"""
import ctypes as ct
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / 'tools'), str(ROOT / 'tests')]
from host import build   # noqa: E402
import settings_nav as N   # noqa: E402

OUT = ROOT / 'assets' / 'docs'
SCALE, EDGE, EDGE_RGB = 4, 12, (6, 12, 24)
CHAIN, PARAMETERS, VALUE, PRESETS, TYPE_CATEGORY, TYPE_MODEL, SETTINGS, SETTINGS_VALUE = 0, 1, 2, 3, 7, 8, 9, 10
PRESET_HOME, STOMP, TUNER, SETLIST_HOME = 12, 13, 14, 15
ROW_POSITION, ROW_REMOVE, ROW_BACK, ROW_CTL, ROW_ACTIVE = 3, 4, 5, 7, 8
# SQUASH COMP, GOLD HORSE, ORANGE BOX, US DELUXE, IR, PHASE, TAPE ECHO, SPACE REVERB, OCTAVE
SHOWCASE = [29, 11, 14, 45, 3, 21, 42, 19, 28]


def png(path, rgb):
    w, h = 160 * SCALE + 2 * EDGE, 80 * SCALE + 2 * EDGE
    rows = []
    for y in range(h):
        row = bytearray(b'\0')
        sy = (y - EDGE) // SCALE
        for x in range(w):
            sx = (x - EDGE) // SCALE
            row += bytes(rgb[sy * 160 + sx] if 0 <= y - EDGE < 80 * SCALE and 0 <= x - EDGE < 160 * SCALE else EDGE_RGB)
        rows.append(bytes(row))
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
                     chunk(b'IDAT', zlib.compress(b''.join(rows), 9)) + chunk(b'IEND', b''))


def main():
    lib = ROOT / ('build/doc_screens.dll' if os.name == 'nt' else 'build/doc_screens.so')
    c = ct.CDLL(str(build(lib, ROOT / 'tools/doc_screens_host.c', includes=[ROOT / 'tests/stubs'])))
    c.ge_turn.argtypes = [ct.c_int]
    c.ge_dsp_percent.argtypes = [ct.c_uint]
    c.ge_host.argtypes = [ct.POINTER(ct.c_uint8), ct.c_uint, ct.POINTER(ct.c_uint8)]
    OUT.mkdir(parents=True, exist_ok=True)

    def settle():
        stable = 0
        for _ in range(500):
            c.ge_pump(1); c.ge_tick_draw()
            stable = stable + 1 if c.ge_ready() else 0
            if stable >= 6:
                return

    def dsp(percent):   # the pedal reports its DSP load all the time; the meter takes a new value every 2.5 s
        for _ in range(2):
            c.ge_dsp_percent(percent); c.ge_pump(130)

    def host(q):
        a = (ct.c_uint8 * len(q))(*q); o = (ct.c_uint8 * 100)(); n = c.ge_host(a, len(q), o)
        return bytes(o[:n]) if n else None

    def js(*ops):   # the website's store code (tests/js/store_proxy.mjs) talking to the simulated pedal
        p = subprocess.Popen(['node', str(ROOT / 'tests/js/store_proxy.mjs'), json.dumps(ops)], stdin=subprocess.PIPE,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        while True:
            line = p.stdout.readline()
            if not line:
                raise SystemExit('store proxy ended early: ' + p.stderr.read())
            m = json.loads(line)
            if 'done' in m:
                p.stdin.close(); p.wait(10); c.ge_advance(2500); return m['done']
            r = host(bytes.fromhex(m['q'])); p.stdin.write(json.dumps({'r': r.hex() if r is not None else None}) + '\n'); p.stdin.flush()

    made = []

    def shot(name, want, timed=False):
        if timed:   # a popup that closes by itself: draw now, without the settling time
            for _ in range(3):
                c.ge_tick_draw()
        else:
            settle(); dsp(42); settle()
        assert c.ge_view() == want, (name, c.ge_view(), want)
        c.ge_paint()
        rgb = []
        for i in range(160 * 80):
            v = c.ge_pixel(i)
            rgb.append((((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31))
        png(OUT / f'screen-{name}.png', rgb); made.append(name)

    def select(slot):
        for _ in range(12):
            if c.ge_view() == CHAIN and c.ge_selected() == slot:
                return
            c.ge_turn(1)
        raise SystemExit(f'block {slot} not reached')

    def to_list():
        order = [c.ge_order(i) for i in range(9)]
        c.ge_turn(-(order.index(c.ge_selected()) + 1))

    def row(kind):
        for _ in range(40):
            c.ge_turn(1)
            if c.ge_row_kind(c.ge_parameter()) == kind:
                return
        raise SystemExit(f'row {kind} not found')

    # a nine-block chain through the website's protocol (7E 17 type, 7E 16 on/off); ORANGE BOX and TAPE ECHO off
    c.ge_init(); settle()
    for s, t in enumerate(SHOWCASE):
        host(bytes([0x7e, 0x17, s, t])); settle()
    for s in range(9):
        host(bytes([0x7e, 0x16, s, 0 if s in (2, 6) else 1])); settle()
    for i in range(3):
        c.ge_flash_save(i); settle()
    c.ge_flash_save(6); settle(); js(['rename', 6, 'Blues Breakup']); settle()

    # home: the chain in its three sizes, the LIST screen, STOMP
    select(1); shot('chain-medium', CHAIN)
    c.ge_chain_size_set(0); shot('chain-small', CHAIN)
    c.ge_chain_size_set(2); shot('chain-large', CHAIN)
    c.ge_chain_size_set(1)
    to_list(); shot('list-preset', PRESET_HOME)
    c.ge_press(); shot('preset-list', PRESETS); c.ge_foot(); settle()
    c.ge_turn(1); select(1)
    c.ge_force_view(STOMP); shot('stomp', STOMP); c.ge_force_view(CHAIN)

    # the block menu of GOLD HORSE
    select(1); c.ge_press(); shot('block-effect', PARAMETERS)
    c.ge_turn(1); shot('block-knob', PARAMETERS)
    c.ge_press(); c.ge_turn(4); shot('block-value', VALUE); c.ge_press()
    row(ROW_POSITION); shot('block-position', PARAMETERS)
    row(ROW_REMOVE)
    c.ge_press(); shot('block-remove-sure', VALUE); c.ge_foot()
    row(ROW_CTL)
    row(ROW_ACTIVE); shot('block-power', PARAMETERS)
    row(ROW_BACK); shot('block-back', PARAMETERS)
    c.ge_turn(1); c.ge_press(); shot('picker-model', TYPE_MODEL)   # one turn on from BACK: the effect again
    c.ge_foot(); shot('picker-category', TYPE_CATEGORY)
    c.ge_foot(); c.ge_foot(); settle()

    # switches: SPACE REVERB's MODE (a rotary selector) and TAIL (a slide toggle), on its second page
    select(7); c.ge_press(); c.ge_turn(1); c.ge_turn(3 - c.ge_parameter())
    c.ge_press(); c.ge_turn(2); shot('block-rotary', VALUE); c.ge_foot(); c.ge_foot(); settle()

    # GLOBAL SETTINGS
    c.ge_long_press(); shot('settings', SETTINGS)
    N.go_row(c, N.HOME); shot('settings-display', SETTINGS)
    N.go_row(c, N.LIST); c.ge_press(); shot('settings-list', SETTINGS_VALUE)
    c.ge_foot()
    N.go_row(c, N.TAP_TEMPO); shot('settings-tap-tempo', SETTINGS)
    N.go_row(c, N.FIRMWARE); shot('settings-system', SETTINGS)
    N.leave(c); settle()

    # TAP TEMPO ON: four footswitch taps at 120 BPM (500 ms apart) on TAPE ECHO, then with TAP TARGET GLOBAL
    def taps():
        for _ in range(4):
            c.ge_foot_edge(1, 460); c.ge_tick_draw(); c.ge_foot_edge(0, 40); c.ge_tick_draw()
        assert c.ge_tap_mode(), 'tap tempo popup not open'
    c.ge_tap_tempo(1); select(6)
    taps(); shot('tap-tempo', CHAIN, timed=True)
    c.ge_advance(2600); c.ge_tick_draw(); c.ge_tap_target(1)
    taps(); shot('tap-tempo-global', CHAIN, timed=True)
    c.ge_advance(2600); c.ge_tick_draw(); c.ge_tap_target(0); c.ge_tap_tempo(0); settle()

    # LARGE chain in CTL mode: one, two and three CTL blocks
    c.ge_chain_size_set(2); c.ge_ctl_mode_set(1)
    for mask, name in ((1 << 1, 'ctl-one'), ((1 << 1) | (1 << 6), 'ctl-two'), ((1 << 1) | (1 << 3) | (1 << 6), 'ctl-three')):
        c.ge_set_ctl_mask(mask); c.ge_turn(1)
        if c.ge_view() != CHAIN:
            c.ge_turn(1)
        shot(name, CHAIN)
    c.ge_ctl_mode_set(0); c.ge_set_ctl_mask(0); c.ge_chain_size_set(1)

    # the tuner (footswitch hold)
    select(1); c.ge_foot_hold(); shot('tuner', TUNER); c.ge_foot(); settle()

    # songs: a setlist written as the website does, LIST set to SETLIST
    js(['setPut', {'format': 'frost-setlist', 'version': 1, 'name': 'Friday gig', 'songs': [
        {'id': 3, 'name': 'Night Ride', 'parts': [{'name': 'Intro', 'preset': 0}, {'name': 'Solo', 'preset': 1}]},
        {'id': 7, 'name': 'Slow Burn', 'parts': [{'name': 'Verse', 'preset': 2}]}], 'order': [3, 7]}]); settle()
    c.ge_long_press(); N.go_row(c, N.LIST); c.ge_press(); c.ge_turn(1); c.ge_press(); N.leave(c); settle()
    to_list(); shot('list-song', SETLIST_HOME)
    c.ge_foot(); shot('list-song-part-2', SETLIST_HOME)
    c.ge_turn(1); shot('list-song-pick', SETLIST_HOME)
    c.ge_press(); shot('list-song-next', SETLIST_HOME)

    print('wrote', len(made), 'captures in', OUT)


if __name__ == '__main__':
    main()
