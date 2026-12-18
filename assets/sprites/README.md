# Sprite pack (built locally, not in git)

PokéOS draws Pokémon from one file, `pokeos-sprites.pak`, made by

    python3 tools/fetch_sprites.py        # needs Python 3.8+ and Pillow

It downloads only the sprites PokéOS uses from
[PokeAPI/sprites](https://github.com/PokeAPI/sprites) at a pinned commit and
converts them to 16-colour 4bpp tiles: for #1-386 the Gen III set (Emerald
fronts, shiny fronts, Gen III icons, Emerald idle animations for the Buddy,
Unown forms); for the Pokédex-only species #387-1025 the default 96x96 pixel
sprites, shiny sprites and Gen VII icons where they exist.
High-resolution artwork and other generations are never fetched.

    assets/sprites/
      README.md                  this file (the only one in git)
      cache/<commit>/...         downloaded PNGs, same paths as upstream
      pokeos-sprites.pak         the pack (about 5.5 MB; --no-anim saves ~2.9 MB)
      manifest.txt               source commit, sha256, counts, missing files

`firmware/build.sh pokeos` installs the pack as
`/usr/share/pokeos/sprites.pak` when it exists. PokéOS also reads
`PokeOS/sprites.pak` on the SD card (takes priority, no reflash needed) and
`$POKEOS_SPRITES` on a desktop build. Without a pack, or for anything a pack
lacks, coloured type tokens are drawn.

All images are copyright The Pokémon Company. The pack is for the owner's own
device: it is git-ignored, must not be committed and an image built with it
must not be published.

Options: `--offline` (rebuild from cache), `--source DIR` (local
PokeAPI/sprites checkout), `--max-frames N` (default 4), `--no-anim`,
`--anim-shiny`, `--commit SHA`.
