/* VK3: the tutorial pictures and the race book in English, drawn from our text (part of keyicons.c, included there).
 *
 * The game's picture tutorials are whole pages of Japanese painted into textures, the Vita's buttons inside the sentences.
 * Here each page is made at run time from the player's dump: the Japanese wiped off the picture, our text (the translation's
 * pc/ui_text.txt, keys "tut.*") set in the game's font, and the keys that do it now -- the player's bindings, on the
 * keyboard and mouse or on the gamepad -- standing in the sentence. Marks in a text: | a new line, {r} {b} {g} a colour, {/} back,
 * {atk} {strong} {boost} {dash} {lock} {target} {menu} {act} {hero} {pages} {back} a key, {k} "key" or "button".
 * No text in the translation (or no translation): the picture stays as it is. Drawn when the game opens a tutorial
 * (fn_8121f56a, hooks.c), each page on its own thread; again if the bindings or the device change while it is open. */
const char *vk3_ui_opt(const char *key);   /* wheels.c: NULL when the translation has no such text */
/* how a place is wiped: which of its pixels are text (they are then filled from the clean ones left and right, row by row) */
enum { WN,    /* nothing to wipe */
       WP,    /* anything darker or more coloured than the light paper around it */
       WB,    /* the book's ink: much darker than the page (its ruled lines stay) */
       WL,    /* white letters on a coloured plate or a dark picture */
       WR,    /* red letters on a dark picture */
       WF,    /* the whole place */
       WC };  /* cleared: a picture of letters alone */
enum { S_INK, S_RED, S_BLUE, S_GREEN, S_TITLE, S_LABEL, S_NAVY, S_BROWN, S_REDL, S_REDW, S_WHITE, S_GREY };
enum { A_L, A_C };   /* the text's x: its left edge or its middle */
typedef struct { short arc, idx; short x0, y0, x1, y1; signed char wipe; short tx, ty, tw; signed char cap, style, al; const char *key; } TutItem;
#define T8(i, x0, y0, x1, y1, w, tx, ty, tw, cap, st, al, k) {8, i, x0, y0, x1, y1, w, tx, ty, tw, cap, st, al, k}
#define TITLE(i, k) T8(i, 108, 4, 440, 41, WL, 130, 22, 400, 17, S_TITLE, A_L, k)
#define PARA(i, y0, y1, x1, ty, k) T8(i, 106, y0, x1, y1, WP, 113, ty, 800, 12, S_INK, A_L, k)
#define LABEL(i, x0, x1, cy, k) T8(i, (x0) - 5, (cy) - 13, (x1) + 6, (cy) + 13, WL, x0, cy, 170, 11, S_LABEL, A_L, k)
#define SMALL(x0, x1, cy, st, w, k) T8(49, (x0) - 1, (cy) - 4, (x1) + 1, (cy) + 4, w, x0, cy, 90, 5, st, A_L, k)
#define SMALC(x0, x1, cy, st, w, k) T8(49, (x0) - 1, (cy) - 4, (x1) + 1, (cy) + 4, w, ((x0) + (x1)) / 2, cy, 60, 5, st, A_C, k)
/* the small screens' help bar (narrow places), their line of help */
#define SMALN(x0, x1, cy, st, w, k) T8(49, (x0) - 1, (cy) - 4, (x1) + 1, (cy) + 4, w, x0, cy, 15, 5, st, A_L, k)
#define SMALH(x0, x1, cy, st, w, k) T8(49, (x0) - 1, (cy) - 4, (x1) + 1, (cy) + 4, w, ((x0) + (x1)) / 2, cy, 17, 5, st, A_C, k)
#define SMALB(x0, x1, cy, st, w, k) T8(49, (x0) - 1, (cy) - 4, (x1) + 1, (cy) + 4, w, x0, cy, 26, 5, st, A_L, k)
#define SMALW(x0, x1, cy, st, w, k) T8(49, (x0) - 1, (cy) - 4, (x1) + 1, (cy) + 4, w, ((x0) + (x1)) / 2, cy, 220, 5, st, A_C, k)
/* (three wipes: the page's stain beside the heading and its burnt edge further down stay) */
#define BOOK(i, k) {10, i, 600, 350, 824, 380, WB, 0, 0, 0, 10, 0, 0, NULL}, {10, i, 546, 575, 870, 612, WB, 0, 0, 0, 10, 0, 0, NULL}, {10, i, 536, 400, 884, 575, WB, 708, 364, 310, 10, S_BROWN, A_C, k}, \
	{10, i, 628, 756, 774, 780, WF, 632, 768, 146, 11, S_LABEL, A_L, "tut.pages"}, {10, i, 813, 756, 892, 780, WF, 815, 768, 110, 11, S_LABEL, A_L, "tut.close"}
