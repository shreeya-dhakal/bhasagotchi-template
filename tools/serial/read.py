#!/usr/bin/env python3
"""read — a serial reader that raises DTR.

Why this exists. On this board `arduino-cli monitor` opens the port
cleanly and then prints nothing, forever. The port is real: uploads go
through it. The sketch is real: it reaches Serial.printf. What is
missing is DTR.

macOS /dev/cu.* devices do not assert DTR when you open them - that is
the whole difference between cu and tty - and the ESP32-S3's
USB-Serial-JTAG peripheral holds its transmit side quiet until the host
raises it. So the host waits for data the device will not send until the
host says it is listening, and neither side ever moves. Raising DTR by
hand is the entire fix.

No pyserial: this is termios and one ioctl.

    ./tools/serial/read.py                 # read until Ctrl-C
    ./tools/serial/read.py --seconds 10    # read for ten seconds
"""

import argparse
import fcntl
import os
import struct
import sys
import termios
import time

TIOCM_DTR = 0x002
TIOCM_RTS = 0x004


def find_port():
    for name in sorted(os.listdir("/dev")):
        if name.startswith("cu.usbmodem"):
            return "/dev/" + name
    return None


def open_raw(path, baud_const):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    iflag, oflag, cflag, lflag, _, _, cc = termios.tcgetattr(fd)

    cflag |= termios.CLOCAL | termios.CREAD
    cflag &= ~termios.CSIZE
    cflag |= termios.CS8
    cflag &= ~(termios.PARENB | termios.CSTOPB)
    iflag = 0
    oflag = 0
    lflag = 0
    cc[termios.VMIN] = 0
    cc[termios.VTIME] = 1

    termios.tcsetattr(fd, termios.TCSANOW,
                      [iflag, oflag, cflag, lflag, baud_const, baud_const, cc])

    # The line that matters.
    fcntl.ioctl(fd, termios.TIOCMBIS, struct.pack("I", TIOCM_DTR | TIOCM_RTS))
    return fd


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--seconds", type=float,
                    help="stop after this long; default is until Ctrl-C")
    args = ap.parse_args()

    port = args.port or find_port()
    if not port:
        print("no /dev/cu.usbmodem* found - is the board plugged in?",
              file=sys.stderr)
        return 2

    baud_const = getattr(termios, "B%d" % args.baud, None)
    if baud_const is None:
        print("unsupported baud %d" % args.baud, file=sys.stderr)
        return 2

    fd = open_raw(port, baud_const)
    print("reading %s at %d, DTR raised" % (port, args.baud), file=sys.stderr)

    deadline = time.time() + args.seconds if args.seconds else None
    got = 0
    try:
        while deadline is None or time.time() < deadline:
            try:
                chunk = os.read(fd, 4096)
            except BlockingIOError:
                time.sleep(0.02)
                continue
            except OSError:
                # The board reset or dropped off USB. Normal after a
                # flash or a replug, and not worth a traceback.
                print("\n(port went away - board reset or unplugged)",
                      file=sys.stderr)
                break
            if chunk:
                got += len(chunk)
                sys.stdout.write(chunk.decode("utf-8", "replace"))
                sys.stdout.flush()
            else:
                time.sleep(0.02)
    except KeyboardInterrupt:
        pass
    finally:
        os.close(fd)

    if got == 0:
        print("\n(no bytes received - DTR was not the problem)", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
