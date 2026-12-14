#!/usr/bin/env python3
"""usb_host.py: the computer the emulated unit is plugged into, over op1emu's --usb-host socket.

op1emu --usb-host SOCKET models the unit's USB device controller (USB0, a Mentor MUSB core) at register level and
takes USB transfers from one client on SOCKET (src/usbhost.c). This file is that client:

  - UsbHost: the socket's requests (a bus reset, control, bulk OUT and IN transfers, waits for the unit to connect or
    go, a key, a wait for a log line, a screenshot, the run's end), each answered in the unit's time;
  - enumerate(): what a computer's USB stack does when a device connects (reset, descriptors, SET_ADDRESS), giving
    the device's and configuration's descriptors;
  - EmuLibusb: libusb's calls as open-field's helper (builder/open-field-helper.py) makes them, so the
    helper's own MTP transport (Usb, UsbDisk) talks to the emulated unit unchanged: the same code that talks to a
    real unit;
  - a small command line.

    python3 -I tools/usb_host.py SOCKET devices
    python3 -I tools/usb_host.py SOCKET --helper PATH ls [FOLDER]
    python3 -I tools/usb_host.py SOCKET --helper PATH pull PATH DEST
    python3 -I tools/usb_host.py SOCKET --helper PATH push LOCAL FOLDER [NAME]
    python3 -I tools/usb_host.py SOCKET --helper PATH rm PATH
    python3 -I tools/usb_host.py SOCKET key press|down|up N
    python3 -I tools/usb_host.py SOCKET quit

The unit shows an MTP device only in its disk mode (shift + COM, then T4); `mtp_mode()` presses those keys and waits
for the unit to come back on the bus with an MTP interface. Every timeout here is in the unit's time.
"""
import argparse
import importlib.util
import os
import socket
import struct
import sys
import time

NO_DEVICE, TIMEOUT, PIPE, IO = -4, -7, -9, -1
CCLK_HZ = 400_000_000
SHIFT, COM, T4 = 38, 44, 9


class UsbHostError(Exception):
    pass


class UsbHost:
    """One connection to op1emu's --usb-host socket. Every call waits for its answer; `time` is the unit's time
    (seconds) the last answer was made at."""

    def __init__(self, path, wall_timeout=3600.0):
        self.path = path
        self.wall_timeout = wall_timeout
        self.sock = None
        self.tag = 0
        self.time = 0.0
        self.connect()

    def connect(self, wait=60.0):
        end = time.monotonic() + wait
        while True:
            s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            try:
                s.connect(self.path)
                break
            except OSError:
                s.close()
                if time.monotonic() > end:
                    raise UsbHostError('no op1emu listens on %s' % self.path)
                time.sleep(0.2)
        s.settimeout(self.wall_timeout)
        self.sock = s

    def close(self):
        if self.sock:
            self.sock.close()
            self.sock = None

    def _recv(self, n):
        parts, have = [], 0
        while have < n:
            b = self.sock.recv(min(n - have, 1 << 20))
            if not b:
                raise UsbHostError('the emulator closed the socket (the run ended)')
            parts.append(b)
            have += len(b)
        return b''.join(parts)

    def request(self, op, body=b''):
        self.tag = (self.tag + 1) & 0xFFFFFFFF
        msg = op.encode() + struct.pack('<I', self.tag) + body
        self.sock.sendall(struct.pack('<I', len(msg)) + msg)
        n, = struct.unpack('<I', self._recv(4))
        rest = self._recv(n)
        tag, code, t = struct.unpack_from('<IiQ', rest)
        if tag != self.tag:
            raise UsbHostError('an answer to request %d came for %d' % (tag, self.tag))
        self.time = t / CCLK_HZ
        return code, rest[16:]

    # USB
    def reset(self):
        return self.request('R')[0]

    def control(self, rtype, req, value, index, length=0, data=b'', timeout_ms=5000):
        body = struct.pack('<BBHHHI', rtype, req, value, index, max(length, len(data)), timeout_ms) + data
        return self.request('C', body)

    def bulk_out(self, ep, data, timeout_ms=20000):
        code, d = self.request('O', struct.pack('<BI', ep, timeout_ms) + bytes(data))
        return code, (struct.unpack('<I', d)[0] if len(d) >= 4 else 0)

    def bulk_in(self, ep, length, timeout_ms=20000):
        return self.request('I', struct.pack('<BII', ep, length, timeout_ms))

    # the unit and the run
    def wait_connected(self, timeout_ms=60000):
        code, d = self.request('W', struct.pack('<I', timeout_ms))
        return struct.unpack('<I', d)[0] if code == 0 else None

    def wait_gone(self, number, timeout_ms=60000):
        return self.request('X', struct.pack('<II', timeout_ms, number))[0] == 0

    def key(self, n, down):
        self.request('K', struct.pack('<BB', 0 if down else 1, n))

    def press(self, n, hold_ms=150):
        self.key(n, True)
        self.delay(hold_ms)
        self.key(n, False)

    def delay(self, ms):
        self.request('D', struct.pack('<I', ms))

    def log_count(self):
        return struct.unpack('<I', self.request('N')[1])[0]

    def wait_log(self, text, start=0xFFFFFFFF, timeout_ms=60000):
        """(line number, line) of the first log line holding `text`, from line `start` on (default: from now)."""
        code, d = self.request('L', struct.pack('<II', start, timeout_ms) + text.encode())
        if code:
            return None, None
        return struct.unpack_from('<I', d)[0], d[4:].decode('latin-1')

    def peek(self, address, length):
        """The unit's memory (read only, no side effects): `length` bytes (at most 4096) from `address`."""
        return self.request('M', struct.pack('<II', address, length))[1]

    def peek32(self, address):
        return struct.unpack('<I', self.peek(address, 4))[0]

    def shot(self, name):
        self.request('S', name.encode())

    def quit(self):
        try:
            self.request('Q')
        except UsbHostError:
            pass
        self.close()