#define PLATE(i, st, w, k) {10, i, 80, 21, 177, 45, w, 128, 33, 104, 12, st, A_C, k}
#define ICON(i, st, cx, x1, k) {10, i, 22, 21, x1, 44, WF, cx, 34, 92, 11, st, A_C, k}
#define STAT(x0, x1, cx, k) {10, 60, x0, 39, x1, 58, WP, cx, 48, 50, 9, S_BROWN, A_C, k}
#define RIVAL(x0, x1, cx, k) {10, 177, x0, 47, x1, 70, WP, cx, 58, 140, 10, S_BROWN, A_C, k}
#define SIDE(i, c, r, st, k) {10, i, 0, 0, 0, 0, WN, (c) * 128 + ((c) == 1 || (c) == 2 ? 2 : 1), (r) * 32 + 15, 124, 12, st, A_L, "tut.side." k}
#define SIDES(i, st) {10, i, 0, 0, 512, 256, WC, 0, 0, 0, 0, 0, 0, NULL}, SIDE(i, 0, 0, st, "use"), SIDE(i, 0, 1, st, "weapons"), SIDE(i, 0, 2, st, "armor"), SIDE(i, 0, 3, st, "key"), SIDE(i, 0, 4, st, "choose"), SIDE(i, 0, 5, st, "current"), SIDE(i, 0, 6, st, "quests"), SIDE(i, 0, 7, st, "formation"), SIDE(i, 1, 0, st, "records"), SIDE(i, 1, 1, st, "titles"), SIDE(i, 1, 2, st, "save"), SIDE(i, 1, 3, st, "load"), SIDE(i, 1, 4, st, "config"), SIDE(i, 1, 5, st, "options"), SIDE(i, 1, 6, st, "equip"), SIDE(i, 1, 7, st, "slots"), SIDE(i, 2, 0, st, "stats"), SIDE(i, 2, 1, st, "clan"), SIDE(i, 2, 2, st, "mainjob"), SIDE(i, 2, 3, st, "subjob1"), SIDE(i, 2, 4, st, "subjob2"), SIDE(i, 2, 5, st, "other"), SIDE(i, 2, 6, st, "main"), SIDE(i, 2, 7, st, "sub1"), SIDE(i, 3, 0, st, "sub2"), SIDE(i, 3, 1, st, "useskill"), SIDE(i, 3, 2, st, "learn")
static const TutItem tut_items[] = {
	/* the strip under the pages: "Pages", "Close" */
	T8(59, 26, 9, 162, 38, WP, 29, 22, 140, 12, S_INK, A_L, "tut.pages"), T8(59, 26, 73, 110, 102, WP, 29, 86, 140, 12, S_INK, A_L, "tut.close"),
	TITLE(41, "tut.crit.title"), PARA(41, 58, 134, 872, 71, "tut.crit.1"), PARA(41, 423, 474, 650, 436, "tut.crit.2"),
	LABEL(41, 548, 660, 255, "tut.crit.stand"), LABEL(41, 547, 678, 399, "tut.crit.crouch"),
	TITLE(42, "tut.rift.title"), PARA(42, 58, 110, 730, 71, "tut.rift.1"), PARA(42, 398, 449, 870, 411, "tut.rift.2"), PARA(42, 475, 499, 760, 487, "tut.rift.3"),
	LABEL(42, 425, 546, 222, "tut.rift.blue"), LABEL(42, 703, 846, 222, "tut.rift.heaven"), LABEL(42, 425, 546, 360, "tut.rift.red"), LABEL(42, 703, 866, 360, "tut.rift.earth"),
	TITLE(43, "tut.weather.title"), PARA(43, 58, 137, 742, 72, "tut.weather.1"), PARA(43, 450, 474, 712, 462, "tut.weather.2"),
	LABEL(43, 151, 188, 257, "tut.weather.clear"), LABEL(43, 487, 508, 257, "tut.weather.fog"), LABEL(43, 313, 334, 405, "tut.weather.rain"), LABEL(43, 650, 704, 405, "tut.weather.blood"),
	TITLE(44, "tut.battle.title"), T8(44, 106, 60, 616, 86, WP, 113, 73, 500, 12, S_BLUE, A_L, "tut.battle.h1"),
	T8(44, 106, 86, 620, 215, WP, 133, 98, 400, 12, S_INK, A_L, "tut.battle.keys"), T8(44, 0, 0, 0, 0, WN, 215, 98, 650, 12, S_INK, A_L, "tut.battle.acts"),
	T8(44, 106, 216, 300, 241, WP, 113, 228, 500, 12, S_BLUE, A_L, "tut.battle.h2"), T8(44, 106, 241, 706, 281, WP, 0, 0, 0, 0, 0, 0, NULL), PARA(44, 281, 319, 672, 253, "tut.battle.1"),
	TITLE(45, "tut.battle.title"), T8(45, 106, 60, 300, 86, WP, 113, 73, 500, 12, S_BLUE, A_L, "tut.combo.h"), PARA(45, 86, 163, 600, 98, "tut.combo.1"),
	TITLE(46, "tut.battle.title"), T8(46, 106, 60, 300, 86, WP, 113, 73, 500, 12, S_BLUE, A_L, "tut.boost.h"), PARA(46, 86, 163, 766, 98, "tut.boost.1"), PARA(46, 423, 474, 600, 436, "tut.boost.2"),
	TITLE(47, "tut.battle.title"), T8(47, 106, 60, 300, 86, WP, 113, 73, 500, 12, S_BLUE, A_L, "tut.lock.h"), PARA(47, 85, 164, 846, 98, "tut.lock.1"),
	T8(47, 676, 171, 764, 189, WP, 680, 181, 90, 11, S_GREEN, A_L, "tut.lock.on"), T8(47, 676, 198, 764, 215, WP, 680, 207, 90, 11, S_RED, A_L, "tut.lock.hp"),
	T8(47, 485, 249, 516, 260, WL, 500, 254, 60, 6, S_LABEL, A_C, "tut.lock.harry"), T8(47, 728, 261, 767, 272, WL, 747, 266, 60, 6, S_LABEL, A_C, "tut.lock.daniel"),
	T8(47, 298, 467, 370, 488, WF, 334, 462, 90, 18, S_INK, A_C, "tut.lock.key"), T8(47, 562, 467, 648, 488, WF, 604, 455, 90, 18, S_INK, A_C, "tut.lock.turn"),
	TITLE(49, "tut.camp.title"), PARA(49, 58, 85, 480, 71, "tut.camp.1"), PARA(49, 110, 162, 640, 123, "tut.camp.2"), PARA(49, 475, 499, 600, 487, "tut.camp.3"),
	/* its three small screens */
	SMALC(121, 152, 241, S_RED, WP, "tut.camp.members"), SMALC(173, 191, 223, S_LABEL, WL, "tut.camp.skill"), SMALC(216, 239, 223, S_LABEL, WL, "tut.camp.item"), SMALC(261, 284, 223, S_LABEL, WL, "tut.camp.quest"),
	SMALC(310, 325, 223, S_LABEL, WL, "tut.camp.formation"), SMALC(346, 379, 223, S_LABEL, WL, "tut.camp.collection"), SMALC(396, 420, 223, S_LABEL, WL, "tut.camp.system"),
	SMALL(123, 150, 257, S_RED, WP, "tut.camp.equip"), SMALL(123, 160, 268, S_LABEL, WL, "tut.camp.slots"), SMALL(123, 166, 279, S_LABEL, WL, "tut.camp.stats"), SMALL(123, 161, 288, S_LABEL, WL, "tut.camp.clan"),
	SMALC(202, 252, 246, S_LABEL, WL, "tut.camp.clanname"), SMALL(191, 222, 266, S_LABEL, WL, "tut.camp.lowen"), SMALL(191, 232, 273, S_LABEL, WL, "tut.camp.fighter1"),
	SMALW(180, 368, 341, S_LABEL, WL, "tut.camp.bar1"), SMALB(125, 137, 352, S_LABEL, WL, "tut.camp.choose"), SMALB(214, 226, 352, S_LABEL, WL, "tut.camp.decide"), SMALB(258, 270, 352, S_LABEL, WL, "tut.camp.return"), SMALB(398, 424, 352, S_LABEL, WL, "tut.camp.character"),
	SMALC(623, 653, 237, S_RED, WP, "tut.camp.members"), SMALL(625, 651, 252, S_RED, WP, "tut.camp.equip"), SMALL(625, 661, 262, S_LABEL, WL, "tut.camp.slots"), SMALL(625, 667, 272, S_LABEL, WL, "tut.camp.stats"), SMALL(625, 662, 281, S_LABEL, WL, "tut.camp.clan"),
	SMALN(691, 704, 196, S_RED, WP, "tut.camp.right"), SMALL(721, 763, 196, S_RED, WP, "tut.camp.sword"), SMALN(691, 704, 204, S_LABEL, WL, "tut.camp.left"), SMALL(721, 763, 204, S_LABEL, WL, "tut.camp.shield"),
	SMALN(691, 699, 221, S_LABEL, WL, "tut.camp.head"), SMALN(691, 699, 229, S_LABEL, WL, "tut.camp.body"), SMALN(691, 699, 237, S_LABEL, WL, "tut.camp.arm"), SMALN(691, 699, 246, S_LABEL, WL, "tut.camp.leg"), SMALN(691, 699, 254, S_LABEL, WL, "tut.camp.neck"), SMALN(691, 699, 263, S_LABEL, WL, "tut.camp.ring"),
	SMALL(721, 769, 229, S_LABEL, WL, "tut.camp.armor"), SMALL(721, 769, 237, S_LABEL, WL, "tut.camp.gloves"), SMALL(721, 763, 246, S_LABEL, WL, "tut.camp.boots"),
	SMALH(722, 735, 279, S_LABEL, WL, "tut.camp.strk"), SMALH(741, 754, 279, S_LABEL, WL, "tut.camp.sht"), SMALH(760, 773, 279, S_LABEL, WL, "tut.camp.mag"), SMALH(778, 791, 279, S_LABEL, WL, "tut.camp.def"), SMALH(797, 810, 279, S_LABEL, WL, "tut.camp.mdef"), SMALH(815, 829, 279, S_LABEL, WL, "tut.camp.wgt"),
	SMALC(690, 703, 286, S_LABEL, WL, "tut.camp.base"), SMALC(687, 706, 296, S_LABEL, WL, "tut.camp.skill"), SMALC(690, 703, 305, S_LABEL, WL, "tut.camp.gear"), SMALC(690, 703, 315, S_LABEL, WL, "tut.camp.total"),
	SMALL(865, 895, 317, S_LABEL, WL, "tut.camp.lowen"), SMALW(735, 798, 330, S_LABEL, WL, "tut.camp.bar2"),
	SMALB(626, 638, 341, S_LABEL, WL, "tut.camp.choose"), SMALB(677, 696, 341, S_LABEL, WL, "tut.camp.members"), SMALB(712, 722, 341, S_LABEL, WL, "tut.camp.decide"), SMALB(753, 764, 341, S_LABEL, WL, "tut.camp.return"), SMALB(795, 814, 341, S_LABEL, WL, "tut.camp.details"), SMALB(837, 851, 341, S_LABEL, WL, "tut.camp.takeoff"), SMALB(883, 908, 341, S_LABEL, WL, "tut.camp.weight"),
	SMALC(551, 581, 354, S_RED, WP, "tut.camp.members"), SMALL(554, 579, 370, S_LABEL, WL, "tut.camp.equip"), SMALL(554, 589, 380, S_LABEL, WL, "tut.camp.slots"), SMALL(554, 596, 390, S_RED, WP, "tut.camp.stats"), SMALL(554, 590, 399, S_LABEL, WL, "tut.camp.clan"),
	SMALL(618, 631, 349, S_LABEL, WL, "tut.camp.pers"), SMALL(646, 658, 349, S_LABEL, WL, "tut.camp.carefree"), SMALC(660, 673, 361, S_LABEL, WL, "tut.camp.status"),
	T8(49, 616, 380, 659, 386, WP, 637, 383, 42, 5, S_RED, A_C, "tut.camp.basic"), SMALC(708, 740, 383, S_LABEL, WL, "tut.camp.joblevel"),
	SMALN(615, 628, 395, S_LABEL, WL, "tut.camp.str"), SMALN(615, 628, 403, S_LABEL, WL, "tut.camp.skl"), SMALN(615, 628, 411, S_LABEL, WL, "tut.camp.spr"), SMALN(654, 667, 395, S_LABEL, WL, "tut.camp.vit"), SMALN(654, 667, 403, S_LABEL, WL, "tut.camp.int"), SMALN(654, 667, 411, S_LABEL, WL, "tut.camp.dex"), SMALN(654, 661, 420, S_LABEL, WL, "tut.camp.luk"),
	SMALL(724, 753, 395, S_LABEL, WL, "tut.camp.fighter"), SMALL(724, 735, 412, S_LABEL, WL, "tut.camp.none"), SMALL(724, 735, 428, S_LABEL, WL, "tut.camp.none"),
	SMALL(647, 667, 436, S_LABEL, WL, "tut.camp.bp"), SMALL(794, 823, 435, S_LABEL, WL, "tut.camp.lowen"), SMALW(610, 781, 448, S_LABEL, WL, "tut.camp.bar3"),
	SMALB(556, 566, 459, S_LABEL, WL, "tut.camp.choose"), SMALB(607, 625, 459, S_LABEL, WL, "tut.camp.members"), SMALB(640, 668, 459, S_LABEL, WL, "tut.camp.assign"), SMALB(682, 692, 459, S_LABEL, WL, "tut.camp.return"),
	TITLE(50, "tut.death.title"), PARA(50, 58, 187, 812, 71, "tut.death.1"), PARA(50, 398, 424, 710, 411, "tut.death.2"), PARA(50, 448, 474, 610, 461, "tut.death.3"),
	LABEL(50, 90, 160, 212, "tut.death.down"), LABEL(50, 367, 486, 219, "tut.death.set"), LABEL(50, 367, 505, 313, "tut.death.unset"), LABEL(50, 733, 768, 219, "tut.death.back"), LABEL(50, 733, 768, 313, "tut.death.dead"),
	T8(50, 611, 228, 655, 250, WP, 632, 239, 60, 11, S_NAVY, A_C, "tut.death.use"), T8(50, 591, 306, 720, 328, WP, 593, 317, 126, 11, S_RED, A_L, "tut.death.count"),
	T8(50, 379, 239, 432, 254, WL, 381, 247, 60, 9, S_LABEL, A_L, "tut.death.carlos"), T8(50, 379, 334, 432, 349, WL, 381, 342, 60, 9, S_LABEL, A_L, "tut.death.carlos"), T8(50, 745, 234, 798, 249, WL, 747, 242, 60, 9, S_LABEL, A_L, "tut.death.carlos"),
	T8(50, 745, 334, 798, 349, WR, 747, 342, 60, 9, S_REDL, A_L, "tut.death.carlos"), T8(50, 179, 344, 258, 359, WL, 182, 351, 76, 7, S_LABEL, A_L, "tut.death.vial"),
	TITLE(51, "tut.field.title"), PARA(51, 58, 134, 592, 71, "tut.field.1"),
	T8(51, 186, 219, 246, 245, WF, 216, 232, 74, 9, S_LABEL, A_C, "tut.field.talk"), T8(51, 462, 224, 520, 250, WF, 491, 237, 74, 9, S_LABEL, A_C, "tut.field.open"), T8(51, 752, 261, 809, 287, WF, 782, 274, 74, 9, S_LABEL, A_C, "tut.field.open"),
	T8(51, 187, 257, 249, 273, WL, 218, 265, 80, 9, S_LABEL, A_C, "tut.field.monroe"),
	TITLE(52, "tut.shop.title"), PARA(52, 58, 111, 908, 72, "tut.shop.1"), PARA(52, 293, 345, 928, 306, "tut.shop.2"),
	LABEL(52, 122, 286, 268, "tut.shop.guild"), LABEL(52, 392, 496, 268, "tut.shop.market"), LABEL(52, 662, 918, 268, "tut.shop.clinic"),
	T8(52, 264, 366, 282, 375, WL, 267, 370, 40, 5, S_LABEL, A_L, "tut.shop.m0"), T8(52, 264, 379, 292, 387, WP, 267, 383, 40, 5, S_RED, A_L, "tut.shop.m1"), T8(52, 264, 387, 292, 394, WL, 267, 390, 40, 5, S_LABEL, A_L, "tut.shop.m2"),
	T8(52, 264, 394, 282, 401, WL, 267, 397, 40, 5, S_LABEL, A_L, "tut.shop.m3"), T8(52, 264, 400, 282, 407, WL, 267, 404, 40, 5, S_LABEL, A_L, "tut.shop.m4"), T8(52, 686, 373, 706, 384, WP, 696, 378, 40, 6, S_INK, A_C, "tut.shop.ah"),
	T8(57, 108, 4, 440, 41, WL, 130, 22, 400, 17, S_TITLE, A_L, "tut.grope.title"), PARA(57, 60, 113, 802, 74, "tut.grope.1"), PARA(57, 451, 477, 580, 464, "tut.grope.2"),
	LABEL(57, 588, 624, 143, "tut.grope.money"), LABEL(57, 588, 658, 290, "tut.grope.item"),
	T8(57, 626, 195, 732, 212, WP, 630, 204, 200, 9, S_INK, A_L, "tut.grope.got1"), T8(57, 624, 340, 774, 357, WP, 628, 349, 210, 9, S_INK, A_L, "tut.grope.got2"),
	TITLE(58, "tut.trap.title"), PARA(58, 58, 187, 702, 71, "tut.trap.1"), PARA(58, 421, 449, 580, 435, "tut.trap.2"),
	T8(58, 185, 372, 290, 395, WP, 237, 384, 150, 12, S_RED, A_C, "tut.trap.no"), T8(58, 577, 372, 682, 395, WP, 629, 384, 150, 12, S_RED, A_C, "tut.trap.yes"),
	{10, 135, 546, 326, 848, 400, WB, 0, 0, 0, 10, 0, 0, NULL}, {10, 135, 542, 400, 869, 668, WB, 708, 338, 310, 10, S_BROWN, A_C, "tut.book.0"}, {10, 135, 628, 756, 774, 780, WF, 632, 768, 146, 11, S_LABEL, A_L, "tut.pages"}, {10, 135, 813, 756, 892, 780, WF, 815, 768, 110, 11, S_LABEL, A_L, "tut.close"},
	/* menu plates and icons the older translation left in Japanese (drawn once, at the start) */
	PLATE(29, S_LABEL, WL, "tut.ui.skill1"), PLATE(30, S_RED, WP, "tut.ui.skill1"), PLATE(31, S_LABEL, WL, "tut.ui.skill2"), PLATE(32, S_RED, WP, "tut.ui.skill2"), PLATE(33, S_LABEL, WL, "tut.ui.item"), PLATE(34, S_RED, WP, "tut.ui.item"),
	PLATE(161, S_LABEL, WL, "tut.ui.members"), PLATE(162, S_LABEL, WL, "tut.ui.party"), PLATE(314, S_LABEL, WL, "tut.ui.decide"), PLATE(315, S_RED, WP, "tut.ui.decide"),
	/* the camp's side labels, in white, lit red and dimmed */
	SIDES(0, S_WHITE),
	SIDES(1, S_RED),
	SIDES(2, S_GREY),
	PLATE(104, S_LABEL, WL, "tut.ui.setjob"), PLATE(105, S_RED, WP, "tut.ui.setjob"), PLATE(106, S_LABEL, WL, "tut.ui.setlooks"), PLATE(107, S_RED, WP, "tut.ui.setlooks"), PLATE(159, S_LABEL, WL, "tut.ui.register"), PLATE(160, S_RED, WP, "tut.ui.register"),
	{10, 248, 40, 22, 88, 45, WL, 64, 33, 60, 11, S_LABEL, A_C, "tut.ui.decide"}, {10, 249, 40, 23, 88, 44, WP, 64, 33, 60, 11, S_RED, A_C, "tut.ui.decide"}, {10, 250, 40, 22, 88, 45, WL, 64, 33, 60, 11, S_LABEL, A_C, "tut.ui.remove"},
	{10, 50, 52, 22, 192, 43, WP, 121, 32, 132, 12, S_RED, A_C, "tut.camp.basic"}, {10, 50, 52, 86, 170, 107, WP, 111, 96, 112, 12, S_RED, A_C, "tut.camp.joblevel"},
	{10, 50, 52, 149, 192, 172, WL, 121, 160, 132, 12, S_LABEL, A_C, "tut.camp.basic"}, {10, 50, 52, 213, 170, 236, WL, 111, 224, 112, 12, S_LABEL, A_C, "tut.camp.joblevel"},
	{10, 112, 110, 83, 233, 105, WL, 114, 94, 200, 10, S_LABEL, A_L, "tut.ui.canuse"},
	{10, 251, 40, 23, 88, 44, WP, 64, 33, 60, 11, S_RED, A_C, "tut.ui.remove"},
	{10, 111, 1, 1, 126, 31, WF, 11, 17, 112, 12, S_LABEL, A_L, "tut.ui.bust"}, {10, 111, 1, 33, 126, 63, WF, 11, 49, 112, 12, S_REDW, A_L, "tut.ui.bust"},
	ICON(356, S_LABEL, 48, 66, "tut.ui.challenge"), ICON(357, S_REDW, 48, 66, "tut.ui.challenge"), ICON(359, S_LABEL, 56, 88, "tut.ui.date"), ICON(360, S_REDW, 56, 88, "tut.ui.date"), ICON(364, S_LABEL, 56, 88, "tut.ui.touch"), ICON(365, S_REDW, 56, 88, "tut.ui.touch"),
	STAT(80, 121, 101, "tut.camp.strk"), STAT(136, 178, 157, "tut.camp.sht"), STAT(194, 236, 215, "tut.camp.mag"), STAT(252, 294, 273, "tut.camp.def"), STAT(310, 352, 330, "tut.camp.mdef"), STAT(367, 409, 388, "tut.camp.wgt"),
	{10, 173, 215, 24, 308, 50, WL, 261, 37, 110, 11, S_LABEL, A_C, "tut.ui.conditions"}, {10, 180, 68, 24, 142, 52, WL, 73, 39, 100, 13, S_LABEL, A_L, "tut.ui.arena"},
	RIVAL(168, 242, 205, "tut.ui.clan"), RIVAL(410, 502, 456, "tut.ui.strength"), RIVAL(582, 642, 612, "tut.ui.wins"), RIVAL(686, 747, 717, "tut.ui.losses"), RIVAL(808, 901, 855, "tut.ui.time"),
	{0, 84, 130, 44, 376, 68, WP, 253, 56, 380, 12, S_INK, A_C, "tut.ui.gacha"},
	{10, 417, 100, 150, 924, 400, WF, 512, 166, 800, 13, S_WHITE, A_C, "tut.ui.notice"},
	BOOK(136, "tut.book.human"), BOOK(137, "tut.book.elf"), BOOK(138, "tut.book.hobbit"), BOOK(139, "tut.book.dwarf"), BOOK(140, "tut.book.robot"), BOOK(141, "tut.book.nightmare"), BOOK(142, "tut.book.akatoki"),
};
#define NTUT (int)(sizeof tut_items / sizeof tut_items[0])
/* the game's tutorials with pictures (the program's list of TUTORIAL_ID_ names, not TutorialParam.pp's order) and their textures: archive, entries */
static const struct { int id, arc, idx[9]; } tut_sets[] = {
	{1, 8, {51}}, {3, 8, {49}}, {6, 8, {44, 45, 46, 47}}, {9, 8, {52}}, {12, 8, {57}}, {13, 8, {58}}, {14, 8, {50}}, {18, 8, {43}}, {19, 8, {42}}, {20, 8, {41}},
	{47, 10, {135, 136, 137, 138, 139, 140, 141, 142}}, {48, 10, {135, 136, 137, 138, 139, 140, 141, 142}},
};
static const struct { short arc, idx, w, h; } tut_plates[] = {
	{10, 29, 256, 64}, {10, 30, 256, 64}, {10, 31, 256, 64}, {10, 32, 256, 64}, {10, 33, 256, 64}, {10, 34, 256, 64}, {10, 161, 256, 64}, {10, 162, 256, 64}, {10, 314, 256, 64}, {10, 315, 256, 64},
	{10, 251, 128, 64}, {10, 111, 128, 64}, {10, 356, 128, 128}, {10, 357, 128, 128}, {10, 359, 128, 128}, {10, 360, 128, 128}, {10, 364, 128, 128}, {10, 365, 128, 128},
	{10, 104, 256, 64}, {10, 105, 256, 64}, {10, 106, 256, 64}, {10, 107, 256, 64}, {10, 159, 256, 64}, {10, 160, 256, 64}, {10, 248, 128, 64}, {10, 249, 128, 64}, {10, 250, 128, 64},
	{10, 0, 512, 256}, {10, 1, 512, 256}, {10, 2, 512, 256}, {10, 50, 256, 256}, {10, 112, 512, 256}, {10, 60, 512, 128}, {10, 173, 512, 256}, {10, 180, 512, 256}, {10, 177, 1024, 512}, {0, 84, 512, 256}, {10, 417, 1024, 512},
};
static void tut_size(int arc, int idx, int *w, int *h) {
	for (int i = 0; i < (int)(sizeof tut_plates / sizeof tut_plates[0]); i++) if (tut_plates[i].arc == arc && tut_plates[i].idx == idx) { *w = tut_plates[i].w; *h = tut_plates[i].h; return; }
	*w = idx == 59 ? 256 : 1024; *h = idx == 59 ? 128 : arc == 10 ? 1024 : 512;
}

