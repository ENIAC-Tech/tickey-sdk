# FreeType upstream provenance

- Version: 2.14.3
- Archive: `freetype-2.14.3.tar.xz`
- Official Savannah mirror: https://download-mirror.savannah.gnu.org/releases/freetype/freetype-2.14.3.tar.xz
- SHA-256: `36bc4f1cc413335368ee656c42afca65c5a3987e8768cc28cf11ba775e785a5f`

The vendored tree retains the upstream headers, the base/SFNT/TrueType/smooth
source directories needed by the shared build, and upstream license/version
metadata.  Optional font drivers, image codecs, shaping, and compression source
directories are intentionally omitted.

The upstream `include/dlg` headers and `src/dlg` implementation are also
omitted.  They belong to the optional `FT_DEBUG_LOGGING` integration, which is
disabled by the upstream default and is not part of the shared source manifest.
This keeps the vendored runtime independent of dlg and its Boost Software
License 1.0 terms.