# ------------------------------------------------------------------------------------------------- enumeration
def parse_config(cfg):
    """(configuration value, [(number, alternate, class, subclass, protocol, [(address, kind, packet)])]) as the
    helper's interfaces_of gives them."""
    value = cfg[5] if len(cfg) > 5 else 0
    out, at, cur = [], 0, None
    while at + 2 <= len(cfg):
        ln, kind = cfg[at], cfg[at + 1]
        if ln < 2:
            break
        d = cfg[at:at + ln]
        if kind == 4 and ln >= 9:
            cur = [d[2], d[3], d[5], d[6], d[7], []]
            out.append(cur)
        elif kind == 5 and ln >= 7 and cur is not None:
            cur[5].append((d[2], d[3] & 3, struct.unpack_from('<H', d, 4)[0] & 0x7FF))
        at += ln
    return value, [tuple(i) for i in out]


def string_descriptor(host, index, lang):
    if not index:
        return ''
    code, d = host.control(0x80, 6, 0x0300 | index, lang, 255)
    return d[2:d[0]].decode('utf-16-le', 'replace') if code == 0 and len(d) >= 2 else ''


def enumerate_unit(host, address=5):
    """What a computer does when the unit connects: reset, the device descriptor, SET_ADDRESS, the descriptors of
    the first configuration and the strings. Gives a dict, or raises UsbHostError."""
    if host.reset():
        raise UsbHostError('the bus reset failed: the unit is not connected')
    code, dev = host.control(0x80, 6, 0x0100, 0, 64)
    if code or len(dev) < 8:
        raise UsbHostError('GET_DESCRIPTOR(device) failed: %d, %d bytes' % (code, len(dev)))
    if host.control(0x00, 5, address, 0)[0]:
        raise UsbHostError('SET_ADDRESS failed')
    host.delay(2)
    code, dev = host.control(0x80, 6, 0x0100, 0, 18)
    if code or len(dev) < 18:
        raise UsbHostError('GET_DESCRIPTOR(device, 18) failed: %d' % code)
    vendor, product, release = struct.unpack_from('<HHH', dev, 8)
    configs = []
    for i in range(dev[17]):
        code, head = host.control(0x80, 6, 0x0200 | i, 0, 9)
        if code or len(head) < 4:
            raise UsbHostError('GET_DESCRIPTOR(configuration %d) failed: %d' % (i, code))
        total = struct.unpack_from('<H', head, 2)[0]
        code, cfg = host.control(0x80, 6, 0x0200 | i, 0, total)
        if code or len(cfg) != total:
            raise UsbHostError('GET_DESCRIPTOR(configuration %d, %d) failed: %d, %d bytes' % (i, total, code, len(cfg)))
        configs.append(cfg)
    code, langs = host.control(0x80, 6, 0x0300, 0, 255)
    lang = struct.unpack_from('<H', langs, 2)[0] if code == 0 and len(langs) >= 4 else 0x0409
    return {'device': dev, 'configs': configs, 'vendor': vendor, 'product': product, 'release': release,
            'address': address, 'manufacturer': string_descriptor(host, dev[14], lang),
            'name': string_descriptor(host, dev[15], lang), 'serial_index': dev[16]}


