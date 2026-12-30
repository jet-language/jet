# Built-in ui fonts

`core.ui.font` draws with Atkinson Hyperlegible Next 2.001, the Braille
Institute's typeface. It ships in the Regular (400) and Bold (700) weights,
as static TrueType (glyf) builds.

- The fonts are `AtkinsonHyperlegibleNext-Regular.ttf` and `AtkinsonHyperlegibleNext-Bold.ttf`.
  They come from
  `https://raw.githubusercontent.com/googlefonts/atkinson-hyperlegible-next/7925f50f649b3813257faf2f4c0b381011f434f1/fonts/ttf/`,
  the commit Google Fonts publishes.
- `NotoSansArabic-Regular.ttf` is Noto Sans Arabic 2.012, unchanged, from
  `NotoSansArabic/googlefonts/ttf/` in the release archive
  `https://github.com/notofonts/arabic/releases/download/NotoSansArabic-v2.012/NotoSansArabic-v2.012.zip`.
  It draws the Arabic letters of a text the built-in face lacks.
- `NotoEmoji-Regular.ttf` draws the emoji, in one color. It is made from
  `ofl/notoemoji/NotoEmoji[wght].ttf` of `https://github.com/google/fonts` at
  commit b979dba422e445492b0eb9951ac52ee0b4d648c3 (SHA-256
  de6c18832938afc99caf132b39d6a30a19bac7f2e812e28db2535b4608d27551) with
  fontTools 4.61.1: `fonttools varLib.instancer FONT wght=400`, then
  `fonttools subset --unicodes='*' --glyphs='*' --layout-features='*'
  --no-hinting --drop-tables+=DSIG,STAT`, which keeps every glyph and rule.
- `Layout.bin` holds the Unicode properties line layout needs (direction,
  Arabic joining, mirrored and paired brackets).
  `Tools/Agent/UnicodeTables.jet` writes it from `Tests/Data/Unicode/Ucd`.
- `OFL.txt` is the SIL Open Font License 1.1, the license of all four fonts,
  with the copyright line of each. None declares a Reserved Font Name.

`SHA256SUMS` pins every vendored file. `Core/UI/FontData.jet` embeds the
files with `embed_bytes` and `embed_file` when the compiler builds, so the
installed toolchain carries them and Jet programs never read them at runtime.
The `ui_font` cases check every metric, outline and kerning pair of the
Atkinson faces, and shaped Arabic and emoji lines, against FreeType
and HarfBuzz, so a changed file fails them.

To move to a new release, replace the files, update `SHA256SUMS`
(`sha256sum -c SHA256SUMS` in this directory verifies it) and the release
numbers in this file. Then take the new expected outputs of the
`Tests/Cases/UIFont` cases from FreeType and HarfBuzz, not from Jet.
