# Data and asset provenance

| Item | Source | Pin | License / basis |
|---|---|---|---|
| `src/data/gen3_data.c` species stats, types, abilities ids, growth, egg groups, item ids, charmaps | pret/pokeemerald | 6794a61d4d2d1efdc5a8002bd0fd05ac2a06f516 | No license file. Only factual tables (numbers/ids/code points) extracted by `tools/gen_gen3_data.py`; no code or assets. Risk noted: owner should review before public release. |
| `src/data/gen2_data.c` Gen II item index → name | pret/pokecrystal `data/items/names.asm` (+ PokeAPI casing) | 96e5274b540c3b7f82be6622c18b6c419ea81f72 | Factual name list only, via `tools/gen_gen2_data.py`; same review note as pokeemerald. |
| `src/data/gen1_data.c` Gen I internal index → National Dex, Gen I base stats (incl. Special) and types | pret/pokered `data/pokemon/dex_order.asm`, `data/pokemon/base_stats/*.asm`, `constants/pokedex_constants.asm` | 1982c0c7c5fee5ce28c6e3406cca1f4dc6b2b9c7 | Factual numbers only, via `tools/gen_gen1_data.py`. |
| Gen I save offsets (`src/core/gen1.c`) | symbol tables of pret/pokered 1982c0c7 (Red, Blue) / pret/pokeyellow b452f2ab built with rgbds 1.0.4 | see docs/GEN1_SAVE_LAYOUT.md | Numbers only; the built ROMs were deleted and are not distributed. |
| Gen II save offsets (`src/core/gen2.c`) | symbol tables of pret/pokegold 5141f8d2 / pret/pokecrystal 96e5274b built with rgbds 1.0.4 | see docs/GEN2_SAVE_LAYOUT.md | Numbers only; the built ROMs were deleted and are not distributed. |
| Species, move, ability, nature, type names (EN + JA) | PokeAPI/pokeapi CSVs | 8ad646541e6b13fd4a51734ea7444bfd4da224be | BSD-3-Clause, LICENSES/PokeAPI-BSD-3-Clause.txt. Names are trademarks of their owners. |
| Fonts 6×12, 8×16, 12×24 | fcambus/spleen | 64aa9c9e (see font_data.c header) | BSD-2-Clause, LICENSES/Spleen-BSD-2-Clause.txt |
| Japanese glyphs (kana + every character in the JP name tables), 12×12 and 16×16 | Shinonome shnmk12/shnmk16 via Ubuntu `xfonts-shinonome` 1:0.9.11-7 | – | Public domain (authors waive enforcement), LICENSES/Shinonome-PublicDomain.txt |
| ♂ ♀ ★ ▶ ◀ ▲ ▼ ● glyphs where Spleen lacks them | original (tools/gen_font.py) | – | PokéOS |
| Themes, icons, Pokémon tokens | original procedural drawing code | – | PokéOS |
| Test fixtures | generated (`gen3_synth.c`, header-only ROM stubs) | – | synthetic, OT "SYNTH" |
| Screenshots in docs/ | rendered from synthetic demo | – | PokéOS |

Machine-readable manifest: `manifests/gen3_data_provenance.json`.
No sprites, cries, music, box art, ROMs or BIOS are included anywhere.