def mtp_layout(info, helper):
    """The helper's view of the unit's MTP interface (number, in, out, packet, triple) in its first configuration,
    or None."""
    _, interfaces = parse_config(info['configs'][0])
    return helper.mtp_interface(interfaces)


# ------------------------------------------------------------------------------------------------- libusb for the helper
class EmuLibusb:
    """The calls of the helper's Libusb class, answered through UsbHost: the helper's Usb and UsbDisk run unchanged.
    One device: the emulated unit as it was enumerated at its last connection."""

    def __init__(self, host, info=None):
        self.host = host
        self.info = info
        self.config = 0
        self.listed = False

    def devices(self):
        import collections
        if self.info is None:
            self.info = enumerate_unit(self.host)
        value, interfaces = parse_config(self.info['configs'][0])
        dev = collections.namedtuple('UsbDevice', 'ref vendor product bus address interfaces configuration')
        self.listed = True
        return [dev('unit', self.info['vendor'], self.info['product'], 1, self.info['address'], interfaces, value)]

    def free_devices(self):
        self.listed = False

    def open(self, ref):
        return 0, 'unit'

    def configuration(self, handle):
        return 0, self.config

    def set_configuration(self, handle, value):
        code = self.host.control(0x00, 9, value, 0)[0]
        if code == 0:
            self.config = value
        return code

    def auto_detach(self, handle):
        return 0

    def claim(self, handle, number):
        return 0

    def release(self, handle, number):
        return 0

    def close(self, handle):
        pass

    def clear_halt(self, handle, endpoint):
        return self.host.control(0x02, 1, 0, endpoint)[0]

    def bulk_out(self, handle, endpoint, data, timeout):
        return self.host.bulk_out(endpoint, data, timeout)

    def bulk_in(self, handle, endpoint, length, timeout):
        return self.host.bulk_in(endpoint, length, timeout)

    def control(self, handle, request_type, request, value, index, data=b'', length=0, timeout=2000):
        code, d = self.host.control(request_type, request, value, index, length, data, timeout)
        return (len(d) if code == 0 else code), d

    def exit(self):
        pass


