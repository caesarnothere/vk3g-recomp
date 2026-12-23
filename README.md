<p align="center"><img src="docs/images/hero.jpg" alt="Valhalla Knights 3 GOLD: The Complete PC Overhaul" width="100%"></p>

<h1 align="center">Valhalla Knights 3 GOLD: The Complete PC Overhaul</h1>

<p align="center">The PS Vita RPG as a native Windows game: in English, up to 4K, rebuilt for mouse and keyboard. No emulator.</p>

<p align="center">
<a href="../../releases/latest"><b>Download</b></a> &nbsp;·&nbsp;
<a href="#how-to-install"><b>How to install</b></a> &nbsp;·&nbsp;
<a href="#how-it-was-made-and-tested"><b>How it was tested</b></a> &nbsp;·&nbsp;
<a href="https://www.patreon.com/c/caesarnothere"><b>Support on Patreon</b></a>
</p>

> **There are no game files here, and none in a release.** You need your own copy of the Japanese game (PCSG00307).
> The installer turns it into a PC game, on your PC.

Valhalla Knights 3 is an action RPG: you build a party of up to seven, take quests in a prison town and fight in real time. GOLD is its larger
edition, and it came out only in Japan, only in Japanese and only on the Vita.

## What changed

Both sides of every comparison are the game at 4K. The difference is what this project changed.

### Your commands, always in sight

On the Vita your skills and orders were on a small cross, seen only while you held L. Now all eight sit on a hotbar with their own keys, `1`-`4` and `F1`-`F4`.
Want to read what a skill does first? Hold `Q`: the game pauses and a wheel shows its cost, target and description.

<img src="docs/images/commands.jpg" alt="Before: a small cross while L is held. After: a hotbar that is always on screen, or a wheel on Q" width="100%">

### Change hero in a moment

The party's HP and SP panels stay where they were in battle. New: press `Tab` for the next hero, or hold it: the game pauses and a wheel shows the whole
party with class, level, HP, SP and weapon.

<img src="docs/images/party.jpg" alt="Before: tap a name on the touch screen. After: the same panels, and a wheel on Tab with the whole party" width="100%">

### Menus made for a mouse

Point at a line and it lights up. Click, scroll, right-click to go back. It works in every offline menu, from the shops to the skill tree.
Icons, titles and the English letters were redrawn or enlarged, so they stay smooth at 4K.

<img src="docs/images/menu.jpg" alt="Before: Japanese, jagged edges. After: English, smooth, works with the mouse" width="100%">

### All of it in English

Story, quests, items, skills, menus, tutorials, and the words painted into pictures. Where the US version of the game has a line, its wording is
used; everything that exists only in GOLD was translated from the Japanese. The Japanese voices stay.

<img src="docs/images/quest.jpg" alt="Before: a quest in Japanese. After: the same quest in English" width="100%">

### Your keys on the screen

No guessing which button is which. Hints and tutorials show the keys you really use, and follow you when you change them.
With a gamepad you get the original Vita controls and button icons.

<img src="docs/images/keys.jpg" alt="Before: controller buttons in the tutorial. After: keys and mouse buttons" width="100%">

### Extras, on F10

Press `F10` in the game. The Extras page holds what the PC version adds:

- 60, 100, 120, 144 FPS or unlocked. Experimental; the original runs at 30
- camera distance, and a camera that looks higher and lower
- target lock and spells: press a key once, or hold it
- fast-forward at x2, x3 or x4: `` ` `` (left of `1`), or a key of your choice

<img src="docs/images/extras.jpg" alt="The Extras page: frame rate, camera distance, free camera height, target lock, cast spell, fast-forward" width="100%">

All 35 DLC packs work too: add any of them when you install, or later.

## Controls

The main ones, as they are by default. The whole list is under `F10`, Controls, and you can change any of them there.

| | |
|---|---|
| Move, look | `W` `A` `S` `D`, mouse |
| Camera nearer or farther | mouse wheel |
| Weak attack, strong attack | left button, right button |
| Dash, Boost | `Space`, `R` |
| Lock on, then change target | middle button, then mouse wheel |
| Talk, open, pick up | `E` or left button |
| Commands | `1`-`4`, `F1`-`F4`, or hold `Q` |
| Next hero, party wheel | `Tab`, hold `Tab` |
| Map, auto-run, walk | `M`, `G`, hold `Left Shift` |
| In menus: confirm, back | left button, right button |
| Camp menu | `Esc` |
| Fast-forward | `` ` `` (left of `1`) |
| PC settings | `F10` |

## What you need