/* ---- the wipe (on the picture at its own size) ---- */
static float tut_lum(const float *p) { return 0.30f * p[0] + 0.59f * p[1] + 0.11f * p[2]; }
static void tut_wipe(Img *a, const TutItem *t) {
	const int x0 = t->x0 < 1 ? 1 : t->x0, y0 = t->y0, x1 = t->x1 > a->w - 2 ? a->w - 2 : t->x1, y1 = t->y1 > a->h ? a->h : t->y1, w = x1 - x0, h = y1 - y0;
	if (t->wipe == WN || w <= 0 || h <= 0) return;
	if (t->wipe == WC) { for (int y = y0; y < y1; y++) memset(a->p + 4 * (size_t)y * a->w, 0, sizeof(float) * 4 * (size_t)a->w); return; }
	unsigned char *m = calloc((size_t)w * h, 1), *d = calloc((size_t)w * h, 1); if (!m || !d) { free(m); free(d); return; }
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
		const float *p = a->p + 4 * ((size_t)(y0 + y) * a->w + x0 + x), hi = fmaxf(p[0], fmaxf(p[1], p[2])), lo = fminf(p[0], fminf(p[1], p[2]));
		int k = t->wipe == WF;
		if (t->wipe == WP || t->wipe == WB) {   /* the paper here: the lightest within reach on this row */
			float ref = 0; for (int i = -26; i <= 26; i++) { const int X = x0 + x + i; if (X < x0 - 6 || X > x1 + 6 || X < 0 || X >= a->w) continue; const float l = tut_lum(a->p + 4 * ((size_t)(y0 + y) * a->w + X)); if (l > ref) ref = l; }
			k = t->wipe == WP ? tut_lum(p) < ref - 0.07f || hi - lo > 0.12f : tut_lum(p) < ref - 0.27f;
		} else if (t->wipe == WL) k = lo > 0.36f;
		else if (t->wipe == WR) k = p[0] > 0.5f && p[1] < 0.42f;
		m[(size_t)y * w + x] = (unsigned char)k;
	}
	const int gx = t->cap >= 9 || t->wipe == WP ? 2 : 1, gy = t->cap >= 9 ? t->wipe == WP ? 2 : 1 : 0;   /* spread over the letters' soft edges and shadows */
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (m[(size_t)y * w + x])
		for (int j = -gy; j <= gy; j++) for (int i = -gx; i <= gx; i++) { const int X = x + i, Y = y + j; if (X >= 0 && Y >= 0 && X < w && Y < h) d[(size_t)Y * w + X] = 1; }
	const int close = t->wipe == WP || t->wipe == WB ? 6 : 3;   /* (small clean gaps, a button's shine, go too) */
	for (int y = 0; y < h; y++) {
		unsigned char *r = d + (size_t)y * w; float *row = a->p + 4 * ((size_t)(y0 + y) * a->w + x0);
		for (int x = 0, last = -100; x < w; x++) if (r[x]) { if (x - last > 1 && x - last <= close) memset(r + last, 1, (size_t)(x - last)); last = x; }
		for (int x = 0; x < w; x++) if (r[x]) {
			int e = x; while (e < w && r[e]) e++;
			const float *l = row + 4 * (x - 1), *q = row + 4 * e;   /* (x - 1 >= -1 and e <= w: inside the picture) */
			for (int i = x; i < e; i++) { const float f = (float)(i - x + 1) / (e - x + 1); for (int c = 0; c < 4; c++) row[4 * i + c] = l[c] * (1 - f) + q[c] * f; }
			x = e;
		}
	}
	free(m); free(d);
}

