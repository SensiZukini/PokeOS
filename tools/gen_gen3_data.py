#!/usr/bin/env python3
"""Generate PokéCore's compact Gen III rule tables (src/data/gen3_data.c).

Inputs (pinned in manifests/source_lock.json):
  * pret/pokeemerald  -- Gen III internal species order, national dex mapping,
                         base stats, types, abilities, gender ratio, growth
                         rate, catch rate, egg groups, item IDs, charmaps.
  * PokeAPI/pokeapi   -- English (lang 9) and Japanese katakana (lang 1,
                         ja-Hrkt) display names for species, moves,
                         abilities, natures and types (BSD-3-Clause).

Only factual game-mechanics tables and names are extracted; no code, art or
audio is copied.  The generated file records the source commits.

Usage: gen_gen3_data.py <pokeemerald_dir> <pokeapi_dir> <out.c> <provenance.json>
"""
import csv
import json
import re
import subprocess
import sys
from pathlib import Path


def git_rev(path):
    try:
        return subprocess.check_output(["git", "-C", str(path), "rev-parse", "HEAD"], text=True).strip()
    except Exception:
        return "unknown"


def parse_defines(path, prefix):
    out = {}
    for line in Path(path).read_text().splitlines():
        m = re.match(r"#define\s+(%s\w+)\s+(\S+)" % prefix, line)
        if m:
            val = m.group(2)
            try:
                out[m.group(1)] = int(val, 0)
            except ValueError:
                if val in out:
                    out[m.group(1)] = out[val]
    return out


def parse_enum(path, first_name):
    """Parse a C enum body that starts with first_name; supports `= value`."""
    text = Path(path).read_text()
    text = re.sub(r"//.*", "", text)
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    start = text.index(first_name)
    body = text[start:text.index("}", start)]
    out, cur = {}, -1
    for tok in body.split(","):
        tok = tok.strip()
        if not tok:
            continue
        if "=" in tok:
            name, val = [t.strip() for t in tok.split("=", 1)]
            cur = int(val, 0) if re.match(r"^(0x)?[0-9a-fA-F]+$", val) else out[val]
        else:
            name = tok
            cur += 1
        out[name] = cur
    return out


