pkgname=trazo
pkgver=0.7.1
pkgrel=12
pkgdesc='Handwriting and text annotations saved directly in PDF files'
arch=('x86_64' 'aarch64')
license=('AGPL-3.0-or-later')
depends=('python' 'python-cryptography' 'glibc' 'libgcc' 'libstdc++' 'qt6-base>=6.9' 'qt6-declarative>=6.9' 'qt6-svg' 'qt6-wayland' 'ttf-dejavu' 'desktop-file-utils' 'libmupdf>=1.28.5' 'xdg-desktop-portal')
makedepends=('gcc' 'make' 'pkgconf')
checkdepends=('poppler-qt6')
optdepends=('xdg-desktop-portal-gtk: file chooser for GTK and standalone window managers'
            'xdg-desktop-portal-kde: file chooser for Plasma'
            'xdg-desktop-portal-gnome: file chooser for GNOME'
            'texlive-bin: forward and inverse LaTeX search')
options=('!debug')
source=("trazo-${pkgver}.tar.gz")
sha256sums=('273d914979b59df280dead855f351e180e5a15560f5c3f7ec1795d1633e37388')

build() {
    cd "${srcdir}/trazo-${pkgver}"
    TRAZO_MUPDF=system bin/build "QMAKE_CXXFLAGS+=$CXXFLAGS" "QMAKE_LFLAGS+=$LDFLAGS"
}

check() {
    cd "${srcdir}/trazo-${pkgver}"
    TRAZO_MUPDF=system bin/test
    python3 tests/queryai_test.py
}

package() {
    cd "${srcdir}/trazo-${pkgver}"
    install -Dm755 build/trazo "${pkgdir}/usr/bin/trazo"
    install -Dm644 pkgbuild/trazo.desktop "${pkgdir}/usr/share/applications/trazo.desktop"
    install -Dm644 pkgbuild/trazo.svg "${pkgdir}/usr/share/icons/hicolor/scalable/apps/trazo.svg"
    install -Dm644 LICENSE "${pkgdir}/usr/share/licenses/trazo/LICENSE"
    install -Dm644 src/mathjax/LICENSE "${pkgdir}/usr/share/licenses/trazo/MathJax-Apache-2.0.txt"
    install -Dm644 THIRD_PARTY.md "${pkgdir}/usr/share/licenses/trazo/THIRD_PARTY.md"
    install -Dm644 runtime/licenses/Omasnap-MIT.txt "${pkgdir}/usr/share/licenses/trazo/Omasnap-MIT.txt"
    install -Dm644 README.md "${pkgdir}/usr/share/doc/trazo/README.md"
    install -Dm644 docs/INSTALL.md "${pkgdir}/usr/share/doc/trazo/INSTALL.md"
    install -Dm644 docs/COVERAGE.md "${pkgdir}/usr/share/doc/trazo/docs/COVERAGE.md"
    install -Dm644 docs/BENCHMARK.md "${pkgdir}/usr/share/doc/trazo/docs/BENCHMARK.md"
    install -Dm644 docs/TRACKPAD.md "${pkgdir}/usr/share/doc/trazo/docs/TRACKPAD.md"
    install -Dm644 docs/CHEATSHEET.md "${pkgdir}/usr/share/doc/trazo/docs/CHEATSHEET.md"
    install -Dm644 docs/OPEN_SOURCE.md "${pkgdir}/usr/share/doc/trazo/docs/OPEN_SOURCE.md"
    for image in editor.png cuadro-texto.png seleccion-anotaciones.png; do
        install -Dm644 "docs/${image}" "${pkgdir}/usr/share/doc/trazo/docs/${image}"
    done
}