- Windows 10 (1903) or newer, 64-bit, and a video card with Vulkan
- 3.5 GB free on an NTFS drive while it installs, 2.4 GB afterwards
- the game, PCSG00307 version 1.00, with its licence (`work.bin`, `.rif` or a zRIF line)
- its update, version 1.05
- the PS Vita firmware 3.74, `PSVUPDAT.PUP`, from [Sony's site](https://www.playstation.com/en-us/support/hardware/psvita/system-software/)
- DLC packs with their licences, if you have them

<details>
<summary><b>Will my copy work?</b></summary>

| Copy | |
|---|---|
| Folders made on a Vita with NoNpDrm (`app`, `patch`, `addcont`), also inside .zip or .7z | works |
| .pkg files, .rar and .vpk archives, a copy decrypted by Vita3K | should work, not tested with this game |
| .psv card images, Vitamin and MaiDumpTool dumps | no |
| A licence tied to one console | no |
| The US (PCSE00244), EU (PCSB00432) and plain Japanese (PCSG00076) editions | no: a different game program |

</details>

## How to install

1. Download the .zip from [Releases](../../releases/latest) and unpack all of it into a folder.
2. Start `Valhalla Knights 3 GOLD.exe`.
3. Choose the folder or archive with your copy of the game. The program says what it found and what is missing.
4. Press Install. It takes about 5 minutes on the PC it was tested on, longer on a slower one.
5. Press Play. To add DLC, update or repair the game later, start the same program again.

<p align="center"><img src="docs/images/installer.jpg" alt="The installer" width="80%"></p>

## How it was made and tested

The game's own code is translated into a PC program (static recompilation), and our code is added on top: controls, menus, wheels, text.
The programming, the translation and most of the testing were done with an AI, Claude, directed and play-tested by a person.

Scripts then checked the text and went through the game piece by piece:

| | What was checked | Result |
|---|---|---|
| **Text** | 31,457 lines: leftover Japanese, damaged lines, lines too wide for their window | 0 errors |
| **Scenes** | all 471 scene scripts, started one by one | everything the game uses offline runs; the other 3 belong to online co-op |
| **Battles** | all 146 story scenes with a battle, with the party kept alive and the enemies weakened by the script | no crash, no freeze |
| **Maps** | all 65 maps the story leads to | all open |
| **Endings** | the last battles, the credits, saving afterwards, playing on | work |
| **Voices** | all 7,807 places where a voice plays, compared with the Japanese text | none lost or moved |
| **Mouse** | all 81 offline menu screens; where the arrow keys can go, the mouse must get there too | it gets everywhere (in the two longest lists the first 120 places were tried) |
| **DLC** | 16 quests from start to reward, 25 ingredient quests, 11 spirit heroes | work |
| **Frame rate** | 60, 100, 120 and 144 FPS in a window, on a 144 Hz screen | 60.1, 100.0, 120.0, and 124 to 144 at the 144 setting; the game itself runs no faster or slower |
| **Unlocked** | measured without a window | 153.7 FPS |

**Not tested yet**

- One playthrough by a person from the first scene to the last. The pieces were tested, not the whole journey.
- Any PC but one: Windows 11, Intel Core i5-12600K, NVIDIA GeForce RTX 4070. AMD and Intel graphics, Windows 10 and slow PCs are unknown.
- A gamepad through the whole game.
- Saves moved from a Vita.

**Not in the PC version**

- Online co-op. The co-op battles of the Arena can be played alone.
- The game's PSN shop: it no longer opens.

**Still in Japanese**

- The staff credits at the end, and some internal tables that have not been seen on screen.

## Questions

<details>
<summary><b>Windows warns me about the program</b></summary>

It is not signed, so Windows does not know the publisher. "More info", then "Run anyway" starts it. Download it only from this page.
</details>

<details>
<summary><b>It does not start from the .zip</b></summary>

Unpack the whole .zip into a folder first.
</details>

<details>
<summary><b>Why can't I use the US or EU version?</b></summary>

GOLD is a later, larger edition that came out only in Japan. Its program is different, and this project is built around it.
</details>

<details>
<summary><b>Where are my saves?</b></summary>

In the folder `saves`, next to the program. Update, Repair and Uninstall leave them alone. A save started with DLC does not open without
those packs; DLC added later is fine.
</details>

<details>
<summary><b>I have a new PC</b></summary>

The game is built for your processor. Copy the folder to the new PC, start the program and choose Repair.
</details>

<details>
<summary><b>Something went wrong</b></summary>

Choose Create report in the program, then Report on GitHub, and add the .zip to the issue. It holds logs and a description of your PC: no game
files, licences, keys, saves or user names. Never attach game files.
</details>

## Support the project

Everything here is free and stays free. If you want to help the work go on, and the next game after it: [Patreon](https://www.patreon.com/c/caesarnothere). A report from a PC unlike ours helps just as much.

## For developers

<details>
<summary><b>What is in this repository, and how to build it</b></summary>

| Folder | |
|---|---|
| `packs/PCSG00307` | our code for the game: controls, mouse, menus, wheels, settings |
| `patches/nativ-runtime` | our changes to Nativ, applied in order |
| `translation` | the English text, as data that is applied to your copy |
| `installer` | the installer: [how it works](installer/README.md), [how it is tested](installer/tests/HOWTO.md) |
| `tools` | scripts for building, testing and translating |

`installer/make.py` puts together the folder a player gets. It expects [Nativ, Luufen's fork](https://github.com/Luufen/nativ-SP), version
0.1.5-lf19 for Windows with the patches above, in `external/nativ-win/ProjectNativ`, and 7-Zip in `external/7zip`.
</details>

## Thanks

- [Project Nativ](https://github.com/TheLostPantheon/nativ) and [Luufen's fork](https://github.com/Luufen/nativ-SP): the recompiler and the runtime
- [Xelu's controller and keyboard prompts](https://thoseawesomeguys.com/prompts/) (CC0): the key icons

## Licence

Our code is free software under the GNU General Public License, version 2 or (at your option) any later version: see [LICENSE](LICENSE).
Valhalla Knights is a trademark of its owner. This is a fan project, not connected with or approved by the makers or publishers of the game,
whose rights in it, its pictures and its text stay theirs.