def load_csv(path):
    with open(path, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def names_by_lang(rows, id_key, lang):
    return {int(r[id_key]): r["name"] for r in rows if r["local_language_id"] == str(lang)}


def c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def parse_charmap(path):
    """Returns (western[256], japanese[256]) single-byte decode tables."""
    west, jp = [None] * 256, [None] * 256
    table = west
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        if line.startswith("@ Hiragana"):
            table = jp
        m = re.match(r"^'(.+)'\s*=\s*([0-9A-F]{2})\s*(@.*)?$", line)
        if not m:
            continue
        ch, code = m.group(1), int(m.group(2), 16)
        if ch == "\\n":
            continue
        if ch == "\\'":
            ch = "'"
        if table[code] is None:
            table[code] = ch
    # Japanese table shares digits/punctuation in the 0xA0+ range with the
    # western one where pokeemerald does not list them separately.
    for i in range(0xA1, 0xF7):
        if jp[i] is None and west[i] is not None and i >= 0xA1 and i <= 0xAA:
            jp[i] = west[i]
    west[0x00] = " "
    jp[0x00] = "\u3000"
    return west, jp


def main():
    em, api, out_c, out_prov = map(Path, sys.argv[1:5])
    csvd = api / "data/v2/csv"

    species = parse_defines(em / "include/constants/species.h", "")
    num_species = species["NUM_SPECIES"]  # 412 (== SPECIES_EGG)
    natdex = parse_enum(em / "include/constants/pokedex.h", "NATIONAL_DEX_NONE")
    types = parse_defines(em / "include/constants/pokemon.h", "TYPE_")
    growth = parse_defines(em / "include/constants/pokemon.h", "GROWTH_")
    eggs = parse_defines(em / "include/constants/pokemon.h", "EGG_GROUP_")
    abilities = parse_defines(em / "include/constants/abilities.h", "ABILITY_")
    items = parse_enum(em / "include/constants/items.h", "ITEM_NONE")

    info_text = (em / "src/data/pokemon/species_info.h").read_text()
    entries = {}
    for m in re.finditer(r"\[(SPECIES_\w+)\]\s*=\s*\{((?:(?!\[SPECIES_).)*?)\n    \},?", info_text, re.S):
        body = m.group(2)

        def field(name):
            mm = re.search(r"\.%s\s*=\s*([^,\n]+)" % name, body)
            return mm.group(1).strip() if mm else None

        def pair(name):
            mm = re.search(r"\.%s\s*=\s*\{\s*(\w+)\s*,\s*(\w+)\s*,?\s*\}" % name, body)
            return (mm.group(1), mm.group(2)) if mm else None

        g = field("genderRatio")
        if g is None:
            continue
        if g == "MON_MALE":
            gr = 0
        elif g == "MON_FEMALE":
            gr = 254
        elif g == "MON_GENDERLESS":
            gr = 255
        else:
            pct = float(re.search(r"PERCENT_FEMALE\(([\d.]+)\)", g).group(1))
            gr = min(254, int((pct * 255) / 100))
        t = pair("types")
        a = pair("abilities")
        e = pair("eggGroups")
        entries[m.group(1)] = dict(
            hp=int(field("baseHP")), atk=int(field("baseAttack")), df=int(field("baseDefense")),
            spe=int(field("baseSpeed")), spa=int(field("baseSpAttack")), spd=int(field("baseSpDefense")),
            t1=types[t[0]], t2=types[t[1]], a1=abilities[a[0]], a2=abilities[a[1]],
            gender=gr, growth=growth[field("growthRate")], catch=int(field("catchRate")),
            e1=eggs[e[0]], e2=eggs[e[1]], exp=int(field("expYield")),
        )

    # Internal species -> national dex via SPECIES_TO_NATIONAL table
    inv_species = {v: k for k, v in species.items() if k.startswith("SPECIES_") and v <= num_species}
    nat_of = {}
    for i in range(1, num_species):
        name = inv_species.get(i)
        if name is None:
            continue
        key = "NATIONAL_DEX_" + name[len("SPECIES_"):]
        nat_of[i] = natdex.get(key, 0)  # OLD_UNOWN_* placeholders -> 0

    sp_names = load_csv(csvd / "pokemon_species_names.csv")
    en_sp, ja_sp = names_by_lang(sp_names, "pokemon_species_id", 9), names_by_lang(sp_names, "pokemon_species_id", 1)
    mv = load_csv(csvd / "move_names.csv")
    en_mv, ja_mv = names_by_lang(mv, "move_id", 9), names_by_lang(mv, "move_id", 1)
    ab = load_csv(csvd / "ability_names.csv")
    en_ab, ja_ab = names_by_lang(ab, "ability_id", 9), names_by_lang(ab, "ability_id", 1)
    nat_rows = load_csv(csvd / "natures.csv")
    nn = load_csv(csvd / "nature_names.csv")
    en_nn, ja_nn = names_by_lang(nn, "nature_id", 9), names_by_lang(nn, "nature_id", 1)
    tn = load_csv(csvd / "type_names.csv")
    en_tn, ja_tn = names_by_lang(tn, "type_id", 9), names_by_lang(tn, "type_id", 1)

    # Gen III type order (pokeemerald) -> PokeAPI type ids
    gen3_types = ["NORMAL", "FIGHTING", "FLYING", "POISON", "GROUND", "ROCK", "BUG", "GHOST", "STEEL",
                  "MYSTERY", "FIRE", "WATER", "GRASS", "ELECTRIC", "PSYCHIC", "ICE", "DRAGON", "DARK"]
    api_type_ids = {"NORMAL": 1, "FIGHTING": 2, "FLYING": 3, "POISON": 4, "GROUND": 5, "ROCK": 6, "BUG": 7,
                    "GHOST": 8, "STEEL": 9, "FIRE": 10, "WATER": 11, "GRASS": 12, "ELECTRIC": 13,
                    "PSYCHIC": 14, "ICE": 15, "DRAGON": 16, "DARK": 17, "MYSTERY": 10001}
    for k in gen3_types:
        assert types["TYPE_" + k] == gen3_types.index(k), k

    # Items: names from pokeemerald (Gen III spelling), title-cased for display.
    items_text = (em / "src/data/items.h").read_text()
    item_names = {}
    for m in re.finditer(r"\[(ITEM_\w+)\]\s*=\s*\{\s*\.name\s*=\s*_\(\"(.*?)\"\)", items_text, re.S):
        if m.group(1) in items:
            item_names[items[m.group(1)]] = m.group(2)
    n_items = items["ITEMS_COUNT"]

    def disp(s):
        s = s.replace("POKé", "Poké").replace("POKe", "Poké")
        words = []
        for w in s.split(" "):
            if w in ("HP", "PP", "TM", "HM", "EXP.", "SS", "TV", "UP", "X"):
                words.append(w.replace("UP", "Up"))
            elif re.match(r"^(TM|HM)\d+$", w):
                words.append(w)
            else:
                words.append(w[:1] + w[1:].lower())
        return " ".join(words)

    west, jp = parse_charmap(em / "charmap.txt")

    L = []
    L.append("/* GENERATED by tools/gen_gen3_data.py -- do not edit.")
    L.append(" * Sources: pret/pokeemerald@%s (mechanics tables, charmaps)" % git_rev(em))
    L.append(" *          PokeAPI/pokeapi@%s (EN/JA display names, BSD-3-Clause)" % git_rev(api))
    L.append(" * Pokémon and Pokémon character names are trademarks of Nintendo. */")
    L.append('#include "data/gen3_data.h"')
    L.append("")
    L.append("const gen3_species_info_t gen3_species[GEN3_NUM_SPECIES] = {")
    for i in range(0, num_species):
        name = inv_species.get(i)
        e = entries.get(name) if name else None
        nat = nat_of.get(i, 0)
        if e is None or nat == 0:
            L.append("    /* %3d */ {0}," % i)
            continue
        L.append("    /* %3d */ {%d, {%d,%d,%d,%d,%d,%d}, {%d,%d}, {%d,%d}, %d, %d, %d, {%d,%d}, %d}," % (
            i, nat, e["hp"], e["atk"], e["df"], e["spe"], e["spa"], e["spd"], e["t1"], e["t2"],
            e["a1"], e["a2"], e["gender"], e["growth"], e["catch"], e["e1"], e["e2"], e["exp"]))
    L.append("};")
    L.append("")
    # national -> internal
    inv_nat = {}
    for i, n in nat_of.items():
        if n:
            inv_nat[n] = i
    L.append("const uint16_t gen3_national_to_internal[GEN3_NATIONAL_MAX + 1] = {")
    L.append("    0," + ",".join(str(inv_nat[n]) for n in range(1, 387)))
    L.append("};")
    L.append("")
    L.append("const char *const pk_species_name_en[PK_NATIONAL_MAX + 1] = {\n    \"\",")
    nat_max = 386
    L.append(",\n".join("    " + c_str(en_sp[n]) for n in range(1, nat_max + 1)))
    L.append("};")
    L.append("const char *const pk_species_name_ja[PK_NATIONAL_MAX + 1] = {\n    \"\",")
    L.append(",\n".join("    " + c_str(ja_sp[n]) for n in range(1, nat_max + 1)))
    L.append("};")
    L.append("")
    L.append("const char *const gen3_move_name_en[GEN3_NUM_MOVES] = {\n    \"-\",")
    L.append(",\n".join("    " + c_str(en_mv[n]) for n in range(1, 355)))
    L.append("};")
    L.append("const char *const gen3_move_name_ja[GEN3_NUM_MOVES] = {\n    \"-\",")
    L.append(",\n".join("    " + c_str(ja_mv[n]) for n in range(1, 355)))
    L.append("};")
    L.append("const char *const gen3_ability_name_en[GEN3_NUM_ABILITIES] = {\n    \"-\",")
    L.append(",\n".join("    " + c_str(en_ab[n]) for n in range(1, 78)))
    L.append("};")
    L.append("const char *const gen3_ability_name_ja[GEN3_NUM_ABILITIES] = {\n    \"-\",")
    L.append(",\n".join("    " + c_str(ja_ab[n]) for n in range(1, 78)))
    L.append("};")
    # Natures: Gen III order is game_index
    by_gi = sorted(nat_rows, key=lambda r: int(r["game_index"]))
    stat_map = {"2": 0, "3": 1, "4": 3, "5": 4, "6": 2}  # pokeapi stat id -> atk,def,spe,spa,spd index
    L.append("const gen3_nature_t gen3_natures[25] = {")
    for r in by_gi:
        nid = int(r["id"])
        inc, dec = r["increased_stat_id"], r["decreased_stat_id"]
        L.append("    {%s, %s, %d, %d}," % (c_str(en_nn[nid]), c_str(ja_nn[nid]),
                                            stat_map[inc] if inc != dec else -1,
                                            stat_map[dec] if inc != dec else -1))
    L.append("};")
    L.append("const char *const gen3_type_name_en[GEN3_NUM_TYPES] = {")
    L.append(",".join(c_str(en_tn.get(api_type_ids[t], "???")) for t in gen3_types))
    L.append("};")
    L.append("const char *const gen3_type_name_ja[GEN3_NUM_TYPES] = {")
    L.append(",".join(c_str(ja_tn.get(api_type_ids[t], "？？？")) for t in gen3_types))
    L.append("};")
    L.append("const char *const gen3_item_name[GEN3_NUM_ITEMS] = {")
    for i in range(n_items):
        nm = item_names.get(i, "")
        if nm.startswith("?"):
            nm = ""
        L.append("    " + c_str(disp(nm)) + ",")
    L.append("};")
    L.append("const char *const gen3_charmap_west[256] = {")
    L.append(",".join(c_str(c) if c else "NULL" for c in west))
    L.append("};")
    L.append("const char *const gen3_charmap_jp[256] = {")
    L.append(",".join(c_str(c) if c else "NULL" for c in jp))
    L.append("};")
    out_c.write_text("\n".join(L) + "\n", encoding="utf-8")

    hdr = out_c.with_suffix(".h")
    hdr.write_text(f"""/* GENERATED by tools/gen_gen3_data.py -- do not edit. */
#ifndef POKEOS_GEN3_DATA_H
#define POKEOS_GEN3_DATA_H
#include <stdint.h>
#include <stddef.h>

#define GEN3_NUM_SPECIES {num_species}
#define GEN3_SPECIES_EGG {species['SPECIES_EGG']}
#define GEN3_NATIONAL_MAX 386
#define PK_NATIONAL_MAX 386
#define GEN3_NUM_MOVES 355
#define GEN3_NUM_ABILITIES 78
#define GEN3_NUM_TYPES 18
#define GEN3_NUM_ITEMS {n_items}
#define GEN3_GENDER_MALE_ONLY 0
#define GEN3_GENDER_FEMALE_ONLY 254
#define GEN3_GENDERLESS 255

typedef struct {{
    uint16_t national;          /* 0 = unused/placeholder slot */
    uint8_t base[6];            /* HP, Atk, Def, Spe, SpA, SpD (pokeemerald order) */
    uint8_t types[2];
    uint8_t abilities[2];
    uint8_t gender_ratio;       /* 0 male-only .. 254 female-only, 255 genderless */
    uint8_t growth_rate;        /* GROWTH_* */
    uint8_t catch_rate;
    uint8_t egg_groups[2];
    uint8_t exp_yield;
}} gen3_species_info_t;

typedef struct {{
    const char *name_en, *name_ja;
    int8_t up, down;            /* 0 Atk 1 Def 2 Spe 3 SpA 4 SpD, -1 neutral */
}} gen3_nature_t;

extern const gen3_species_info_t gen3_species[GEN3_NUM_SPECIES];
extern const uint16_t gen3_national_to_internal[GEN3_NATIONAL_MAX + 1];
extern const char *const pk_species_name_en[PK_NATIONAL_MAX + 1];
extern const char *const pk_species_name_ja[PK_NATIONAL_MAX + 1];
extern const char *const gen3_move_name_en[GEN3_NUM_MOVES];
extern const char *const gen3_move_name_ja[GEN3_NUM_MOVES];
extern const char *const gen3_ability_name_en[GEN3_NUM_ABILITIES];
extern const char *const gen3_ability_name_ja[GEN3_NUM_ABILITIES];
extern const gen3_nature_t gen3_natures[25];
extern const char *const gen3_type_name_en[GEN3_NUM_TYPES];
extern const char *const gen3_type_name_ja[GEN3_NUM_TYPES];
extern const char *const gen3_item_name[GEN3_NUM_ITEMS];
extern const char *const gen3_charmap_west[256];
extern const char *const gen3_charmap_jp[256];
#endif
""", encoding="utf-8")

    prov = {
        "generated_file": str(out_c.name),
        "sources": [
            {"repo": "https://github.com/pret/pokeemerald", "commit": git_rev(em),
             "files": ["include/constants/species.h", "include/constants/pokedex.h",
                       "src/data/pokemon/species_info.h", "include/constants/items.h",
                       "src/data/items.h", "charmap.txt"],
             "rights": "Decompilation project without a license file; only factual mechanics tables "
                       "(numbers, IDs, character code points) are extracted. No code or assets copied."},
            {"repo": "https://github.com/PokeAPI/pokeapi", "commit": git_rev(api),
             "files": ["data/v2/csv/pokemon_species_names.csv", "data/v2/csv/move_names.csv",
                       "data/v2/csv/ability_names.csv", "data/v2/csv/nature_names.csv",
                       "data/v2/csv/natures.csv", "data/v2/csv/type_names.csv"],
             "license": "BSD-3-Clause"},
        ],
        "coverage": {"species_internal": num_species, "national": 386, "moves": 354, "abilities": 77,
                     "items": n_items, "languages": ["en", "ja-Hrkt"]},
    }
    out_prov.write_text(json.dumps(prov, indent=2) + "\n")
    print("species entries:", len(entries), "items:", n_items)


if __name__ == "__main__":
    main()
