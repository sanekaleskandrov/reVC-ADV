"""Send the Display release to the RAM-only copier on the connected Cardputer."""
from pathlib import Path
import hashlib
import serial
from serial.tools.list_ports import comports
import struct
import time
import zipfile
from zlib import crc32

archive = Path(__file__).resolve().parents[2] / "reVC-ADV-Display.zip"
files = ["Firmware/reVC.bin"] + ["games/VC/" + n for n in (
    "cars.bin graph.bin horizon.bin intro.gxt main.scm map.bin people.bin "
    "player.dff player.raw poses.bin story.bin suit.bin work.bin city.bin "
    "voice.bin cuts.bin garage.bin skins.bin chapters.bin talk.bin movies.bin extra.bin front.bin effects.bin special.bin bonus.bin detail.bin events.bin action.bin rooms.bin blocks.bin crowd.bin english.bin motion.bin drive.bin core.bin life.bin"
).split()]


def request(port, msg, timeout=5):
    port.timeout = timeout
    if port.write(msg) != len(msg):
        raise IOError("short write")
    line = port.read_until(b"\n", 120)
    while line.startswith(b"VCX READ "):
        print(line.decode("ascii").strip(), flush=True)
        line = port.read_until(b"\n", 120)
    if not line.startswith(b"VCX "):
        raise IOError(f"unexpected response: {line!r}")
    return line.decode("ascii").strip()[4:]


def send(port, z, i, name):
    data = z.read(name)
    expected = z.getinfo(name).CRC
    reply = request(port, b"B" + struct.pack("<III", i, len(data), expected), 180)
    if reply == f"EXISTS {i}":
        print("Already verified:", name, flush=True)
        return
    if reply != f"READY {i}":
        raise IOError((name, reply))
    start = time.monotonic()
    for pos in range(0, len(data), 16384):
        block = data[pos:pos+16384]
        packet = b"D" + struct.pack("<III", pos, len(block), crc32(block)) + block
        end = pos + len(block)
        for attempt in range(3):
            reply = request(port, packet, 10)
            if reply == f"ACK {end}":
                break
            if reply != f"RETRY {pos}":
                raise IOError((name, pos, reply))
        else:
            raise IOError((name, pos, "bad CRC"))
        if end % (4*1024*1024) == 0:
            print(name, end, "/", len(data), flush=True)
    reply = request(port, b"E", 180)
    if reply != f"DONE {i}":
        raise IOError((name, reply))
    print(f"Verified {name}: {len(data)} bytes CRC32 {expected:08x}, "
          f"{time.monotonic()-start:.1f} s", flush=True)


def main():
    digest = archive.with_suffix(".zip.sha256").read_text().split()[0]
    if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
        raise ValueError("unexpected archive")
    if not any(p.device == "COM7" and (p.vid, p.pid) == (0x303a, 0x1001) for p in comports()):
        raise IOError("Cardputer unavailable")
    port = serial.Serial(port=None, baudrate=115200, write_timeout=8)
    port.dtr = port.rts = False
    port.port = "COM7"
    with zipfile.ZipFile(archive) as z, port:
        port.reset_input_buffer()
        reply = request(port, b"?")
        if reply != "HELLO 16384":
            raise IOError(reply)
        for i in [*range(1,len(files)),0]:
            send(port, z, i, files[i])
        if request(port, b"Q") != "BYE 0":
            raise IOError("unmount not confirmed")
        print(f"All {len(files)} files verified, SD unmounted.")


if __name__ == "__main__":
    main()
