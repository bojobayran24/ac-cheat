"""Hold the trigger for ~1 s and diff every float inside playerent.

Run with the game focused and inside a match. Prints one line per float field
that moved, with its baseline / min / max, so the spread/recoil field can be
identified and zeroed by the no-recoil feature.
"""
import ctypes
import math
import struct
import sys
import time

sys.path.insert(0, r"C:\Users\PC\Desktop\mod\any_game_dumper")
import winmem  # noqa: E402

SPAN = 0x360
LOCAL_PLAYER = 0x17E0A8
AMMO = 0x140

user32 = ctypes.windll.user32
MOUSEEVENTF_LEFTDOWN = 0x0002
MOUSEEVENTF_LEFTUP = 0x0004


def main():
    pid, _ = winmem.find_process(["ac_client.exe"])
    if not pid:
        print("game not running")
        return 1
    p = winmem.Process(pid)
    base = p.module("ac_client.exe").base
    player = p.read_ptr(base + LOCAL_PLAYER)
    if not player:
        print("player1 is null (menu?)")
        return 1

    print("player1 = 0x%X" % player)

    def snap():
        return p.read(player, SPAN)

    def as_floats(blob):
        return [
            struct.unpack_from("<f", blob, o)[0] for o in range(0, SPAN - 3, 4)
        ]

    def ammo():
        return struct.unpack_from("<i", snap(), AMMO)[0]

    baseline_blob = snap()
    baseline = as_floats(baseline_blob)
    ammo_before = ammo()
    print("ammo before = %d" % ammo_before)

    samples = []
    user32.mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0)
    try:
        for _ in range(25):
            time.sleep(0.04)
            samples.append(as_floats(snap()))
    finally:
        user32.mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0)

    ammo_after = ammo()
    print("ammo after  = %d (fired %d)" % (ammo_after, ammo_before - ammo_after))

    for _ in range(25):
        time.sleep(0.04)
        samples.append(as_floats(snap()))

    print("\noffset   base      min       max       delta")
    for idx in range(len(baseline)):
        values = [s[idx] for s in samples]
        if not all(math.isfinite(v) for v in values):
            continue
        lo, hi = min(values), max(values)
        if abs(hi - lo) < 0.02:
            continue
        b = baseline[idx]
        print("0x%03X  %9.3f %9.3f %9.3f %9.3f" %
              (idx * 4, b if math.isfinite(b) else 0.0, lo, hi, hi - lo))
    p.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
