# 3dstool

A unified C++17 command-line tool for Nintendo 3DS container formats. It reads,
extracts, verifies and builds NCCH/CXI/CFA, CCI/NCSD, CIA, TMD, Ticket, ExeFS,
RomFS (IVFC) and FIRM images.

The project is an independent C++ implementation. It is not a build of ctrtool
or makerom, and no source code from those projects is included. See
[Attribution](#attribution).

## Status

- **Unencrypted NCCH only.** AES key handling, title-key decryption and seed
  databases are accepted on the command line for compatibility but are not
  applied yet.
- **Test signatures.** New headers are signed with an embedded RSA-2048 test
  key. Verification also checks that key. Images signed by Nintendo, or by a
  key that is not embedded, are reported as `[SKIP]`, not as failures.
- **ELF conversion is not implemented.** Pass a prebuilt `.code` binary with
  `--code`.
- **RSF support is a useful subset.** Title ID, title version, company code,
  product code, content type, stack size and save-data size are read. The rest
  of a makerom RSF is ignored.

## Build

The repository vendors mbedtls (for RSA/SHA-256) and libyaml (for RSF parsing).
No system packages are required beyond a C++17 compiler and CMake.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The binary is `build/3dstool`.

## Usage

```text
3dstool <command> [options]

Commands:
  info      Show file information
  extract   Extract files and unpack containers
  verify    Verify hashes and signatures
  build     Create NCCH, CCI or CIA images
```

Run `3dstool <command> --help` for every option.

### Inspect

```sh
3dstool info -i game.cxi
3dstool info -i game.cia -v
3dstool info -i game.cci
3dstool info -i tmd.bin --type tmd
3dstool info -i ticket.bin --type tik
```

`--type` is only needed when the format cannot be detected automatically.
`-v` prints hashes, content tables and other details. `-y` verifies hashes
after printing information.

### Extract

```sh
# NCCH: ExeFS and RomFS
3dstool extract -i game.cxi -o out

# CIA: TMD, ticket, contents and footer
3dstool extract -i game.cia -o out --footer footer.bin

# CCI: each partition
3dstool extract -i game.cci -o out

# Keep raw sections and do not unpack ExeFS/RomFS
3dstool extract -i game.cxi -o out --raw
```

Extracted layouts:

```text
out/
├── header.bin
├── exheader.bin
├── exefs.bin
├── exefs/.code
├── romfs.bin
└── romfs/...
```

For a CCI, each partition is written to `partition<N>.ncch` and, unless
`--raw` is used, unpacked into `partition<N>/`. For a CIA, contents are written
to `content/<index>.ncch` and unpacked into `content/<index>/`; `tik.bin`,
`tmd.bin` and `meta.bin` are written next to the `content/` directory.

### Verify

```sh
3dstool verify -i game.cxi -v
3dstool verify -i game.cia -v
3dstool verify -i game.cci -v
3dstool verify -i romfs.bin --type romfs
```

Verification checks header signatures, ExHeader/ExeFS/RomFS hashes, the IVFC
hash tree, TMD info-record and content hashes, and ticket signatures. Standalone
`tmd.bin` and `tik.bin` files can be verified too (signature only, since the
content data is not present). The exit status is non-zero if any check fails.

### Build

#### NCCH / CXI / CFA

```sh
3dstool build --ncch -o app.cxi \
  --code app.code \
  --romfsdir romfs \
  --programid 0x0004000000123400 \
  --product CTR-P-TEST

3dstool build --cfa -o manual.cfa --romfsdir manual \
  --programid 0x0004000000123400 --content-type manual
```

Useful options:

| Option | Meaning |
| --- | --- |
| `--code <file>` | Prebuilt `.code` binary |
| `--exheader <file>` | Plaintext extended header (0x400 or 0x800 bytes) |
| `--logo <file>` | Logo region |
| `--plainrgn <file>` | Plain region |
| `--romfs <file>` | Raw RomFS (IVFC-wrapped or bare) |
| `--romfsdir <dir>` | Build RomFS from a directory |
| `--banner <file>` | Store a `banner` entry in ExeFS |
| `--icon <file>` | Store an `icon` entry in ExeFS |
| `--exefslogo` | Store the logo in ExeFS instead of the logo region |
| `--maker <code>` | Maker/company code (2 bytes) |
| `--product <code>` | Product code (up to 16 bytes) |
| `--programid <hex>` | Program ID / content ID |
| `--version <v>` | Title version as `major.minor.micro` |
| `--content-type <t>` | `app`, `system`, `manual`, `child`, `trial`, `extended` |
| `--no-sign` | Leave header signatures zeroed |

If `--exheader` is not supplied, a minimal exheader with SCI name `3dstool` and
a 0x10000 stack is generated. RomFS directories are written with sorted entries,
UTF-16LE names, both RomFS hash tables and a three-level IVFC SHA-256 tree.

#### CCI / NCSD

```sh
3dstool build --cci -o game.cci \
  -i app.cxi:0 \
  -i manual.cfa:1 \
  --titleid 0x0004000000123400
```

`-i/--content` takes `path:index`. By default all NCCH partitions are rewritten
to the first partition's program ID and re-signed with the test key. Use
`--nomodtid` to keep each NCCH's own IDs.

#### CIA

```sh
3dstool build --cia -o game.cia \
  -i app.cxi:0:0 \
  -i manual.cfa:1:1 \
  --titleid 0x0004000000123400 \
  --major 1 --minor 63 --micro 7
```

`-i/--content` takes `path:index[:id]`. The title version is
`(major << 10) | (minor << 4) | micro`; `--dver` sets the raw 16-bit value
instead. `--dlc` builds a DLC CIA and `--rand` randomises the ticket title key.

#### RSF

```sh
3dstool build --ncch -o app.cxi --code app.code --romfsdir romfs --rsf app.rsf
3dstool build --cia  -o app.cia -i app.cxi:0:0 --rsf app.rsf
```

A subset of the makerom RSF is read. Some makerom compatibility flags are
accepted: `--dlc` sets the TMD title type to DLC, `--rand` randomises the
ticket title key, and `--target`, `--devcci`, `--alignwr` and `--desc` are
currently no-ops. `--elf` is accepted but reports that ELF conversion is not
implemented.

A minimal RSF example:

```yaml
TitleInfo:
  TitleId: 0x0004000000123400
  TitleVersion: 1234
BasicInfo:
  CompanyCode: "01"
  ProductCode: "CTR-P-TEST"
  ContentType: Application
Option:
  UseOnSD: true
SystemControlInfo:
  StackSize: 0x20000
  SaveDataSize: 0x0
```

## Supported formats

| Format | Detect | Read | Extract | Verify | Build |
| --- | --- | --- | --- | --- | --- |
| NCCH / CXI / CFA | `NCCH` at 0x100 | yes | yes | yes | yes |
| CCI / NCSD | `NCSD` at 0x100 | yes | yes | yes | yes |
| CIA | header size 0x2020 | yes | yes | yes | yes |
| TMD | issuer at 0x140 | yes | yes | yes | part of CIA |
| Ticket | issuer at 0x140 | yes | yes | yes | part of CIA |
| ExeFS | 8-entry header | yes | yes | yes | yes |
| RomFS / IVFC | `IVFC` at 0 | yes | yes | yes | yes |
| FIRM | `FIRM` at 0 | yes | yes | yes | no |

## Tests

```sh
ctest --test-dir build --output-on-failure
```

The suite has two parts:

- `3dstool_common` checks the byte-order helpers, alignment, hex helpers,
  UTF-8/UTF-16 conversion and a known SHA-256 vector.
- `3dstool_synthetic` builds a small RomFS and ExeFS, then round-trips them
  through NCCH, CFA, CCI and CIA. It also covers standalone ExeFS/RomFS, TMD,
  ticket, FIRM, RSF input, `--no-sign`, CIA footers, empty files and 32-bit CCI
  partition offsets. No real 3DS dump is required.

## License

MIT. See [LICENSE](LICENSE) and [ATTRIBUTION.md](ATTRIBUTION.md) for
third-party notices and vendored-library licenses.

## Attribution

This is an independent C++ implementation. The format knowledge was informed
by the public documentation and behaviour of:

- **ctrtool** by Jakob Vik (neimod), for 3DS container layouts and extraction
  semantics.
- **makerom** by 3DSGuy / Project_CTR, for NCCH/CCI/CIA construction and the
  RomFS/IVFC layout.

No source code from those projects was copied. The embedded RSA-2048 key is a
test key generated for this repository and must not be used for production
content. See [ATTRIBUTION.md](ATTRIBUTION.md) for the full notices.

## Vendored libraries

- **mbedtls** (Apache-2.0) for RSA-2048 and SHA-256. See
  [`vendor/mbedtls/LICENSE`](vendor/mbedtls/LICENSE) and
  [`vendor/mbedtls/apache-2.0.txt`](vendor/mbedtls/apache-2.0.txt).
- **libyaml** (MIT) for RSF parsing. See
  [`vendor/libyaml/LICENSE`](vendor/libyaml/LICENSE).

Both licenses are compatible with distributing 3dstool under the MIT License.
The vendored files keep their own licenses.
