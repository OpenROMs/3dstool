# Attribution and third-party notices

3dstool is distributed under the MIT License. See [`LICENSE`](LICENSE).

## Project copyright

```text
Copyright (c) 2014 3DSGuy
Copyright (c) 2014 applestash
Copyright (c) 2015-2022 Jakcron
Copyright (c) 2026 OpenROMs contributors
```

## Upstream projects and format references

3dstool is an independent C++ implementation. The format knowledge was informed
by the public documentation and behaviour of the following MIT-licensed
projects. No source code from them is included in this repository.

### ctrtool

- Upstream: <https://github.com/Project_CTR/ctrtool>
- Authors: Jakob Vik (neimod) and Project_CTR contributors
- License: MIT
- Used for: 3DS container layouts and extraction semantics.

### makerom

- Upstream: <https://github.com/Project_CTR/makerom>
- Authors: 3DSGuy and Project_CTR contributors
- License: MIT
- Used for: NCCH/CCI/CIA construction and the RomFS/IVFC layout.

Both upstream projects are MIT-licensed, which is compatible with distributing
3dstool under the MIT License. All original 3dstool code is MIT-licensed. The
vendored libraries below retain their own licenses.

## Vendored libraries

### mbedtls

- Location: `vendor/mbedtls/`
- License: Apache License 2.0
- License files: `vendor/mbedtls/LICENSE`, `vendor/mbedtls/apache-2.0.txt`
- Used for: RSA-2048 PKCS#1 v1.5 signatures and SHA-256.

Apache-2.0 is compatible with an MIT-licensed distribution. The mbedtls files
remain under Apache-2.0; their copyright and license notices are retained. The
Apache-2.0 patent grant applies to mbedtls. The MIT license for 3dstool does not
replace or relax the Apache-2.0 terms for the vendored mbedtls code.

### libyaml

- Location: `vendor/libyaml/`
- License: MIT
- License file: `vendor/libyaml/LICENSE`
- Used for: parsing the makerom RSF (YAML) subset.

libyaml is MIT-licensed, so it is compatible with the project's MIT license.
Its copyright and permission notice are retained.

## Embedded RSA test key

The RSA-2048 key embedded in `src/testkey.inc` is a test key generated for this
repository. It is not a Nintendo production key and must not be used to sign
content for distribution or for any production purpose.

## Build and test tooling

CMake, the C++17 compiler and Python 3 are used to build and test 3dstool but
are not vendored in this repository. They are not part of the distributed
source archive's licensing terms.

## No warranty

The software is provided "as is", without warranty of any kind, as stated in
[`LICENSE`](LICENSE).
