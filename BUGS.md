# Known issues and limitations

| ID | Issue | Status |
|---|---|---|
| B-001 | Nothing tested on real RG Nano hardware yet (input map, SDL video mode, battery path, powerdown signal) | open |
| B-002 | No real cartridge saves tested; all save results are from synthetic fixtures | open |
| B-003 | Japanese text cannot be rendered (no JP glyphs); JP game titles shown romanized, JP nicknames would show as missing glyphs | open |
| B-004 | ROM hacks are identified as their base game; their saves may not follow vanilla layout | open — reads are validated and refused if invalid |
| B-005 | Box names / summary for Japanese-language saves untested | open |
| B-006 | Clock is hidden unless the system time looks set (year ≥ 2024) | by design |
| B-007 | Emulator save states can reintroduce a transferred Pokémon (duplication) if loaded after a transfer | documented in confirmation dialog |
| B-008 | `-Wformat-truncation` warnings in a few snprintf calls (messages truncated, no overflow) | cosmetic |
