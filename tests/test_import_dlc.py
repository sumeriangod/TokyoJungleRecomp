"""scripts/tj_import_dlc.ps1 finds the DLC file in a PS3 package, and only that.

The packages here are made up (no game data): the header, an AES-CTR encrypted file table and files.
"""

import re
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

from Crypto.Cipher import AES

SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "tj_import_dlc.ps1"
KEY = bytes.fromhex("2E7B71D7C9C9A14EA3221F188828B8F8")
RIV = b"\xff" * 15 + b"\xfe"          # the counter carries through all 16 bytes
EDAT = b"NPD\0" + bytes(range(1, 253)) * 5


def package(files, revision=0x8000):
    names, blobs, table = b"", b"", b""
    base = 32 * len(files)
    for name, _ in files:
        names += name.encode().ljust(-(-len(name) // 16) * 16, b"\0")
    at_name, at_data = base, base + len(names)
    for name, data in files:
        table += struct.pack(">IIQQII", at_name, len(name), at_data, len(data), 0x80000002, 0)
        at_name += -(-len(name) // 16) * 16
        blobs += data.ljust(-(-len(data) // 16) * 16, b"\0")
        at_data += -(-len(data) // 16) * 16
    plain = table + names + blobs
    cipher = AES.new(KEY, AES.MODE_CTR, nonce=b"", initial_value=RIV)
    head = struct.pack(">IHHIIIIQQQ", 0x7F504B47, revision, 1, 0, 0, 0, len(files), 0, 0x180, len(plain))
    return head.ljust(0x70, b"\0") + RIV + bytes(0x100) + cipher.encrypt(plain)


def read(path):
    """Read-DlcPackage's answer: "name hex", or "" for a package without a DLC."""
    text = SCRIPT.read_text("ascii")
    code = text[text.index("$DlcFiles = @{"):text.index("# Decrypts one package")]
    code += (f"$r = Read-DlcPackage '{path}'\n"
             "if ($r) { $r.Name + ' ' + [BitConverter]::ToString($r.Bytes).Replace('-', '') }\n")
    script = path.with_suffix(".ps1")
    script.write_text(code, "ascii")
    out = subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(script)],
                         capture_output=True, text=True, check=True)
    assert not out.stderr
    return out.stdout.strip()


@unittest.skipUnless(shutil.which("powershell.exe"), "Windows only")
class ImportDlc(unittest.TestCase):
    def check(self, data, found):
        with tempfile.TemporaryDirectory() as tmp:
            pkg = Path(tmp) / "a.pkg"
            pkg.write_bytes(data)
            self.assertEqual(read(pkg), f"{found} {EDAT.hex().upper()}" if found else "")

    def test_dlc(self):
        self.check(package([("ICON0.PNG", b"x" * 99), ("USRDIR/data/dlc/dlc000B.edat", EDAT)]), "dlc000B")

    def test_not_a_dlc(self):
        for name in ("USRDIR/data/tj.edat", "USRDIR/data/dlc/dlc000C.edat", "../USRDIR/data/dlc/dlc0008.edat"):
            with self.subTest(name):
                self.check(package([(name, EDAT)]), None)

    def test_debug_or_cut_package(self):
        files = [("USRDIR/data/dlc/dlc0008.edat", EDAT)]
        self.check(package(files, revision=0), None)
        self.check(package(files)[:-600], None)

    def test_all_21_are_listed(self):
        self.assertEqual(len(re.findall(r"'dlc[01]00[0-9A-F]' =", SCRIPT.read_text("ascii"))), 21)


if __name__ == "__main__":
    unittest.main()
