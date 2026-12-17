# Data and asset provenance

| Item | Source | Pin | License / basis |
|---|---|---|---|
| `src/data/gen3_data.c` species stats, types, abilities ids, growth, egg groups, item ids, charmaps | pret/pokeemerald | 6794a61d4d2d1efdc5a8002bd0fd05ac2a06f516 | No license file. Only factual tables (numbers/ids/code points) extracted by `tools/gen_gen3_data.py`; no code or assets. Risk noted: owner should review before public release. |
| Species, move, ability, nature, type names (EN + JA) | PokeAPI/pokeapi CSVs | 8ad646541e6b13fd4a51734ea7444bfd4da224be | BSD-3-Clause, LICENSES/PokeAPI-BSD-3-Clause.txt. Names are trademarks of their owners. |
| Fonts 6×12, 8×16, 12×24 | fcambus/spleen | 64aa9c9e (see font_data.c header) | BSD-2-Clause, LICENSES/Spleen-BSD-2-Clause.txt |
| Japanese glyphs (kana + every character in the JP name tables), 12×12 and 16×16 | Shinonome shnmk12/shnmk16 via Ubuntu `xfonts-shinonome` 1:0.9.11-7 | – | Public domain (authors waive enforcement), LICENSES/Shinonome-PublicDomain.txt |
| ♂ ♀ ★ ▶ ◀ ▲ ▼ ● glyphs where Spleen lacks them | original (tools/gen_font.py) | – | PokéOS |
| Themes, icons, Pokémon tokens | original procedural drawing code | – | PokéOS |
| Test fixtures | generated (`gen3_synth.c`, header-only ROM stubs) | – | synthetic, OT "SYNTH" |
| Screenshots in docs/ | rendered from synthetic demo | – | PokéOS |

Machine-readable manifest: `manifests/gen3_data_provenance.json`.
No sprites, cries, music, box art, ROMs or BIOS are included anywhere.
