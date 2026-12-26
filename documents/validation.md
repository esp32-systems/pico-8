# What was tried

On 26th December 2026. Nobody has listened to it.

## The tests

`python3 source/tests/pico_8/run.py` : none is wrong. `development/tests.md` says what they check.

zepto8's own test cartridges, which aren't here : 116 of 118 pass. The other two want a shift by 32 or more to go round, as it did before PICO-8 0.2.

## Cartridges

Eight by others, as `.p8` and `.p8.png`, were started by a script and pictures of them were looked at. They were started, and not played. They weren't compared with PICO-8 itself.

## On the board

All keep to their real speed. A cartridge that needs more than the board can do draws fewer pictures.

| | Pictures a second | Lua's instructions a second |
| --- | --- | --- |
| Most | All of its 30 or 60 | About 1 million |
| `tunnel` | All 60 | 2.9 million |
| `rgbplasma` | All 30 | 3.2 million |
| `zepton`, the heaviest | 29 of 60 | 1.7 million |

PICO-8 allows 4 million. The debugger, and what a failed cartridge shows, were seen there. No gamepad was used, or mouse.
