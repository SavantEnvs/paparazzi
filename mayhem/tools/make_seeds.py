#!/usr/bin/env python3
"""Write seed inputs for the rtcm3, syslink, framed_ring_buffer and fast9 targets.
Usage: make_seeds.py <mayhem dir>"""
import os
import struct
import sys


def crc24q(data):
    crc = 0
    for b in data:
        crc ^= b << 16
        for _ in range(8):
            crc <<= 1
            if crc & 0x1000000:
                crc ^= 0x1864CFB
    return crc & 0xFFFFFF


def bits(fields):
    """fields: list of (value, nbits) -> bytes, MSB first, zero padded."""
    v, n = 0, 0
    for val, nb in fields:
        v = (v << nb) | (val & ((1 << nb) - 1))
        n += nb
    pad = (-n) % 8
    v <<= pad
    return v.to_bytes((n + pad) // 8, 'big')


def rtcm_frame(payload):
    hdr = bytes([0xD3, (len(payload) >> 8) & 3, len(payload) & 0xFF])
    body = hdr + payload
    return body + crc24q(body).to_bytes(3, 'big')


def ubx(cls, mid, payload):
    body = bytes([cls, mid]) + struct.pack('<H', len(payload)) + payload
    a = b = 0
    for x in body:
        a = (a + x) & 0xFF
        b = (b + a) & 0xFF
    return b'\xb5\x62' + body + bytes([a, b])


def write(d, name, data):
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, name), 'wb') as f:
        f.write(data)


m = sys.argv[1]
# RTCM 1005: msg 12, station 12, ITRF 6, GPS/GLO/GAL/refstation 4, X 38, osc 1, res 1, Y 38, quarter 2, Z 38
p1005 = bits([(1005, 12), (42, 12), (0, 6), (1, 1), (1, 1), (1, 1), (0, 1),
              (39000000000, 38), (0, 1), (0, 1), (3000000000, 38), (0, 2), (50000000000, 38)])
p1077 = bits([(1077, 12), (42, 12), (123456, 30)]) + bytes(20)
p1097 = bits([(1097, 12), (42, 12), (654321, 30)]) + bytes(20)
svin = struct.pack('<BBHIIiiibbbBIIBBH', 0, 0, 0, 1000, 60, 100, 200, 300, 1, 2, 3, 0, 500, 60, 1, 0, 0)
write(f'{m}/fuzz_rtcm3/testsuite', 'rtcm_ubx.bin',
      rtcm_frame(p1005) + rtcm_frame(p1077) + ubx(0x01, 0x3B, svin) + rtcm_frame(p1097))

# syslink: STX bc cf, type, len, data, fletcher-8 over type,len,data
def syslink(t, data):
    body = bytes([t, len(data)]) + data
    a = b = 0
    for x in body:
        a = (a + x) & 0xFF
        b = (b + a) & 0xFF
    return b'\xbc\xcf' + body + bytes([a, b])
write(f'{m}/fuzz_syslink/testsuite', 'frames.bin', syslink(0x00, b'\x01\x02\x03hello') + syslink(0x13, b'\x55' * 4))

# ring buffer op script: size-3, put/get/drop/avail/clear
write(f'{m}/fuzz_framed_ring_buffer/testsuite', 'ops.bin',
      bytes([17, 0, 5]) + b'ABCDE' + bytes([0, 3]) + b'xyz' + bytes([3, 2, 1, 20, 0, 4]) + b'abcd' + bytes([1, 20, 1, 20, 4]))

# a 10-byte ring where the second frame's data wraps past the end (the split-copy paths of put and get)
write(f'{m}/fuzz_framed_ring_buffer/testsuite', 'wrap.bin',
      bytes([7, 0, 5]) + b'ABCDE' + bytes([1, 20, 0, 5]) + b'FGHIJ' + bytes([1, 20, 0, 6]) + b'KLMNOP' + bytes([1, 20]))

