#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
#
# A pointer and a keyboard for run.sh's Wayland screen (the user,
# 2026-12-12: "Testa no wayland"), held open for the whole tour. Sway on its
# headless backend has no input devices, so its seat gives the app no
# pointer and no keyboard; wlrctl and wtype make a virtual one, send their
# event and close it at once, before the app has bound it, and the event is
# lost. This client speaks the Wayland wire protocol over the compositor's
# socket by itself (no library), makes one wlr virtual pointer and one
# virtual keyboard, and keeps them while it reads commands, one per line,
# from its standard input:
#
#   move <x> <y>   the pointer to x y, in the screen's pixels
#   down | up      the left button
#   key <name>     a key pressed and released: Back, Escape, Return…
#   type <text>    the text's characters, on the US layout
#
#   .github/x11/wlinput.py <keymap file>   (xkbcli compile-keymap's output)
#
# Its environment names the screen (XDG_RUNTIME_DIR, WAYLAND_DISPLAY) and
# its size (WLINPUT_SIZE, 720x1604).
import array
import os
import socket
import struct
import sys
import time

# Linux's input event codes (linux/input-event-codes.h).
BTN_LEFT = 0x110
KEYS = {
    "Back": 158,  # KEY_BACK: XF86Back in xkb, Qt's Key_Back.
    "Escape": 1,
    "Return": 28,
    "BackSpace": 14,
    "Tab": 15,
    "space": 57,
    "Left": 105,
    "Right": 106,
    "Up": 103,
    "Down": 108,
}
SHIFT = 42
# The US layout's characters: each one's key code, and whether it needs Shift.
ROWS = [
    ("1234567890-=", 2), ("qwertyuiop[]", 16), ("asdfghjkl;'", 30),
    ("zxcvbnm,./", 44),
]
SHIFTED = [
    ("!@#$%^&*()_+", 2), ("QWERTYUIOP{}", 16), ('ASDFGHJKL:"', 30),
    ("ZXCVBNM<>?", 44),
]
CHARS = {" ": (57, False), "`": (41, False), "~": (41, True),
         "\\": (43, False), "|": (43, True)}
for row, first in ROWS:
    for i, c in enumerate(row):
        CHARS[c] = (first + i, False)
for row, first in SHIFTED:
    for i, c in enumerate(row):
        CHARS[c] = (first + i, True)


class Wire:
    """The client's end of one Wayland connection."""

    def __init__(self):
        path = os.path.join(os.environ["XDG_RUNTIME_DIR"],
                            os.environ.get("WAYLAND_DISPLAY", "wayland-0"))
        self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.sock.connect(path)
        self.next_id = 2  # 1 is wl_display.
        self.buffer = b""

    def new_id(self):
        self.next_id += 1
        return self.next_id - 1

    def send(self, obj, opcode, args=b"", fds=()):
        """One request: its object, its opcode and its encoded arguments."""
        head = struct.pack("<II", obj, ((8 + len(args)) << 16) | opcode)
        if fds:
            self.sock.sendmsg([head + args], [(
                socket.SOL_SOCKET, socket.SCM_RIGHTS, array.array("i", fds))])
        else:
            self.sock.sendall(head + args)

    @staticmethod
    def string(text):
        data = text.encode() + b"\0"
        return struct.pack("<I", len(data)) + data + b"\0" * (-len(data) % 4)

    def events(self):
        """The events that have come, as (object, opcode, arguments)."""
        self.buffer += self.sock.recv(65536)
        while len(self.buffer) >= 8:
            obj, word = struct.unpack_from("<II", self.buffer)
            size = word >> 16
            if len(self.buffer) < size:
                break
            yield obj, word & 0xFFFF, self.buffer[8:size]
            self.buffer = self.buffer[size:]

    def roundtrip(self, on_event):
        """Every event up to a wl_display.sync's done, each to on_event."""
        callback = self.new_id()
        self.send(1, 0, struct.pack("<I", callback))
        while True:
            for obj, opcode, args in self.events():
                if obj == callback:
                    return
                if obj == 1 and opcode == 0:  # wl_display.error
                    code = struct.unpack_from("<II", args)[1]
                    raise SystemExit(f"wlinput: Wayland error {code}: {args[12:]!r}")
                on_event(obj, opcode, args)


def main():
    keymap = open(sys.argv[1], "rb").read() + b"\0"
    width, height = (int(n) for n in
                     os.environ.get("WLINPUT_SIZE", "720x1604").split("x"))
    wire = Wire()
    registry = wire.new_id()
    wire.send(1, 1, struct.pack("<I", registry))  # wl_display.get_registry
    globals_ = {}

    def on_global(obj, opcode, args):
        if obj == registry and opcode == 0:
            name, length = struct.unpack_from("<II", args)
            interface = args[8:8 + length - 1].decode()
            version = struct.unpack_from("<I", args, 8 + length + (-length % 4))[0]
            globals_[interface] = (name, version)

    wire.roundtrip(on_global)

    def bind(interface, version):
        if interface not in globals_:
            raise SystemExit(f"wlinput: the compositor has no {interface}")
        name, offered = globals_[interface]
        obj = wire.new_id()
        wire.send(registry, 0, struct.pack("<I", name) + Wire.string(interface)
                  + struct.pack("<II", min(version, offered), obj))
        return obj

    seat = bind("wl_seat", 1)
    pointers = bind("zwlr_virtual_pointer_manager_v1", 1)
    keyboards = bind("zwp_virtual_keyboard_manager_v1", 1)
    pointer = wire.new_id()
    wire.send(pointers, 0, struct.pack("<II", seat, pointer))
    keyboard = wire.new_id()
    wire.send(keyboards, 0, struct.pack("<II", seat, keyboard))
    # The keymap goes as a file descriptor (format 1, xkb v1).
    fd = os.memfd_create("keymap")
    os.write(fd, keymap)
    wire.send(keyboard, 0, struct.pack("<I", 1) + struct.pack("<I", len(keymap)),
              fds=(fd,))
    # wl_message's fd argument takes no room in the body: format, then size.
    wire.roundtrip(lambda *_: None)

    start = time.monotonic()

    def now():
        return int((time.monotonic() - start) * 1000) & 0xFFFFFFFF

    def frame():
        wire.send(pointer, 4)

    def key(code, pressed):
        wire.send(keyboard, 1, struct.pack("<III", now(), code, int(pressed)))

    def tap_key(code, shift=False):
        if shift:
            key(SHIFT, True)
            wire.send(keyboard, 2, struct.pack("<IIII", 1, 0, 0, 0))
        key(code, True)
        key(code, False)
        if shift:
            key(SHIFT, False)
            wire.send(keyboard, 2, struct.pack("<IIII", 0, 0, 0, 0))

    print("ready", flush=True)
    for line in sys.stdin:
        word, _, rest = line.rstrip("\n").partition(" ")
        if word == "move":
            x, y = (int(float(n)) for n in rest.split())
            wire.send(pointer, 1, struct.pack("<IIIII", now(), x, y, width, height))
            frame()
        elif word in ("down", "up"):
            wire.send(pointer, 2, struct.pack("<III", now(), BTN_LEFT, int(word == "down")))
            frame()
        elif word == "key":
            tap_key(KEYS[rest])
        elif word == "type":
            for c in rest:
                code, shift = CHARS[c]
                tap_key(code, shift)
                time.sleep(0.05)
        else:
            print(f"wlinput: unknown command {line!r}", file=sys.stderr)
            continue
        wire.roundtrip(lambda *_: None)
        print("ok", flush=True)


if __name__ == "__main__":
    main()
