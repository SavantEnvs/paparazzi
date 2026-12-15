#!/usr/bin/env python3
"""Write a small PPRZLOG SD log (STX 0x99, len, source, ts u32, pprz payload, checksum).
Payload = sender ac_id, dest, class (telemetry=1), msg id, fields (little endian).
Usage: make_sd2log_seed.py <out file>"""
import struct
import sys


def frame(ts, ac_id, msg_id, fields, cls=1):
    payload = bytes([ac_id, 0, cls, msg_id]) + fields
    body = bytes([len(payload), 0]) + struct.pack('<I', ts) + payload
    return b'\x99' + body + bytes([sum(body) & 0xFF])


frames = [
    frame(1000, 5, 2, bytes([16]) + bytes(range(16))),                         # ALIVE md5sum[16]
    frame(2000, 5, 6, struct.pack('<fff', 0.25, -1.5, 3.0)),                  # ATTITUDE
    frame(3000, 5, 8, struct.pack('<BiihiHhHIBB', 3, 37743000, 482000000, 900, 152000, 1234, -5,
                                  2300, 302400000, 31, 0)),                  # GPS
    frame(4000, 5, 11, bytes([2, 1, 2, 0, 0, 1])),                           # PPRZ_MODE
]
with open(sys.argv[1], 'wb') as f:
    f.write(b''.join(frames))
