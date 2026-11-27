"""A/B test for the no-recoil feature.

Phase 1: no-recoil ON  -> fire 1 s, sample player1->pitchvel (0x40) and pitch.
Phase 2: press F5 (OFF) -> fire 1 s, sample again.
Phase 3: press F5 again so the feature is back on.

Run with the game focused, alive, and holding a weapon with ammo.
"""
import ctypes
import struct
import sys
import time

sys.path.insert(0, r"C:\Users\PC\Desktop\mod\any_game_dumper")
import winmem  # noqa: E402

LOCAL_PLAYER = 0x17E0A8
OFF_MAG = 0x140
OFF_PITCH = 0x38
OFF_PITCHVEL = 0x40
OFF_HEALTH = 0xEC
VK_F5 = 0x74

user32 = ctypes.windll.user32


def tap_f5():
    user32.keybd_event(VK_F5, 0, 0, 0)
    time.sleep(0.05)
    user32.keybd_event(VK_F5, 0, 2, 0)
    time.sleep(0.3)


def main():
    pid, _ = winmem.find_process(["ac_client.exe"])
    if not pid:
        print("game not running")
        return 1
    p = winmem.Process(pid)
    base = p.module("ac_client.exe").base
    player = p.read_ptr(base + LOCAL_PLAYER)
    if not player:
        print("player1 is null")
        return 1

    def f32(off):
        return struct.unpack_from("<f", p.read(player + off, 4))[0]

    def i32(off):
        return struct.unpack_from("<i", p.read(player + off, 4))[0]

    print("player1=0x%X hp=%d mag=%d" % (player, i32(OFF_HEALTH), i32(OFF_MAG)))
    if i32(OFF_HEALTH) <= 0:
        print("local player is dead / spectating - start a round first")
        return 1

    def phase(label, seconds=1.0):
        shots = []
        user32.mouse_event(0x0002, 0, 0, 0, 0)
        try:
            end = time.time() + seconds
            while time.time() < end:
                shots.append((f32(OFF_PITCHVEL), f32(OFF_PITCH)))
                time.sleep(0.02)
        finally:
            user32.mouse_event(0x0004, 0, 0, 0, 0)
        pv = [s[0] for s in shots]
        pt = [s[1] for s in shots]
        print("%-14s pitchvel min=%7.3f max=%7.3f | pitch min=%7.3f max=%7.3f "
              "delta=%6.3f" % (label, min(pv), max(pv), min(pt), max(pt),
                               max(pt) - min(pt)))
        return max(abs(v) for v in pv), max(pt) - min(pt)

    time.sleep(0.3)
    mag0 = i32(OFF_MAG)
    phase("norecoil ON")
    mag1 = i32(OFF_MAG)
    print("  mag %d -> %d" % (mag0, mag1))

    tap_f5()
    mag2 = i32(OFF_MAG)
    phase("norecoil OFF")
    mag3 = i32(OFF_MAG)
    print("  mag %d -> %d" % (mag2, mag3))

    tap_f5()
    print("norecoil toggled back ON")
    p.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
