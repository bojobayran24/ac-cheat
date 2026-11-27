"""Verify the aimbot lock.

Enables the aimbot if the log says it is off, holds the aim key (Left Ctrl) for
~2.5 s, samples yaw/pitch, then restores the previous toggle state.

A working lock shows the per-sample delta shrinking (smooth mode) or turning
zero in one step (snap mode).
"""
import ctypes
import re
import struct
import sys
import time

sys.path.insert(0, r"C:\Users\PC\Desktop\mod\any_game_dumper")
import winmem  # noqa: E402

LOG = r"C:\Users\PC\Desktop\mod\ac_cheat\build\ac_cheat.log"
LOCAL_PLAYER = 0x17E0A8
OFF_YAW = 0x34
OFF_PITCH = 0x38
OFF_HEALTH = 0xEC
VK_F2 = 0x71
VK_LCONTROL = 0xA2
user32 = ctypes.windll.user32


def tap(vk):
    user32.keybd_event(vk, 0, 0, 0)
    time.sleep(0.06)
    user32.keybd_event(vk, 0, 2, 0)
    time.sleep(0.35)


def aimbot_state():
    try:
        text = open(LOG, "r", errors="replace").read()
    except OSError:
        return None
    hits = re.findall(r"aimbot: (on|off)", text)
    return hits[-1] if hits else "off"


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

    hp = struct.unpack_from("<i", p.read(player + OFF_HEALTH, 4))[0]
    print("hp = %d" % hp)

    state = aimbot_state()
    print("aimbot was %s" % state)
    if state != "on":
        tap(VK_F2)
        print("aimbot enabled for the test")

    def angles():
        yaw = struct.unpack_from("<f", p.read(player + OFF_YAW, 4))[0]
        pitch = struct.unpack_from("<f", p.read(player + OFF_PITCH, 4))[0]
        return yaw, pitch

    samples = []
    user32.keybd_event(VK_LCONTROL, 0, 0, 0)
    try:
        for _ in range(50):
            samples.append(angles())
            time.sleep(0.05)
    finally:
        user32.keybd_event(VK_LCONTROL, 0, 2, 0)

    if state != "on":
        tap(VK_F2)
        print("aimbot restored to off")

    print("\n  n     yaw      pitch   dyaw    dpitch")
    prev = None
    for i in range(0, len(samples), 4):
        yaw, pitch = samples[i]
        if prev is None:
            print("%3d %9.3f %9.3f" % (i, yaw, pitch))
        else:
            print("%3d %9.3f %9.3f %7.3f %8.3f" %
                  (i, yaw, pitch, yaw - prev[0], pitch - prev[1]))
        prev = (yaw, pitch)

    first, last = samples[0], samples[-1]
    print("\nnet movement: dyaw %.2f  dpitch %.2f" %
          (last[0] - first[0], last[1] - first[1]))
    p.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