/* ---- the text ---- */
enum { TK_ATK, TK_STRONG, TK_BOOST, TK_DASH, TK_LOCK, TK_TARGET, TK_MENU, TK_ACT, TK_HERO, TK_PAGES, TK_BACK, TK_N };
/* each key mark: its name, the bindings (hooks.c's names) */
static const struct { const char *mark, *b1, *b2; } tut_marks[TK_N] = {
	{"atk", "attack", NULL}, {"strong", "strong", NULL}, {"boost", "boost", NULL}, {"dash", "dash", NULL}, {"lock", "lock", NULL}, {"target", "target_prev", "target_next"},
	{"menu", "menu", NULL}, {"act", "action", NULL}, {"hero", "hero", NULL}, {"pages", "left", "right"}, {"back", "back", NULL},
};
static Img tut_keys[TK_N]; static int tut_pad;   /* the keys at 48 * R px, made before the threads start */
static void tut_keys_make(int pad, int R) {
	for (int i = 0; i < TK_N; i++) img_free(&tut_keys[i]);
	tut_pad = icon_pad = pad;
	for (int i = 0; i < TK_N; i++) {
		char b[2][48]; int n = 0; memset(b, 0, sizeof b);
		if (pad && i == TK_PAGES && pad_dpad_whole()) snprintf(b[n++], 48, "Pad %s_dpad", pad_fams[pad_fam]);
		else for (int k = 0; k < 2; k++) { char a[48]; const char *nm = k ? tut_marks[i].b2 : tut_marks[i].b1, *v = nm ? act_bind(nm, a, sizeof a) : NULL; if (bound(v) && !(n && !strcmp(b[0], v))) snprintf(b[n++], 48, "%s", v); }
		if (n) tut_keys[i] = key_group((const char (*)[48])b, n, 0, 0, 48 * R, R);
	}
}
static Img tut_key(int k, float kh, int R) {   /* a key kh points tall (a pad's button: a little smaller) */
	const Img *s = &tut_keys[k]; Img none = {0}; if (!s->p) return none;
	const float f = kh / (48.0f * R); const int w = (int)lroundf(s->w * f), h = (int)lroundf(s->h * f);
	return img_resize(s, w > 0 ? w : 1, h > 0 ? h : 1);
}
static const float tut_ink[][3] = {{0.07f, 0.06f, 0.06f}, {0.66f, 0.02f, 0.03f}, {0.02f, 0.16f, 0.92f}, {0.03f, 0.55f, 0.10f}, {0.98f, 0.98f, 0.98f}, {0.98f, 0.98f, 0.98f}, {0.10f, 0.10f, 0.36f}, {0.24f, 0.13f, 0.07f}, {0.98f, 0.16f, 0.12f}, {0.72f, 0.02f, 0.03f}, {0.97f, 0.97f, 0.97f}, {0.46f, 0.44f, 0.46f}};
typedef struct { Img im; int base, key, ink; float w; int space; } TutWord;   /* a word (or a key) ready to set */
static float tut_adv(const char *s, int n, float sc) {
	const OverlayGlyph *g = NULL; int ng = 0; const unsigned char *pg; float w = 0; if (!vk3_font_get(&g, &ng, &pg)) return 0;
	for (const char *c = s; c < s + n && *c;) { const OverlayGlyph *q = glyph(g, ng, u8next(&c)); w += q ? q->adv : 6; }
	return w * sc;
}
/* the text of an item: words set one after another, a new line at | or where the width ends; one-line places (labels) are
 * squeezed to their width instead */
