# The machine

PICO-8 is a program, and not a computer that was ever made. This is what a cartridge can use.

| | |
| --- | --- |
| Screen | 128 x 128 pixels, 16 colours of 32 |
| Time | 8 million cycles a second. An instruction of Lua is 2 |
| Updates | 30 a second, or 60 with `_update60()` |
| Memory | 64K, apart from Lua's own 2MB |
| Sound | 4 channels, 64 sounds of 32 notes, 64 patterns of music |

| Address | |
| --- | --- |
| 0000 | Sprites |
| 1000 | Sprites, or the lower half of the map |
| 2000 | The map |
| 3000 | Sprites' flags |
| 3100 | Music |
| 3200 | Sounds |
| 4300 | Free |
| 5600 | A font of the cartridge's own, or free |
| 5E00 | What is saved, 256 bytes |
| 5F00 | How things are drawn, and the buttons |
| 6000 | The screen |
| 8000 | Free |

A pixel is 4 bits, the left one of two in the low half.