def load_helper(path):
    """open-field's helper as a module (its file name has a hyphen). Nothing of it runs at import but definitions."""
    spec = importlib.util.spec_from_file_location('open_field_helper', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def default_helper():
    here = os.path.dirname(os.path.abspath(__file__))
    # open-field's builder/open-field-helper.py (github.com/LaP0573/open-field): beside the emulator in a checkout of
    # open-field, or in a checkout of it next to this repository
    for p in (os.environ.get('OP1EMU_MTP_HELPER', ''),
              os.path.join(here, '..', '..', 'builder', 'open-field-helper.py'),
              os.path.join(here, '..', '..', 'install-page', 'builder', 'open-field-helper.py'),
              os.path.join(here, '..', '..', 'open-field', 'builder', 'open-field-helper.py')):
        if p and os.path.isfile(p):
            return os.path.abspath(p)
    return None


def mtp_mode(host, helper, press_keys=True, timeout_ms=60000):
    """Bring the unit into its MTP disk mode (shift + COM, then T4, as on the unit) and wait until it is on the bus
    as an MTP device; gives the enumeration's dict. A unit already in it is only enumerated."""
    number = host.wait_connected(timeout_ms)
    if number is None:
        raise UsbHostError('the unit never connected to the bus')
    info = enumerate_unit(host)
    if mtp_layout(info, helper):
        return info
    if press_keys:
        host.key(SHIFT, True)
        host.delay(100)
        host.press(COM)
        host.delay(200)
        host.key(SHIFT, False)
        host.delay(1200)
        host.press(T4)
    end = host.time + timeout_ms / 1000
    while host.time < end:
        if not host.wait_gone(number, int((end - host.time) * 1000) + 1):
            break
        number = host.wait_connected(int(max(1, (end - host.time) * 1000)))
        if number is None:
            break
        info = enumerate_unit(host)
        if mtp_layout(info, helper):
            return info
    raise UsbHostError('the unit did not come back as an MTP device')


def open_disk(host, helper, info, note=None):
    """The helper's UsbDisk over the emulated unit: its session opened, its first storage chosen."""
    lib = EmuLibusb(host, info)
    usb = helper.Usb(libusb=lib, note=note or (lambda text: print('helper:', text, file=sys.stderr)))
    return helper.UsbDisk(transport=usb, note=note)


def walk(disk, folder=''):
    """Every (path, is folder, size) under folder, the folder's own children first."""
    out = []
    for name, is_dir, size in sorted(disk.children(folder)):
        path = folder + '/' + name if folder else name
        out.append((path, is_dir, size))
        if is_dir:
            out.extend(walk(disk, path))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('socket')
    ap.add_argument('--helper', default=None, help="open-field's builder/open-field-helper.py (default: found in an open-field checkout, or OP1EMU_MTP_HELPER)")
    ap.add_argument('--no-keys', action='store_true', help='do not press shift + COM, T4 (the unit is in disk mode)')
    ap.add_argument('what', nargs='+')
    a = ap.parse_args()
    host = UsbHost(a.socket)
    cmd, args = a.what[0], a.what[1:]
    if cmd == 'quit':
        host.quit()
        return 0
    if cmd == 'key':
        kind, n = args[0], int(args[1])
        if kind == 'press':
            host.press(n)
        else:
            host.key(n, kind == 'down')
        return 0
    if cmd == 'devices':
        host.wait_connected()
        info = enumerate_unit(host)
        print('vendor %04x product %04x release %04x "%s" "%s"' % (info['vendor'], info['product'], info['release'],
                                                                   info['manufacturer'], info['name']))
        for c in info['configs']:
            value, interfaces = parse_config(c)
            print('configuration %d:' % value)
            for i in interfaces:
                print('  interface %d alt %d class %02x/%02x/%02x endpoints %s' % (
                    i[0], i[1], i[2], i[3], i[4], ' '.join('%02x:%s:%d' % (e[0], ('ctl', 'iso', 'bulk', 'int')[e[1]], e[2]) for e in i[5])))
        return 0
    path = a.helper or default_helper()
    if not path:
        print('usb_host: give --helper PATH (open-field\'s builder/open-field-helper.py) or set OP1EMU_MTP_HELPER', file=sys.stderr)
        return 2
    helper = load_helper(path)
    info = mtp_mode(host, helper, press_keys=not a.no_keys)
    with open_disk(host, helper, info) as disk:
        if cmd == 'ls':
            for p, is_dir, size in walk(disk, args[0].strip('/') if args else ''):
                print('%s%s %d' % (p, '/' if is_dir else '', size))
        elif cmd == 'pull':
            t0 = host.time
            n = disk.read(args[0].strip('/'), args[1])
            dt = host.time - t0
            print('%s: %d bytes in %.3f s of the unit\'s time (%.2f MB/s)' % (args[0], n, dt, n / dt / 1e6 if dt else 0))
        elif cmd == 'push':
            name = args[2] if len(args) > 2 else os.path.basename(args[0])
            disk.write(args[0], args[1].strip('/'), name)
        elif cmd == 'rm':
            disk.remove_file(args[0].strip('/'))
        else:
            print('usb_host: what is %s?' % cmd, file=sys.stderr)
            return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