static void tut_text(Img *a, const TutItem *t, int R, float wide) {   /* wide: how wide the heading there was (Japanese: ours the same) */
	const char *s = t->key ? vk3_ui_opt(t->key) : NULL; if (!s) return;
	enum { MAXW = 160 }; TutWord *w = calloc(MAXW, sizeof *w); int n = 0, ink = t->style, brk[MAXW + 1] = {0}, sp = 0;
	if (!w) return;
	/* Japanese: the pages' own sizes (a line 17.3 a character, a heading 20, a title 27), the kanji's middle above a capital's */
	float cap = !vk3_ja || t->cap >= 18 ? t->cap : (t->cap == 12 && t->style != S_BLUE && t->idx != 59) ? 10.43f : t->cap == 17 ? 16.6f : t->idx == 59 && t->arc == 8 ? 8.6f : t->arc == 10 ? 9.4f : t->cap == 12 ? 12 : t->cap * 0.94f;
	if (vk3_ja && t->arc == 8 && t->cap == 11 && t->style == S_LABEL && !strpbrk(s, "{|")) {   /* a caption: just as wide as the one it stands for */
		float aw = tut_adv(s, (int)strlen(s), 1 / 22.0f); for (const char *c = s; *c; c++) if (*c == ' ') aw += 6 / 22.0f;
		if (aw > 0) cap = (t->x1 - t->x0 - 11) / aw; if (cap > 12) cap = 12;
	}
	else if (vk3_ja && wide > 20) { const float aw = tut_adv(s, (int)strlen(s), 1 / 22.0f); if (aw > 0) cap = wide / (aw - 4 / 22.0f); if (cap > 19) cap = 19; if (cap < 15) cap = 15; }
	const float down = vk3_ja ? 3 * cap * R / 22.0f : 0;
	const float sc = cap * R / 22.0f, kh = t->cap >= 18 ? 34 * (float)R : t->cap * R * (tut_pad ? 1.75f : 2.1f), space = 12 * sc, tw = (float)(!vk3_ja || t->arc != 8 ? t->tw : t->cap == 11 && t->style == S_LABEL ? t->x1 - t->x0 : t->tw == 800 ? 816 : t->tw) * R;
	while (*s && n < MAXW) {
		if (*s == ' ') { sp = 1; s++; continue; }
		if (*s == '|') { brk[n]++; sp = 0; s++; continue; }
		char word[400]; int l = 0;   /* (a Japanese line is one word) */
		if (*s == '{') {
			const char *e = strchr(s, '}'); if (!e) break;
			const int ml = (int)(e - s - 1); const char *mk = s + 1; s = e + 1;
			if (ml == 1 && *mk == 'k') { l = snprintf(word, sizeof word, "%s", tut_pad ? "button" : "key"); }
			else {
				if (ml == 1) ink = *mk == '/' ? t->style : *mk == 'r' ? S_RED : *mk == 'b' ? S_BLUE : *mk == 'g' ? S_GREEN : ink;
				for (int k = 0; k < TK_N; k++) if ((int)strlen(tut_marks[k].mark) == ml && !strncmp(tut_marks[k].mark, mk, (size_t)ml)) { w[n].im = tut_key(k, kh, R); w[n].key = 1; w[n].w = w[n].im.w; w[n].space = sp; sp = 0; n++; break; }
				continue;
			}
		} else while (*s && *s != ' ' && *s != '|' && *s != '{' && l < 399) word[l++] = *s++;
		word[l] = 0;
		w[n].im = label_cov(word, cap * R, &w[n].base); w[n].w = tut_adv(word, l, sc); w[n].ink = ink; w[n].space = sp; sp = 0; n++;
	}
	const int wraps = !vk3_ja && ((t->arc == 8 && t->cap == 12) || (t->arc == 10 && t->idx >= 135 && t->idx <= 142 && t->style == S_BROWN)); const float pitch = 26 * (float)R; float y = (float)t->ty * R;
	for (int i = 0; i < n;) {
		y += brk[i] * pitch;
		int e = i; float lw = 0;
		for (; e < n && (e == i || !brk[e]); e++) { const float add = w[e].w + (e > i && w[e].space ? space : 0); if (wraps && e > i && lw + add > tw) break; lw += add; }
		const float q = lw > tw ? tw / lw : 1; float x = (float)t->tx * R - (t->al == A_C ? lw * q / 2 : 0);
		for (int k = i; k < e; k++) {
			if (k > i && w[k].space) x += space * q;
			Img im = w[k].im;
			if (im.p) {
				Img z = {0}; if (q < 1) { z = img_resize(&im, (int)lroundf(im.w * q) > 0 ? (int)lroundf(im.w * q) : 1, im.h); im = z; }
				if (w[k].key) img_over(a, &im, (int)lroundf(x), (int)lroundf(y - im.h / 2.0f), 1);
				else {
					const float *c = tut_ink[w[k].ink]; const int ly = (int)lroundf(y + cap * R / 2.0f + down) - w[k].base, lx = (int)lroundf(x - 3 * sc * q);   /* (label_cov's own margin of 3) */
					if (w[k].ink == S_LABEL || w[k].ink == S_TITLE) { Img o = cov_pad_blur(&im, 3 * R, R > 1 ? R / 2 : 0, R > 1 ? R / 2 : 1); cov_paint(a, &o, lx - 3 * R, ly - 3 * R + R / 2, 0, 0, 0, 0.75f); img_free(&o); }
					if (w[k].ink == S_REDW) { Img o = cov_pad_blur(&im, 3 * R, R, R > 1 ? R / 2 : 1); cov_paint(a, &o, lx - 3 * R, ly - 3 * R, 1, 1, 1, 1); img_free(&o); }   /* (the lit icons' white rim) */
					cov_paint(a, &im, lx, ly, c[0], c[1], c[2], 1);
				}
				img_free(&z);
			}
			x += w[k].w * q;
		}
		if (e < n && !brk[e]) y += pitch;
		i = e;
	}
	for (int i = 0; i < n; i++) img_free(&w[i].im);
	free(w);
}

