# The installer

What a player gets is one folder (a .zip): the program, Nativ's build tools, our pack and the translation. It builds the game
on the player's own PC from their own copy. No game or firmware file is in it (`make.py` refuses to finish if one gets in).

- `make.py <out> [--zip]` puts the folder together (what goes in is listed at its top). Version: `VERSION`. `README.txt` is the player's.
- `core/` the installer without a window: `vk3setup.py` (commands), `find.py` (what the player's files are),
  `install.py` (the steps), `report.py`, `common.py` (`REPO`: the GitHub address, in this one place).
- `window/` the window. `host.cpp` is the program a player starts: a plain Windows window showing `page.html` through WebView2 (a part of
  Windows 10 and 11, nothing is shipped for it; missing: it says so and offers Microsoft's page), with the dialogs, dropped files, links and the
  desktop shortcut. `core/window.py` holds the state the page draws and runs `vk3setup.py`'s commands with `--json`. The look is `design/installer-mockup.html`.
  `<program>.exe --play` (the shortcut) starts the game at once; `<program>.exe <command>` is `vk3setup <command>` without a window, for game launchers.
- `tests/test_find.py <made folder> <temp folder>` the finder on made-up copies; `tests/HOWTO.md` the full runs.

How it keeps going after a stop: `install.json` in the game's folder names each finished step with what it was made from; a
step runs again only when that changed (another version of ours, another copy). A new version put over an old one therefore
builds only what changed; the game's files are not decrypted again and `saves/` is never touched.

A step is Nativ's own command (`app/nativ/pipeline/vitarecomp.py`); everything it writes goes to the game's folder (library,
cache, settings, temp). Child programs run in a Windows job, so closing the installer leaves nothing running.

What runs at once: the firmware beside the game, the English translation beside the taking apart of the code, up to 4 DLC packs.
How many is asked of the PC each time (`room()` in `install.py`: processor threads and free memory; Nativ's own steps do the same):
a small PC does one thing after another.
