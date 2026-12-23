# Checking the installer

`<kit>` is what `make.py` made; `<py>` its `app\python\python.exe -I -X utf8 -B`. Nothing here writes to the originals.

1. `<py> installer/tests/test_find.py <kit> <empty temp folder>`: what files are recognised (folders, archives, licences, other editions, damaged files).
2. `<py> installer/tests/test_place.py <kit> <empty temp folder>`: folders, saves, uninstall, versions, the report.
   `pwsh -File installer/tests/test_shortcut.ps1 <kit> <empty temp folder>`: the desktop shortcut is known again and taken away, in folders of any alphabet.
3. Full installs (about 3-4 minutes each on an i5-12600K, 2.4 GB), into `work\inst\`:
   - from folders into a path with Greek or Cyrillic, Chinese, Japanese, an emoji and `&'[1]^$!,=`;
   - from archives with 3 DLC; the installer killed while building (nothing may keep running), then `install` again without `--from`;
   - `add-dlc` on that one; a save made before must still open;
   - a second kit with a higher `VERSION` and a changed hook file over an installed one: only the program is built again, the saves are backed up.
   - `repair` on one of them: the saves stay as they were.
4. Things broken on purpose; each time read the message, then only the `report` .zip: is the cause in it? A wrong licence (game, DLC), a damaged
   file of the game, a damaged DLC, half a firmware file, `#error` in the kit's hooks.c, a crash put into a hook (the report must name the function).
   Afterwards put things right and run `install` again: it must finish, with the saves unchanged.
   As RecompLauncher does it: unpack the .zip into a folder, set `RECOMPLAUNCHER=1`, `RECOMPLAUNCHER_DATA=<folder>\recompdata`, `TEMP` and `TMP` to a folder in it, then
   `<program>.exe prepare --from=... --firmware=... --to=<data>`: a wrong file for each input; the program killed halfway and run again; run again when done
   (`Already built`); after a new version without `--from`; the folder moved. `recomplauncher.json` against its schema, and by the rules in the launcher's `inputs.rs`.
5. `installer/tests/drive.py <installed folder> <shots folder> 300 work\saves\plaza` plays an installed copy by script to the plaza with the
   player's settings; look at the shots.
6. The window: start the program with `WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS=--remote-debugging-port=9402` and `VK3_WINDOW_AWAY=1`
   (off the screen: the user must not see test windows; one at a time), then `installer/tests/page.mjs` (its top
   says how) presses the buttons, answers for the dialogs and takes pictures of the page. To go through: each part missing, wrong and found; a whole install,
   closed halfway and opened again; Stop; a failed build with the report; Play, and the shortcut with a game that crashes; add DLC, update, repair, uninstall
   (the program's own folder is empty afterwards but for the saves). `VK3_NO_WEBVIEW=1`: a PC without WebView2.
   With `VK3_WINDOW_AWAY` message boxes are not shown: they are written to `cache\window.log`. End the program by force and start it again at once: the page must still open. By hand: the dialogs themselves and dropping files.