/* ---- a page ---- */
/* in Japanese a place with no text of ours stays as the game drew it: the small screens, the race book (its hand is its own) */
static int tut_has(const TutItem *t) { return !vk3_ja || (t->key ? vk3_ui_opt(t->key) != NULL : t->arc == 8); }
static void tut_book_sharp(Img *a, const Img *sm, int R) {   /* the book's own words enlarged with firm edges, as tools/vk3/pic.c does (pic_up) */
	const int x0 = 530, y0 = 320, w = 362, h = 356, W = w * R, H = h * R; const size_t N = (size_t)W * H;
	float *s = malloc(sizeof(float) * w * h), *o = malloc(sizeof(float) * N * 3); if (R < 2 || !s || !o) { free(s); free(o); return; }
	for (int c = 0; c < 3; c++) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) s[y * w + x] = sm->p[4 * ((size_t)(y0 + y) * sm->w + x0 + x) + c]; up1(s, w, h, R, o + N * c); }
	smooth_edges(o, 3, W, H, R, 0.5f * R, 2, 1.0f);
	for (int y = R; y < H - R; y++) for (int x = R; x < W - R; x++) for (int c = 0; c < 3; c++) a->p[4 * ((size_t)(y0 * R + y) * a->w + x0 * R + x) + c] = o[N * c + (size_t)y * W + x];
	free(s); free(o);
}
const char *texpack_find(uint64_t hash);   /* runtime/gfx/texpack.c */
typedef struct { int arc, idx, R, plate; uint64_t hash; unsigned char *px; int w, h; } TutPage;
static void tut_copy(Img *a, int sx, int sy, int dx, int dy, int w, int h) { for (int y = 0; y < h; y++) memmove(a->p + 4 * ((size_t)(dy + y) * a->w + dx), a->p + 4 * ((size_t)(sy + y) * a->w + sx), sizeof(float) * 4 * (size_t)w); }
static int tut_page_draw(void *arg) {
	TutPage *p = arg; char arc[64]; snprintf(arc, sizeof arc, "masterPSP2/GxArchivedFile%03d.dat", p->arc);
	tut_size(p->arc, p->idx, &p->w, &p->h);
	unsigned char *src = vk3_dump_bc3(arc, p->idx, p->w, p->h, &p->hash); if (!src) return 0;
	if (p->plate && texpack_find(p->hash)) { free(src); return 0; }   /* the picture pack has this menu plate (tools/vk3/signs.py: the official one): that one is shown */
	Img sm = img_from_rgba(src, p->w, p->h); free(src); if (!sm.p) return 0;
	if (p->arc == 8 && p->idx == 47) {   /* the R button and the stick stand over the photos' lower edge: the grass beside them goes there, the paper below is wiped */
		tut_copy(&sm, 118, 434, 298, 434, 55, 33); tut_copy(&sm, 354, 382, 354, 434, 27, 33); tut_copy(&sm, 292, 414, 562, 414, 86, 53);   /* (the photos are 270 apart) */
	}
	float wide = 0;
	if (vk3_ja) for (int i = 0; i < NTUT; i++) {   /* the page's heading: its white letters on the dark plate, first to last */
		const TutItem *t = &tut_items[i]; if (t->arc != p->arc || t->idx != p->idx || t->style != S_TITLE) continue;
		int l = 0, r = 0; for (int x = t->x0 + 4; x < t->x1; x++) for (int y = t->y0 + 6; y < t->y1 - 4; y++) { const float *q = sm.p + 4 * ((size_t)y * sm.w + x); if (tut_lum(q) > 0.6f) { if (!l) l = x; r = x + 1; break; } }
		wide = (float)(r - l);
	}
	for (int i = 0; i < NTUT; i++) if (tut_items[i].arc == p->arc && tut_items[i].idx == p->idx && tut_has(&tut_items[i])) tut_wipe(&sm, &tut_items[i]);
	Img a = img_resize(&sm, p->w * p->R, p->h * p->R);
	if (vk3_ja && p->arc == 10 && !p->plate) tut_book_sharp(&a, &sm, p->R);
	img_free(&sm);
	for (int i = 0; i < NTUT; i++) if (tut_items[i].arc == p->arc && tut_items[i].idx == p->idx && tut_has(&tut_items[i])) tut_text(&a, &tut_items[i], p->R, tut_items[i].style == S_TITLE ? wide : 0);
	p->px = img_to_rgba(&a); p->w = a.w; p->h = a.h; img_free(&a); return 1;
}
static int tut_open = -1, tut_gen, tut_R, tut_dev; static uint64_t tut_put[9]; static int tut_nput;
static void tut_draw(int set, int pad, int gen, int R) {
	const uint64_t t0 = SDL_GetTicksNS();
	const OverlayGlyph *g; int ng; const unsigned char *pages; if (!vk3_ui_opt("tut.close") || !vk3_font_get(&g, &ng, &pages)) return;   /* (also: both read in before the threads) */
	tut_keys_make(pad, R);
	TutPage p[9]; SDL_Thread *th[9] = {0}; int n = 0; memset(p, 0, sizeof p);
	for (int i = 0; i < 8 && tut_sets[set].idx[i]; i++) { p[n].arc = tut_sets[set].arc; p[n].idx = tut_sets[set].idx[i]; p[n++].R = R; }
	p[n].arc = 8; p[n].idx = 59; p[n++].R = R;   /* (the strip under them; the book has it too) */
	for (int i = 1; i < n; i++) th[i] = SDL_CreateThread(tut_page_draw, "vk3 tutorial", &p[i]);
	tut_page_draw(&p[0]);
	for (int i = 1; i < n; i++) if (th[i]) SDL_WaitThread(th[i], NULL); else tut_page_draw(&p[i]);
	for (int i = 0; i < tut_nput; i++) { int again = 0; for (int k = 0; k < n; k++) if (p[k].px && p[k].hash == tut_put[i]) again = 1; if (!again) texpack_dyn_set(tut_put[i], NULL, 0, 0); }   /* (the last tutorial's pages: their memory back) */
	tut_nput = 0; int ok = 0; const char *dd = getenv("RECOMP_VK3_KEYICONS_DUMP");
	for (int i = 0; i < n; i++) if (p[i].px) {
		ok++; tut_put[tut_nput++] = p[i].hash; texpack_dyn_set(p[i].hash, p[i].px, (uint32_t)p[i].w, (uint32_t)p[i].h);
		if (dd) { char path[600]; snprintf(path, sizeof path, "%s/tut_%d_%d_%dx%d.rgba", dd, pad, p[i].idx, p[i].w, p[i].h); FILE *f = fopen(path, "wb"); if (f) { fwrite(p[i].px, 4, (size_t)p[i].w * p[i].h, f); fclose(f); } }
		free(p[i].px);
	}
	tut_open = set; tut_gen = gen; tut_R = R; tut_dev = pad;
	fprintf(stderr, "vk3 tutorial: %d of %d pictures drawn at %dx for the %s in %.0f ms\n", ok, n, R, pad ? "gamepad" : "keyboard", (SDL_GetTicksNS() - t0) / 1e6);
}
static int tut_scale(void) { int R = gfx_gpu_render_scale(); return R < 1 ? 1 : R > 3 ? 3 : R; }
/* the plates: once, when the font and the texts are there */
static void tut_plates_draw(void) {
	static int done; if (done) return; done = 1;
	const OverlayGlyph *g; int ng; const unsigned char *pages; if (!vk3_ui_opt("tut.ui.item") || !vk3_font_get(&g, &ng, &pages)) return;
	const uint64_t t0 = SDL_GetTicksNS(); const int n = (int)(sizeof tut_plates / sizeof tut_plates[0]); int ok = 0; const char *dd = getenv("RECOMP_VK3_KEYICONS_DUMP");
	for (int i = 0; i < n; i++) {
		TutPage p = {0}; p.plate = 1; p.arc = tut_plates[i].arc; p.idx = tut_plates[i].idx; p.R = tut_scale(); if (p.R > 2 && tut_plates[i].w > 512) p.R = 2;
		if (!tut_page_draw(&p) || !p.px) continue;
		texpack_dyn_set(p.hash, p.px, (uint32_t)p.w, (uint32_t)p.h); ok++;
		if (dd) { char path[600]; snprintf(path, sizeof path, "%s/ui_%d_%d_%dx%d.rgba", dd, p.arc, p.idx, p.w, p.h); FILE *f = fopen(path, "wb"); if (f) { fwrite(p.px, 4, (size_t)p.w * p.h, f); fclose(f); } }
		free(p.px);
	}
	fprintf(stderr, "vk3 plates: %d of %d drawn in English in %.0f ms\n", ok, n, (SDL_GetTicksNS() - t0) / 1e6);
}
void vk3_tutorial_open(int id, int device, int gen) {   /* hooks.c: the game opens its tutorial <id> */
	const int R = tut_scale(), pad = device == 2;
	for (int i = 0; i < (int)(sizeof tut_sets / sizeof tut_sets[0]); i++) if (tut_sets[i].id == id) { if (i != tut_open || pad != tut_dev || gen != tut_gen || R != tut_R) tut_draw(i, pad, gen, R); return; }
}
void vk3_tutorial_tick(int on, int device, int gen) {   /* hooks.c: each frame; on: a tutorial is on screen */
	tut_plates_draw();
	if (on && tut_open >= 0 && ((device == 2) != tut_dev || gen != tut_gen)) tut_draw(tut_open, device == 2, gen, tut_scale());
}
