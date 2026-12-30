# Licensing

Copyright (C) 2026 djultra64. Newly authored Blocksphere code is licensed under
the GNU General Public License, version 3 or (at your option) any later version
(SPDX: GPL-3.0-or-later). See ../LICENSE for the full terms.

This grant does not relicense upstream components or original game material.
Each upstream component retains its own copyright and license.
The owner-supplied branding images are not original game assets and are not
included in the code license grant. Original ROM data and generated game code
are not distributed.

The collected upstream inventory is ../THIRD_PARTY_NOTICES.md. Additional
release-specific texts in this folder cover SDL2 2.26.3 (Windows), SDL2 2.30.12
(Linux), SDL2 2.30.11 (macOS, same license text as 2.30.12),
nlohmann/json 3.12.0, and DXC compiler commit
0dc8d9060df41901dbfa5ad7190da03e33d09518 (Windows).

The Windows public package includes dxcompiler.dll and dxil.dll from the
official Microsoft DXC v1.8.2505.1 distribution (binary version 1.8.2505.32).
The new release-specific MIT, LLVM, and Microsoft terms are preserved in the
DXC-1.8.2505.1-* files. These terms apply to those separate libraries; they
are not relicensed under GPL. Use and redistribution of the Microsoft signing
library are subject to its accompanying Microsoft terms. The historical older
compiler notice is retained as development provenance.

The Windows public package also includes msvcp140.dll, vcruntime140.dll, and
vcruntime140_1.dll in lib/. They are unmodified Microsoft Visual C++ 2022
runtime files (MSVC 14.44, x64) listed as Distributable Code for Visual Studio
2022 (https://learn.microsoft.com/visualstudio/releases/2022/redistribution).
They are shipped only because the DXC libraries need them, remain subject to
the Microsoft Software License Terms, and are not relicensed under GPL.
