#!/usr/bin/env python3
"""Synthetic integration tests for 3dstool.

No real 3DS dump is required: every fixture is built by the tool itself or by
hand-assembling a small header.
"""

import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

BIN = Path(sys.argv[1]).resolve()
ROOT = Path(tempfile.mkdtemp(prefix="3dstool-test-"))


def run(*args, expect=0):
    result = subprocess.run([str(BIN), *map(str, args)], capture_output=True, text=True)
    if result.returncode != expect:
        sys.stdout.write(result.stdout)
        sys.stderr.write(result.stderr)
        raise AssertionError(f"command failed ({result.returncode}): {' '.join(map(str, args))}")
    return result


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def sha256(data):
    return hashlib.sha256(data).digest()


def main():
    version = run("--version").stdout
    check("3dstool 0.1.0" in version, "version output")

    for command in ("info", "extract", "verify", "build"):
        help_text = run(command, "--help").stdout
        check("Usage:" in help_text, f"{command} --help")

    romfs = ROOT / "romfs"
    (romfs / "sub").mkdir(parents=True)
    hello = b"hello dreamcast\n"
    world = b"world\n"
    big = bytes(range(256)) * 20
    (romfs / "hello.txt").write_bytes(hello)
    (romfs / "000_empty.bin").write_bytes(b"")
    (romfs / "sub" / "world.txt").write_bytes(world)
    (romfs / "big.bin").write_bytes(big)
    code = bytes((i * 7) & 0xFF for i in range(4096))
    (ROOT / "code.bin").write_bytes(code)

    cxi = ROOT / "test.cxi"
    run("build", "--ncch", "-o", cxi, "--code", ROOT / "code.bin", "--romfsdir", romfs,
        "--programid", "0x0004000000123400", "--product", "CTR-P-TEST")
    check(cxi.exists() and cxi.stat().st_size > 0, "NCCH was created")

    info = run("info", "-i", cxi).stdout
    check("NCCH" in info, "NCCH info")
    check("Form type:      3" in info, "CXI form type")
    check("RomFS (IVFC)" in info, "RomFS info")
    check("000_empty.bin" in info, "empty file is listed")

    out = ROOT / "out"
    run("extract", "-i", cxi, "-o", out)
    check((out / "exefs" / ".code").read_bytes() == code, "ExeFS .code extraction")
    check((out / "romfs" / "hello.txt").read_bytes() == hello, "hello.txt extraction")
    check((out / "romfs" / "000_empty.bin").exists(), "empty file extraction")
    check((out / "romfs" / "000_empty.bin").stat().st_size == 0, "empty file size")
    check((out / "romfs" / "sub" / "world.txt").read_bytes() == world, "nested file extraction")
    check((out / "romfs" / "big.bin").read_bytes() == big, "big file extraction")

    verify = run("verify", "-i", cxi, "-v").stdout
    check("verification passed" in verify, "NCCH verification")
    check("[ OK ] header signature (3dstool test key)" in verify, "NCCH signature")

    cfa = ROOT / "manual.cfa"
    run("build", "--cfa", "-o", cfa, "--romfsdir", romfs,
        "--programid", "0x0004000000123400", "--content-type", "manual")
    cfa_info = run("info", "-i", cfa).stdout
    check("Form type:      1" in cfa_info, "CFA form type")

    cci = ROOT / "test.cci"
    run("build", "--cci", "-o", cci, "-i", f"{cxi}:0", "-i", f"{cfa}:1",
        "--titleid", "0x0004000000123400")
    cci_info = run("info", "-i", cci).stdout
    check("NCSD" in cci_info, "CCI info")
    check("[0]" in cci_info and "[1]" in cci_info, "CCI partitions")
    cci_out = ROOT / "cci_out"
    run("extract", "-i", cci, "-o", cci_out)
    check((cci_out / "partition0" / "romfs" / "hello.txt").read_bytes() == hello,
          "CCI partition 0 extraction")
    check((cci_out / "partition1" / "romfs" / "hello.txt").read_bytes() == hello,
          "CCI partition 1 extraction")
    check("verification passed" in run("verify", "-i", cci, "-v").stdout, "CCI verification")

    cia = ROOT / "test.cia"
    run("build", "--cia", "-o", cia, "-i", f"{cxi}:0:0", "-i", f"{cfa}:1:1",
        "--titleid", "0x0004000000123400", "--major", "1", "--minor", "63", "--micro", "7")
    cia_info = run("info", "-i", cia).stdout
    check("CIA" in cia_info, "CIA info")
    check("Title version:  0x07f7" in cia_info, "CIA minor version is preserved")
    check("Content count:  2" in cia_info, "CIA content count")
    cia_out = ROOT / "cia_out"
    run("extract", "-i", cia, "-o", cia_out)
    check((cia_out / "content" / "0.ncch").exists(), "CIA content 0")
    check((cia_out / "content" / "1.ncch").exists(), "CIA content 1")
    check((cia_out / "tik.bin").exists() and (cia_out / "tmd.bin").exists(), "CIA metadata")
    check((cia_out / "content" / "0" / "romfs" / "000_empty.bin").exists(),
          "CIA NCCH empty file")
    check("verification passed" in run("verify", "-i", cia, "-v").stdout, "CIA verification")

    with_footer = ROOT / "footer.cia"
    with_footer.write_bytes(cia.read_bytes() + bytes(range(64)))
    footer_out = ROOT / "footer_out"
    footer_file = ROOT / "footer.bin"
    run("extract", "-i", with_footer, "-o", footer_out, "--footer", footer_file, "--raw")
    check(footer_file.read_bytes() == bytes(range(64)), "CIA footer extraction")

    raw = ROOT / "raw"
    run("extract", "-i", cxi, "-o", raw, "--raw")
    exefs_info = run("info", "-i", raw / "exefs.bin").stdout
    check("ExeFS" in exefs_info, "standalone ExeFS info")
    check("verification passed" in run("verify", "-i", raw / "exefs.bin").stdout,
          "standalone ExeFS verification")
    exefs_out = ROOT / "exefs_out"
    run("extract", "-i", raw / "exefs.bin", "-o", exefs_out)
    check((exefs_out / ".code").read_bytes() == code, "standalone ExeFS extraction")

    romfs_info = run("info", "-i", raw / "romfs.bin").stdout
    check("RomFS (IVFC)" in romfs_info, "standalone RomFS info")
    check("verification passed" in run("verify", "-i", raw / "romfs.bin").stdout,
          "standalone RomFS verification")
    romfs_out = ROOT / "romfs_out"
    run("extract", "-i", raw / "romfs.bin", "-o", romfs_out)
    check((romfs_out / "hello.txt").read_bytes() == hello, "standalone RomFS extraction")

    check("TMD" in run("info", "-i", cia_out / "tmd.bin").stdout, "TMD info")
    check("Ticket" in run("info", "-i", cia_out / "tik.bin").stdout, "ticket info")
    check("verification passed" in run("verify", "-i", cia_out / "tmd.bin").stdout,
          "standalone TMD verification")
    check("verification passed" in run("verify", "-i", cia_out / "tik.bin").stdout,
          "standalone ticket verification")

    firm_payload = b"FIRM section payload\n" * 10
    firm_header = bytearray(0x200)
    firm_header[0:4] = b"FIRM"
    struct.pack_into("<IIII", firm_header, 0x40, 0x200, 0x08000000, len(firm_payload), 0)
    firm_header[0x50:0x70] = sha256(firm_payload)
    firm = ROOT / "firm.bin"
    firm.write_bytes(bytes(firm_header) + firm_payload)
    firm_info = run("info", "-i", firm, "--type", "firm").stdout
    check("FIRM" in firm_info, "FIRM info")
    check("verification passed" in run("verify", "-i", firm, "--type", "firm").stdout,
          "FIRM verification")
    firm_out = ROOT / "firm_out"
    run("extract", "-i", firm, "-o", firm_out, "--type", "firm")
    check((firm_out / "section0.bin").read_bytes() == firm_payload, "FIRM section extraction")

    unsigned = ROOT / "unsigned.cxi"
    run("build", "--ncch", "-o", unsigned, "--code", ROOT / "code.bin",
        "--programid", "0x0004000000123400", "--no-sign")
    check("verification passed" in run("verify", "-i", unsigned).stdout,
          "unsigned NCCH verification")

    rsf = ROOT / "test.rsf"
    rsf.write_text(
        "TitleInfo:\n"
        "  TitleId: 0x0004000000123400\n"
        "  TitleVersion: 1234\n"
        "BasicInfo:\n"
        "  CompanyCode: \"01\"\n"
        "  ProductCode: \"CTR-P-RSF\"\n"
        "  ContentType: Application\n"
        "Option:\n"
        "  UseOnSD: true\n"
        "SystemControlInfo:\n"
        "  StackSize: 0x20000\n"
        "  SaveDataSize: 0x0\n",
        encoding="utf-8")
    rsf_cxi = ROOT / "rsf.cxi"
    run("build", "--ncch", "-o", rsf_cxi, "--code", ROOT / "code.bin", "--rsf", rsf)
    rsf_info = run("info", "-i", rsf_cxi).stdout
    check("0x0004000000123400" in rsf_info, "RSF title ID")
    check("Maker code:     01" in rsf_info, "RSF maker code")
    check("Product code:   CTR-P-RSF" in rsf_info, "RSF product code")
    check("Stack size:     0x20000" in rsf_info, "RSF stack size")

    rsf_cia = ROOT / "rsf.cia"
    run("build", "--cia", "-o", rsf_cia, "-i", f"{rsf_cxi}:0:0", "--rsf", rsf)
    check("Title version:  0x04d2" in run("info", "-i", rsf_cia).stdout,
          "RSF title version")

    dlc = ROOT / "dlc.cia"
    run("build", "--cia", "-o", dlc, "-i", f"{cxi}:0:0",
        "--titleid", "0x0004000000123400", "--dlc", "--rand")
    dlc_info = run("info", "-i", dlc).stdout
    check("Title type:     0x00000080" in dlc_info, "DLC title type")
    check("Title key:      00000000000000000000000000000000" not in dlc_info,
          "random title key")

    wide = ROOT / "wide.cci"
    wide_header = bytearray(0x200)
    wide_header[0x100:0x104] = b"NCSD"
    struct.pack_into("<I", wide_header, 0x104, 0x100000)
    struct.pack_into("<Q", wide_header, 0x108, 0x0004000000123400)
    wide_header[0x110] = 1
    wide_header[0x118] = 2
    struct.pack_into("<II", wide_header, 0x120, 0x12345678, 1)
    wide.write_bytes(wide_header)
    wide_info = run("info", "-i", wide, "--type", "ncsd").stdout
    check("offset=0x12345678" in wide_info, "32-bit CCI partition offset")

    print("all 3dstool synthetic tests passed")


if __name__ == "__main__":
    try:
        main()
    finally:
        shutil.rmtree(ROOT, ignore_errors=True)