# fast9: flags (bit0 region ROI, bit1 act_fast), w-47, h-47, threshold, region index, grayscale pixels
w = h = 64
img = bytes(255 if ((x // 8) + (y // 8)) % 2 else 0 for y in range(h) for x in range(w))
write(f'{m}/fuzz_fast9/testsuite', 'checker.bin', bytes([2, w - 47, h - 47, 20, 0]) + img)
write(f'{m}/fuzz_fast9/testsuite', 'checker_roi.bin', bytes([3, w - 47, h - 47, 20, 4]) + img)

# SiRF binary: A0 A2, payload length (u16 BE), payload, 15-bit checksum (u16 BE), B0 B3.
# Message 2 (Measure Navigation Data Out, 41 bytes) and message 41 (Geodetic Navigation Data, 91 bytes),
# big-endian fields as on the wire. The signed 32-bit fields (ECEF position, lat/lon/alt) and the course/speed
# fields are 0: gps_sirf.c's Invert4Bytes() shifts a signed int left into the sign bit (and the *100 / RadOfDeg
# scalings overflow) for every realistic value, which UBSan reports at once, so a seed must avoid them.
def sirf(payload):
    return (b'\xa0\xa2' + struct.pack('>H', len(payload)) + payload
            + struct.pack('>H', sum(payload) & 0x7FFF) + b'\xb0\xb3')
m2 = struct.pack('>BiiihhhBBBHIB12B', 0x02, 0, 0, 0, 8, 16, 24, 4, 6, 0, 2200, 36000000, 9,
                 *range(1, 13))
m41 = struct.pack('>BHHHIHBBBBHIiiiibHHhhhIIIHiIiIIHHBBB', 0x29, 0, 0x0204, 2200, 360000000, 2026, 12, 15, 18, 30,
                  15000, 0x1FF, 0, 0, 0, 0, 21, 0, 0, 0, -20, 5, 300, 500, 100, 20,
                  1000, 50, 0, 10, 0, 1500, 0, 9, 6, 0)
assert len(m2) == 41 and len(m41) == 91, (len(m2), len(m41))
write(f'{m}/fuzz_sirf/testsuite', 'msg2_msg41.bin', sirf(m2) + sirf(m41))

# Skytraq binary: A0 A1, length (u16 BE, id + payload), message id, payload, XOR checksum, 0D 0A.
# Navigation data (0xA8): fix mode, #SV, week, TOW, lat, lon, ellipsoid alt, MSL alt, 5 DOPs, ECEF pos+vel.
def skytraq(mid, payload):
    cs = mid
    for x in payload:
        cs ^= x
    return b'\xa0\xa1' + struct.pack('>HB', len(payload) + 1, mid) + payload + bytes([cs]) + b'\r\n'
nav = struct.pack('>BBHIiiIIHHHHHiiiiii', 2, 9, 2200, 3600000, 437000000, 14600000, 15000, 14000,
                  150, 130, 90, 100, 80, 402700000, 30700000, 491900000, 10, -20, 30)
assert len(nav) == 58, len(nav)
write(f'{m}/fuzz_skytraq/testsuite', 'nav_data.bin', skytraq(0xA8, nav) + skytraq(0xA8, nav))

# PPRZ v2 transport: STX 0x99, length (whole frame), payload, ck_a, ck_b (Fletcher over length+payload).
# Payload: source, destination, class/component, message id, fields. PING (id 8) and SETTING (id 4).
def pprz(payload):
    ln = len(payload) + 4
    a = b = ln
    for x in payload:
        a = (a + x) & 0xFF
        b = (b + a) & 0xFF
    return bytes([0x99, ln]) + payload + bytes([a, b])
write(f'{m}/fuzz_pprz_transport/testsuite', 'ping_setting.bin',
      pprz(bytes([0, 1, 1, 8])) + pprz(bytes([0, 1, 1, 4, 3, 1]) + struct.pack('<f', 12.5)))
