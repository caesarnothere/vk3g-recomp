/* VK3's two radial menus (wheels.c draws them, hooks.c fills them in on the game's thread just before it opens one):
 * the command wheel (the 8 command slots: 1-4 the top half, 5-8 the bottom half, read left to right like the keys) and
 * the party wheel (the members around, the one pointed at in full in the middle). What they show is read when the wheel
 * opens; the game is paused under it. */
#pragma once

enum { VK3C_EMPTY, VK3C_SKILL, VK3C_ITEM, VK3C_ORDER, VK3C_TAUNT, VK3C_CROUCH };
typedef struct {
	int kind, id;
	char name[64];
	char desc[256];      /* the game's own description (a skill's or order's fields 8 and 9, an item's 123, a loading tip) */
	char req[96];        /* a requirement the game lists ("Requires: one-handed sword"), or "" */
	int icon;            /* a skill's kind: 0..6 = ICON_ID_501..507 (buff, debuff, recovery, technique, magic, passive, special) */
	int sp;              /* its SP cost (0: none) */
	int spell, stages;   /* a spell (chanted), its chant stages */
	int target;          /* SkillParamTable field 32: 1 self, 2 one ally, 3 one enemy, 4 all allies, 5 all enemies, else -1 */
	char target_txt[40]; /* the game's own word for it when the code says nothing (field 13) */
} Vk3Cmd;
typedef struct {
	char hero[40]; int job, hp, hpm, sp, spm;
	Vk3Cmd c[8];
	char key[8][32];     /* the slot keys as bound (vk3_bind_slot1..8) */
	char hold[16];       /* the key that holds the wheel open */
} Vk3CmdSnap;

typedef struct {
	char name[40];
	int hp, hpm, sp, spm;
	int job[3], lv[3];   /* main, sub 1, sub 2 (job 0: none); lv: the class level (the record's +0x3c0 table; 0 unknown) */
	char jobname[3][48]; /* their names, as the game holds them (vk3_job_name) */
	int wcat;            /* the weapon in hand: ItemDataTable field 2 (0 one-handed sword ... 9; -1 none) */
	char weapon[64];
	int cur, ko;
	char key[16];
} Vk3Member;
typedef struct { int n; Vk3Member m[7]; char hold[16]; } Vk3PartySnap;

/* the battle bar (hooks.c fills it each frame on the game's thread, wheels.c draws it): both command sets at once */
typedef struct {
	int on;              /* shown: the battle HUD runs, the hero in play, keyboard or mouse in use */
	int sp, page2;       /* the hero's SP; the slot page flipped (1-4 then use set 2) */
	Vk3Cmd c[8];
	char key[8][32];     /* the slot keys as bound */
	char key14[4][32];   /* 1-4's keys (set 2's while the page is flipped) */
	unsigned used[8];    /* how often each slot was used (a change: it flashes) */
} Vk3BarSnap;
extern Vk3BarSnap vk3_bar_snap[2];
extern volatile int vk3_bar_cur;     /* the one published */

extern Vk3CmdSnap vk3_cmd_snap;
extern Vk3PartySnap vk3_party_snap;
void vk3_art_load(void);                 /* (once, on the game's thread: the pictures and the font from the dump) */
int vk3_ptr_art_load(void);              /* the menu pointer's picture (once): 1 loaded, 0 missing (then the OS arrow) */
int vk3_item_cat(int id);                /* ItemDataTable (from the dump): an item's category (field 2), -1 unknown */
const char *vk3_item_name(int id);       /* ... and its name (field 3), "" unknown */
const char *vk3_item_text(int id, int f); /* ... a text field (123 the description), "" none */
const char *vk3_tip(int k);              /* LoadingTutorialParamTable: loading tip k, "" none */
const char *vk3_job_name(int job);       /* a class's name as the game holds it (hooks.c), "" none */
unsigned char *vk3_game_file(const char *rel, long *n);   /* a file as the game reads it (a mod's first), whole; free() it (wheels.c) */
const char *vk3_ui(const char *key);     /* our own interface words in the active translation (wheels.c) */
const char *vk3_ui_fill(char *o, size_t n, const char *key, const char *a1, const char *a2);
