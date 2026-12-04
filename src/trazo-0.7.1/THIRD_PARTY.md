# Third-party notices

Trazo is licensed under AGPL-3.0-or-later.

Copyright (C) 2026 Alejandro Rodríguez Santos and contributors for original
Trazo contributions. Third-party portions retain their own notices and terms.
See `docs/OPEN_SOURCE.md` for the inventory and unresolved pre-publication checks.

## Sioyek: functional inspiration

Sioyek, by ahrm and contributors, is the documented functional reference for
keyboard reading, command names, marks, highlight types, portals and references.
Its repository includes the GNU GPL version 3 license:
https://github.com/ahrm/sioyek/blob/main/LICENSE
Documentation: https://sioyek-documentation.readthedocs.io/en/latest/usage.html

This acknowledgement records functional inspiration, not a claim that Trazo is
a fork, nor a complete source-provenance audit. No directly reused Sioyek files
are identified in the current local provenance records. Before a public release,
any copied or adapted portions must be identified with their original notices,
revision and applicable GPL terms; acknowledgement alone is not a substitute.

## Qt 6

Trazo uses Qt Core, GUI, QML, Quick, Quick Controls, DBus, Concurrent, Network
and SVG from system packages. Qt offers LGPLv3/GPLv3/commercial options depending
on the module and version. Check the exact packages and their third-party notices
before redistributing Qt libraries; this source kit does not bundle them.
Official licensing documentation: https://doc.qt.io/qt-6/licensing.html

The Arch source installation kit does not redistribute the MuPDF or cmark-gfm
shared libraries. Its PKGBUILD uses the destination system packages. The runtime
notices below describe the optional libraries used in this development checkout.

## MuPDF 1.28.5

Copyright Artifex Software, Inc. MuPDF is licensed under AGPL-3.0-or-later.
The runtime in this delivery is the unmodified Arch/Omarchy `libmupdf 1.28.5-2`
shared library. Corresponding source and notices:
https://github.com/ArtifexSoftware/mupdf/tree/1.28.5
https://artifex.com/licensing/

## cmark-gfm 0.29.0.gfm.13

The optional development runtime described by the original delivery used the
unmodified Arch/Omarchy `cmark-gfm 0.29.0.gfm.13-2` shared libraries. This is not
a direct dependency in the current `trazo.pro` or Arch recipe. Full copyright
notices are retained in `runtime/licenses/cmark-gfm-COPYING`.
Source: https://github.com/github/cmark-gfm/tree/0.29.0.gfm.13

## Omarchy application templates

`src/theme.*` and `src/translator.*` were adapted from the Omarchy app templates,
which attribute their implementation to Omacut and Monologue.

MIT License

Copyright (c) David Heinemeier Hansson

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Omasnap geometry

`src/figuregeometry.cpp` and `src/cursor.svg` adapt Omasnap's calibrated arrow paths, arrow styles,
open arrowheads, and constrained endpoints. Copyright (c) 2026 Tobi Lütke.
MIT license: `runtime/licenses/Omasnap-MIT.txt`.
Source: https://github.com/omacom/omasnap (recorded revision in docs/COVERAGE.md).

## MathJax 3.2.2

The offline chat formula renderer bundles MathJax and TeX font outlines under
Apache-2.0, with the Apache-2.0 mhchem parser. Full license and reproducible
build inputs: `src/mathjax/`. Source: https://github.com/mathjax/MathJax-src/tree/3.2.2
No JavaScript package manager is required to build or run Trazo.
