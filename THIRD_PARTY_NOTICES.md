# Third-party software

BitFly source is MIT licensed. Dependencies retain their own licenses.

| Component | Version baseline | License / source |
|---|---|---|
| Qt Core, GUI, Quick, Quick Controls 2, Network, SQL, Test | 6.8.3 | LGPL-3.0 or GPL/commercial; [source and licenses](https://code.qt.io/cgit/qt/qt5.git/tree/?h=v6.8.3) |
| libtorrent-rasterbar | 2.0.11 | BSD-3-Clause; [source](https://github.com/arvidn/libtorrent/tree/v2.0.11) |
| Boost | 1.86.0 baseline | Boost Software License 1.0; [source](https://www.boost.org/users/history/version_1_86_0.html) |
| OpenSSL (TLS trackers) | selected by toolchain lock | Apache-2.0 for 3.x; [source](https://github.com/openssl/openssl) |
| SQLite (Qt SQL plugin) | Qt bundled version | Public domain; [source](https://www.sqlite.org/copyright.html) |
| Velopack (direct Windows builds with updates enabled) | 1.2.161 | MIT, [source](https://github.com/velopack/velopack/tree/1.2.161) |
| MinGW runtime, when distributed | Qt matching 13.1 | GCC GPL with runtime library exception and mingw-w64 licenses |

Qt must be dynamically linked in distributed packages. Users may replace the Qt
libraries with compatible modified builds. BitFly does not prohibit reverse
engineering needed to debug such modifications. Distributors must include all
applicable Qt and bundled third-party notices and provide corresponding source
or a compliant source offer under the licenses. Include the exact SDK license
files in the package, not just this summary. Qt tool modules used only during
building are not automatically runtime dependencies. Audit the deployed plugin
set before publishing. Release license auditing remains a required gate.

VLC is discovered on the user's machine and is not bundled. VLC branding and
licensing belong to VideoLAN. BitFly is not affiliated with VideoLAN.

## Velopack

Copyright © 2021 Caelan Sayler
Copyright © 2024 Velopack Ltd.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
DEALINGS IN THE SOFTWARE.
