"""Record the optional ESPKeychain timing suite on macOS. No flash or reset."""
import argparse
import csv
import fcntl
import os
from pathlib import Path
import select
import struct
import termios
import time
import tty

HEADER = 'run group case unit n mean p50 p95 p99 max bytes spans over16 over33'.split()


def lines(fd, timeout):
    end = time.monotonic() + timeout
    data = bytearray()
    while time.monotonic() < end:
        if select.select([fd], [], [], 0.3)[0]:
            chunk = os.read(fd, 4096)
            if not chunk:
                raise RuntimeError("USB disconnected. Keep the slide ON and reconnect the data cable.")
            data.extend(chunk)
            while b'\n' in data:
                line, _, data = data.partition(b'\n')
                yield line.strip().decode('ascii', errors='replace')
    raise RuntimeError("The board stopped replying. Check the screen and cable, then retry.")


def status(fd):
    os.write(fd, b'?\n')
    for line in lines(fd, 5):
        if 'motion active |' in line and 'D8 released' in line:
            print(line, flush=True)
            return
        if line:
            raise RuntimeError(f"Expected the games launcher with D8 released. Board says {line}")


def record(fd, run, directory):
    rows = []
    expected = None
    status(fd)
    os.write(fd, b'BENCH!\n')
    with (directory / f'run-{run}.txt').open('x') as data:
        for line in lines(fd, 135):
            if not line:
                continue
            if line.startswith(('BEGIN,', 'END,', 'AXIS,', 'WINDOW,', 'ROW,', 'ABORT,')):
                print(line, file=data, flush=True)
            if line.startswith('BEGIN,'):
                expected = {'1': 56, '2': 59}.get(line.split(',')[1])
            elif line.startswith('ROW,'):
                fields = [run] + line.split(',')[1:]
                if len(fields) != len(HEADER):
                    raise RuntimeError(f"Partial row for run {run}. Check USB and retry.")
                rows.append(fields)
                if fields[1] not in ('logic', 'transfer'):
                    print(f'{run} · {fields[2]} · mean {fields[5]} {fields[3]}', flush=True)
            elif line.startswith('ABORT,'):
                raise RuntimeError(line[6:])
            elif line.startswith('END,'):
                print(line, flush=True)
                if len(rows) != expected or len({(r[1],r[2]) for r in rows}) != len(rows):
                    raise RuntimeError("Incomplete timing table. Retain the partial files and repeat the run.")
                return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('port', type=Path)
    parser.add_argument('output', type=Path, help="New folder for the capture")
    parser.add_argument('--runs', type=int, choices=range(1, 6), default=3)
    args = parser.parse_args()
    if not args.port.is_char_device() or not str(args.port).startswith('/dev/cu.usbmodem'):
        parser.error("Choose the XIAO port from ls /dev/cu.usbmodem* with the slide ON.")
    if args.output.exists():
        parser.error("Use a new output folder to keep earlier runs intact.")
    fd = os.open(args.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    old = termios.tcgetattr(fd)
    try:
        tty.setraw(fd, termios.TCSANOW)
        attrs = termios.tcgetattr(fd)
        attrs[4] = attrs[5] = termios.B115200
        termios.tcsetattr(fd, termios.TCSANOW, attrs)
        fcntl.ioctl(fd, termios.TIOCMBIC, struct.pack('i', termios.TIOCM_RTS))
        fcntl.ioctl(fd, termios.TIOCMBIS, struct.pack('i', termios.TIOCM_DTR))
        time.sleep(.2)
        args.output.mkdir(parents=True)
        with (args.output / 'measurements.csv').open('x', newline='') as stream:
            writer = csv.writer(stream)
            writer.writerow(HEADER)
            for n in range(1, args.runs+1):
                writer.writerows(record(fd, n, args.output))
                stream.flush()
                time.sleep(1)
            status(fd)
    finally:
        try:
            termios.tcsetattr(fd, termios.TCSANOW, old)
        except termios.error:
            pass
        os.close(fd)


if __name__ == '__main__':
    try:
        main()
    except (OSError, RuntimeError) as exc:
        raise SystemExit(f"Capture stopped. {exc} Use a fresh output folder to retry.")
