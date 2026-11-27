"""Direct test of the no-recoil writer.

Writes a fake recoil value (pitchvel = 40) into player1 and measures what is
left after ~120 ms:
  no-recoil ON  -> the feature rewrites 0 every frame, so ~0 remains
  no-recoil OFF -> the game only decays it, so a non-zero value remains
F5 toggles the feature (handled by the DLL).
"""
import ctypes
import struct
import sys
import time

sys.path.insert(0, r"C:\Users\PC\Desktop\mod\any_game_dumper")
import winmem  # noqa: E402

LOCAL_PLAYER = 0x17E0A8
OFF_PITCHVEL = 0x40
VK_F5 = 0x74
user32 = ctypes.windll.user32


def tap_f5():
    user32.keybd_event(VK_F5, 0, 0, 0)
    time.sleep(0.05)
    user32.keybd_event(VK_F5, 0, 2, 0)
    time.sleep(0.4)


def main():
    pid, _ = winmem.find_process(["ac_client.exe"])
    if not pid:
        print("game not running")
        return 1
    p = winmem.Process(pid, access=winmem.PROCESS_RW)
    base = p.module("ac_client.exe").base
    player = p.read_ptr(base + LOCAL_PLAYER)
    if not player:
        print("player1 is null")
        return 1

    def read():
        return struct.unpack_from("<f", p.read(player + OFF_PITCHVEL, 4))[0]

    def write(v):
        p.write(player + OFF_PITCHVEL, struct.pack("<f", v))

    def trial(label):
        write(40.0)
        time.sleep(0.12)
        left = read()
        print("%-14s wrote 40.0 -> after 120 ms: %8.3f  %s" %
              (label, left, "ZEROED" if abs(left) < 0.01 else "still there"))
        write(0.0)
        time.sleep(0.1)
        return left

    trial("norecoil ON")
    trial("norecoil ON")          # twice: the writer must win every time
    tap_f5()
    trial("norecoil OFF")
    tap_f5()
    trial("norecoil ON again")
    p.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
