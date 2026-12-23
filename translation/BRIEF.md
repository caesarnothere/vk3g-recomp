# Game brief for the English translation

For whoever translates or reviews a batch. Tool and short form: `tools/vk3/tr_table.py`. Terms with their Japanese:
`work/tr/glossary.tsv` (not committed: it holds Japanese). Decisions taken on the way: the end of this file.

## World
Carceron is a castle turned prison: whoever is sent there never leaves. Inside is a town of its own, with a Light
District, Commoners' Ground, a Nobles' Hall and the Lower Slums. Four crime Families rule it: Zora, Bartess, Holzing,
Marcello. The Beigen Empire's army arrives later in the story. Everybody is after William Flockhart's Legacy, a treasure
that is said to grant any wish. Clans of prisoners take quests at the Guild "Star Kiss"; Bennett Trade Market sells gear;
the Happy Anatomy Clinic heals and "tunes" bodies. The girls who work there give an "Illusion" (a paid private session,
a mini-game) and can be won over as partners by presents and a date.

GOLD adds a second story after the ending: a rain of blood, angels and devils fight over Carceron, the dead come back as
one or the other, the Angel King Eleos and the Devil King Phorbos each want the hero on their side, and behind both
stands Nomos, King of the Netherworld, bound by the roots of the Primordial Arbor. New places: the Decayed Sky Palace
(seven Precepts, not floors), the Primordial Erosion Roots, the Secret House (the hero's own house, where partners live
and pack lunches), Erotica Heaven (a rite that puts effects on gear, held as a seance) and Hell's High (hard "training"
that raises the body, run by dominatrixes).

## The hero
Named by the player ({me}), man or woman, any race. Silent. A spy by trade: "traitor" and "spy" are thrown at them often.
Never "he" or "she" for the hero, never "sir" or "lady": use the name, "you", "they". The label suffix _GIRL marks a line
said only to a heroine.

## Voices
- Carlos: the hero's rough friend, loud, slangy, warm. "Yo", "man". Comes back as a devil in GOLD.
- Paul: dry, tired, scarred, older. Comes back as an angel in GOLD.
- Veronica Bartess: boss's daughter, proud, short sentences, soft only with the hero.
- Phil Austin: shy, polite, a scholar; stutters when pressed.
- Princess Monica: courteous, grave. Tuckerno / Yastiano Marcello: brothers, silky / brutal.
- Vladimir: a machine man, halting: "So you...came." Mary Zora: tough, folksy accent, drops her g's.
- Kudo: gossip of the plaza, always shouting news.
- Nomos: archaic, slow, contempt without anger. No "thee"; no contractions.
- Angel King Eleos: serene and merciless. Devil King Phorbos: blunt, enjoys himself.
- Bennett (Bob): camp salesman. Rosanna: a doctor in love with her own experiments.
- The partners (30 or so): each has one trait, keep it in every line. Cindy cheerful; Jade a bossy big sister; Isabelle a polite
  doctor who would like to open you up; Lisa motherly; Gilberte dreamy, drawls; Elide, Margarita, Tina, Bataar, Martina,
  Edith, Hippolyta, Jeanne, Celia, Togus, Isolde, Monfu: read their older lines first (`tr_table.py show msg:MES_NPC_...`).
- Erotica Heaven: Cecilia a haughty lady who melts, Sasha, Diva, Mei. Hell's High: Rana calls herself Queen and you a pig,
  Diedlit, Nanashi.

## Do not invent
- Gender and kinship of a person the line does not settle: check the name table, else "they", "someone". The table column
  gives each NPC's sex. Natasha, for one, is a man's name on file (Gustav Beckman): the text jokes about it.
- What a mumble or a "..." means. An unclear line gets the status flag and a note, not a guess.
- The game is suggestive: say what the Japanese says, no coarser and no more explicit.

## Form
- Speech: three lines on a page at most, the import wraps by the game's font. Aim at the length of the Japanese: a page of
  English may take a second page only when it cannot be said shorter.
- "..." for a pause, never at the start and the end of every line as the Japanese has it. "--" for a break. ASCII only:
  the font has no accents, curly quotes or long dash.
- Natural spoken American English, contractions, no honorifics. "Master" only where a partner really says it.
- Item, skill and place names: title case. Choices: a few words. Program strings: never longer in bytes than the Japanese.
- Our wording is new. Official US / EU sentences are not copied into new lines; names and terms are.

## Decisions
- 2026-12-22: names follow the official text where it has them (Bartess, Holzing, Tuckerno, Jade, Isabelle), also where
  the Japanese reads otherwise; places too (Carceron, Garuda Compound).
- 2026-12-22: the plates over speakers come from the table NPCList, columns 3 (first name), 4 (surname), 5 (shown name).
  Column 1 is the developers' note and stays Japanese, as do "dummy" and "reserve" records.
- 2026-12-22: angels, devils: "devil" for the side and its king, "Demon" only as the race.
- 2026-12-22, review of the older lines: the race is "Robot" (not Machine), a character's trade is a "job" (not class), one-handed /
  two-handed sword, Ninja Blade; Roger Moreau is a "great mage" and is "reincarnated" (not transmigrated); the goddess is Artina;
  the ailment is "Broke"; Wagon Association; Arena (not Colosseum); "Family" with a capital for the prison's gangs.
- 2026-12-22: `notes.json`: "read" = an older line read against the Japanese and left as it was; "mended" = corrected, with the note
  "mostly the old wording" where at least 60 % of the words are still the older translation's.
- 2026-12-22: a program string among engine words (`_playFlag`, `ColorFunction`, `TextureSampler0`...) is a name the engine looks up, not text:
  never translate it ("Mask" broke the minimap for a morning). After every change of program strings look at the plaza with its minimap.
