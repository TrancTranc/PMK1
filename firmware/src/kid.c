/* SPDX-License-Identifier: GPL-3.0-only */
/* My First Groovebox: a layer over KARMA for a child (KARMA_KID=1). KARMA's engines, voices, effects, keyboard and
 * storage do the work, unchanged; its screens, layers and menus are not reached, and these three take the place of
 * ui_input, ui_leds and ui_draw in the main loop (main.c) and in the browser simulator (web/emu/sloop_web.c).
 *
 * PLAY, the only mode so far. The keys are a piano: no scale lock, no chords, no layers, whatever was left in the
 * FM-1 before. The screen names the last key and shows what is held on a staff.
 *   KNOB 1, SELECT    the sound family         KNOB 2, PRESETS   the sound in it
 *   OCT- / OCT+       two octaves each way, both together: back to the middle
 *   SEL               the note names: C D E or Do Re Mi (kept with the settings)
 * It always starts on the grand piano, and saves nothing else: the project KARMA kept in the flash stays as it was. */
#include "kid_assets.h"

#define KC_BG RGB(16, 19, 28)
#define KC_CARD RGB(28, 34, 51)
#define KC_PILL RGB(58, 68, 96)
#define KC_BLUE RGB(47, 124, 246)              /* PLAY */
#define KC_BLUE_D RGB(27, 79, 168)
#define KC_SOFT RGB(201, 211, 230)
#define KC_SKY RGB(143, 182, 255)
#define KC_NOTE RGB(255, 210, 63)
#define KC_REST RGB(140, 122, 66)              /* the last note, let go */
#define KID_OCT 2                              /* octaves each way */

/* -------------------------------------------------------- the sounds --- */
/* Factory presets by name (an engine's table may change order; tests/kid_test.c finds each one). The engine decides
 * the track: KARMA gives each synth track its own engines (engines.c eng_allowed). Left out: presets where one key
 * plays a chord or a noise, or in another key than its own, as the screen would name the wrong note. */
enum { KF_PIANO, KF_KEYS, KF_BELLS, KF_STRINGS, KF_WINDS, KF_BASS, KF_LEADS, KF_SPACE, KID_NFAM };
static const struct { const char *name; uint16_t c; const kid_pic_t *pic; } KID_FAM[KID_NFAM] = {
    {"Piano family", KC_BLUE, &KP_F_PIANO},
    {"Keys family", RGB(20, 150, 160), &KP_F_KEYS},
    {"Bells family", RGB(214, 140, 0), &KP_F_BELLS},
    {"Strings family", RGB(200, 70, 60), &KP_F_STRINGS},
    {"Winds family", RGB(40, 150, 80), &KP_F_WINDS},
    {"Bass family", RGB(120, 80, 200), &KP_F_BASS},
    {"Leads family", RGB(210, 70, 150), &KP_F_LEADS},
    {"Space family", RGB(70, 90, 200), &KP_F_SPACE},
};
/* trim: LEVEL steps (1/2 dB) that bring the sounds to about the grand piano's loudness; e1: the engine's second parameter
 * + 1 (0: the preset's own). KARMA's bells, bars and FM sounds sit between the notes, or a fifth above them: here they
 * take the setting whose overtones are a note's (tests/kid_test.c measures both) */
typedef struct { uint8_t fam, e; const char *preset, *name; int8_t trim; uint8_t e1; } kid_snd_t;
static const kid_snd_t KID_SND[] = {
    {KF_PIANO, ENGI_SAMPLE, "GRAND PNO", "Grand Piano", 0, 0},
    {KF_PIANO, ENGI_SAMPLE, "DUSTY PNO", "Dusty Piano", 0, 0},
    {KF_PIANO, ENGI_SAMPLE, "LOFI KEYS", "Dreamy Piano", -3, 0},
    {KF_KEYS, ENGI_JUNO, "JUNO KEYS", "Synth Keys", 0, 0},
    {KF_KEYS, ENGI_PRISM, "DIGI KEYS", "Robot Keys", -4, 0},
    {KF_KEYS, ENGI_PRISM, "PD KEYS", "Rubber Keys", -5, 0},
    {KF_KEYS, ENGI_JUNO, "JUNO ORGAN", "Organ", -14, 0},
    {KF_KEYS, ENGI_PRISM, "GLASS ORGAN", "Glass Organ", 9, 0},
    {KF_BELLS, ENGI_PRISM, "FM BELL", "Magic Bell", -7, 65},
    {KF_BELLS, ENGI_PRISM, "MODAL BELL", "Big Bell", -5, 41},
    {KF_BELLS, ENGI_ELEM, "PICK CHIME", "Wind Chime", 0, 35},
    {KF_BELLS, ENGI_PRISM, "MODAL WOOD", "Wood Blocks", 6, 45},
    {KF_BELLS, ENGI_ELEM, "PICKED BAR", "Music Box", 0, 35},
    {KF_STRINGS, ENGI_PRISM, "KS HARP", "Harp", -4, 0},
    {KF_STRINGS, ENGI_PRISM, "KS GUITAR", "Guitar", -5, 0},
    {KF_STRINGS, ENGI_ELEM, "BOW STRING", "Violin", 9, 0},
    {KF_STRINGS, ENGI_JUNO, "JUNO STRING", "Orchestra", -8, 0},
    {KF_STRINGS, ENGI_JUNO, "JUNO PAD", "Soft Clouds", 0, 0},
    {KF_WINDS, ENGI_JUNO, "JUNO BRASS", "Brass Band", -6, 0},
    {KF_WINDS, ENGI_ELEM, "PIPE", "Pipe", 0, 0},
    {KF_WINDS, ENGI_ELEM, "BREATHY", "Breathy Flute", -3, 0},
    {KF_BASS, ENGI_JUNO, "JUNO BASS", "Funky Bass", -5, 0},
    {KF_BASS, ENGI_JUNO, "SUB 106", "Deep Bass", -10, 0},
    {KF_BASS, ENGI_ACID, "TB ACID", "Acid Bass", -4, 0},
    {KF_BASS, ENGI_PRISM, "FM BASS", "Metal Bass", -9, 65},
    {KF_LEADS, ENGI_PRISM, "VA SAW LEAD", "Laser Lead", -7, 65},
    {KF_LEADS, ENGI_PRISM, "CHIP LEAD", "Video Game", 0, 0},
    {KF_LEADS, ENGI_JUNO, "JUNO LEAD", "Hero Lead", -4, 0},
    {KF_LEADS, ENGI_PRISM, "SUPER SWARM", "Bee Swarm", 6, 0},
    {KF_SPACE, ENGI_PRISM, "VOX TABLE", "Alien Choir", 0, 0},
    {KF_SPACE, ENGI_JUNO, "JUNO SWEEP", "Space Sweep", -6, 0},
    {KF_SPACE, ENGI_PRISM, "TERRAIN PAD", "Moon Base", 5, 0},
    {KF_SPACE, ENGI_ELEM, "BOUNCE BAR", "Bouncy Ball", 0, 35},
};
#define KID_NSND NELEM(KID_SND)

static const char *const KID_LETTER[7] = {"C", "D", "E", "F", "G", "A", "B"};
static const char *const KID_SOLFA[7] = {"Do", "Re", "Mi", "Fa", "Sol", "La", "Ti"};
static const uint8_t KID_STEP[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};   /* pitch class -> letter; black: the sharp */
#define KID_BLACK(pc) ((0x54Au >> (pc)) & 1u)

static struct {
    uint8_t snd;                                /* KID_SND */
    uint8_t note, held;                         /* the last key played (0 none yet), and whether it is still down */
    uint8_t n, on[8];                           /* the notes held, low to high */
    uint32_t keys;                              /* the keys they are on */
    uint32_t sig_head, sig_name, sig_staff, sig_card, sig_foot;
} kid;

static int kid_preset(const kid_snd_t *s)
{
    const engine_t *e = ENGINES[s->e];
    uint32_t k;
    for (k = 0; k < e->npresets; k++)
        if (str_eq(e->presets[k].name, s->preset))
            return (int)k;
    return -1;
}
static uint32_t kid_first(uint32_t fam)
{
    uint32_t i = 0;
    while (i < KID_NSND - 1u && KID_SND[i].fam != fam)
        i++;
    return i;
}
static uint32_t kid_count(uint32_t fam)
{
    uint32_t i, n = 0;
    for (i = 0; i < KID_NSND; i++)
        n += KID_SND[i].fam == fam;
    return n;
}

/* a sound onto the track its engine lives on; that track is the one the keys play. A preset sets the whole sound, but
 * not what KARMA counts as the mix or the song's key (ui.c param_kept): those go back to a plain piano keyboard */
static void kid_sound(uint32_t i)
{
    static const uint8_t PLAIN[] = {P_LEVEL, P_PAN, P_MUTE, P_ROOT, P_SCALE, P_QUANT, P_CHORD, P_TFLT, P_STRUM, P_VLEAD};
    const kid_snd_t *s = &KID_SND[i % KID_NSND];
    int pi = kid_preset(s);
    uint32_t t = 0, k;
    while (t < NPART - 1u && !eng_allowed(&trk[t], s->e))
        t++;
    track_select(t);
    for (k = 0; k < NELEM(PLAIN); k++)
        trk[t].p[PLAIN[k]] = TP[PLAIN[k]].def;
    if (trk[t].eng_req != s->e)
        set_engine_of(&trk[t], s->e);
    apply_preset_to(&trk[t], pi < 0 ? 0u : (uint32_t)pi);
    trk[t].p[P_LEVEL] = (int16_t)(TP[P_LEVEL].def + s->trim);
    if (s->e1)
        trk[t].p[P_E0 + 1u] = (int16_t)(s->e1 - 1u);
    trk[t].p[P_AMODE] = 0;                      /* (one key, one note) */
    panic_req |= (1u << NTRK) - 1u;             /* the track left behind falls silent too */
    kid.snd = (uint8_t)(i % KID_NSND);
}
static void kid_family(int32_t d)
{
    int32_t f = (KID_SND[kid.snd].fam + d) % (int32_t)KID_NFAM;
    kid_sound(kid_first((uint32_t)(f < 0 ? f + KID_NFAM : f)));
}
static void kid_browse(int32_t d)               /* round and round inside the family */
{
    uint32_t fam = KID_SND[kid.snd].fam, a = kid_first(fam);
    int32_t n = (int32_t)kid_count(fam), k = ((int32_t)(kid.snd - a) + d) % n;
    kid_sound(a + (uint32_t)(k < 0 ? k + n : k));
}

/* power-on, after the panel, the layers and the tracks are set up */
static void kid_start(void)
{
    ly_lock = LY_PLAY;
    song.octave = 0;
    song.solo = 0;
    memset(&kid, 0, sizeof kid);
    kid_sound(0);
    ui.force = 1;
}

/* ------------------------------------------------------------- input --- */
/* what the keyboard plays (seq.c key_down): the notes, not the keys, as OCT may move while a key is down */
static void kid_notes(void)
{
    uint32_t k, now = 0, i, j;
    kid.n = 0;
    kid.held = 0;
    for (k = 0; k < 27u; k++) {
        uint8_t nt = kb_nt[k][0];
        if (kb_kind[k] != KS_NOTE || !kb_n[k])
            continue;
        now |= 1u << k;
        if (!((kid.keys >> k) & 1u))
            kid.note = nt;                      /* (several at once: the highest) */
        for (i = 0; i < kid.n && kid.on[i] < nt; i++)
            ;
        if ((i < kid.n && kid.on[i] == nt) || kid.n >= NELEM(kid.on))
            continue;
        for (j = kid.n++; j > i; j--)
            kid.on[j] = kid.on[j - 1u];
        kid.on[i] = nt;
    }
    kid.keys = now;
    for (i = 0; i < kid.n; i++)
        kid.held |= kid.on[i] == kid.note;
    if (kid.n && !kid.held) {                   /* the last one let go, others still down: name the highest */
        kid.note = kid.on[kid.n - 1u];
        kid.held = 1;
    }
}

static void kid_input(void)
{
    uint32_t pressed = fm1_input_edges(0), notes = fm1_input_note_edges(), id;
    uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
    int32_t s;
    enc_hold = 0;
    if (pressed || notes)
        ui_input_ms = fm1_ms;
    midi_entry();                               /* (empties the queue of a MIDI keyboard's notes) */
    for (id = 0; id < 14u; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        switch (panel_btn_of(id)) {
        case B_OCTDN:
        case B_OCTUP:
            if ((fm1_in.buttons & both) == both)
                song.octave = 0;
            else
                song.octave = (int8_t)clamp(song.octave + (panel_btn_of(id) == B_OCTUP ? 1 : -1), -KID_OCT, KID_OCT);
            break;
        case B_SCL:
            kid_solfa = (uint8_t)!kid_solfa;
            settings_later = 1;
            break;
        case B_EDIT:
            ui_message("Sound Lab: coming soon!");
            break;
        case B_SEQ:
            ui_message("Beats: coming soon!");
            break;
        case B_ARP:
            ui_message("Loops: coming soon!");
            break;
        default:
            break;
        }
    }
    if ((s = panel_enc(EN_K1) + panel_enc(EN_SELECT)) != 0)
        kid_family(s);
    if ((s = panel_enc(EN_K2) + panel_enc(EN_PRESET)) != 0)
        kid_browse(s);
    panel_enc(EN_ALGO);                         /* (nothing yet: their turns do not pile up) */
    panel_enc(EN_K3);
    panel_enc(EN_K4);
    kid_notes();
}

/* the keys down lit, the Cs glowing: where to put her thumb. HOME is PLAY's button */
static void kid_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, dl[FM1_NCOL] = {0}, bl[FM1_NCOL] = {0};
    static uint8_t ready;
    uint32_t k, c, keys = fm1_in.notes;
    if (!ready) {
        led_pos_init();
        ready = 1;
    }
    led_put(nl, panel.btn[B_HOME], 1);
    led_put(nl, panel.btn[B_OCTDN], song.octave < 0);
    led_put(nl, panel.btn[B_OCTUP], song.octave > 0);
    for (k = 0; k < 27u; k++) {
        led_put(nl, 14u + k, (int)((keys >> k) & 1u));
        led_put(dl, 14u + k, (53u + k) % 12u == 0u && !((keys >> k) & 1u));
    }
    if (lights_lvl)
        for (k = 0; k < NB; k++)
            led_put(bl, panel.btn[k], 1);
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led[c] = nl[c];
        fm1_led_dim[c] = dl[c];
        fm1_led_bg[c] = (uint8_t)(bl[c] & ~nl[c]);
    }
    fm1_led_bg_ns = LIGHTS_NS[lights_lvl % LIGHTS_N];
}

/* ----------------------------------------------------------- drawing --- */
static void kid_blend(int32_t x, int32_t y, uint16_t c, uint32_t a)   /* a 0..15 over what the canvas holds */
{
    uint32_t d, i, r, g, b;
    if (!a || (uint32_t)x >= cv_w || (uint32_t)y >= cv_h)
        return;
    i = (uint32_t)y * cv_w + (uint32_t)x;
    d = swap16(cv_px[i]);
    r = ((c >> 11) * a + (d >> 11) * (15u - a) + 7u) / 15u;
    g = (((c >> 5) & 63u) * a + ((d >> 5) & 63u) * (15u - a) + 7u) / 15u;
    b = ((c & 31u) * a + (d & 31u) * (15u - a) + 7u) / 15u;
    cv_px[i] = swap16(r << 11 | g << 5 | b);
}
static void kid_alpha(int32_t x0, int32_t y0, uint32_t w, uint32_t h, const uint8_t *px, uint16_t c)
{
    uint32_t x, y, row = (w + 1u) / 2u;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            uint32_t v = px[y * row + x / 2u];
            kid_blend(x0 + (int32_t)x, y0 + (int32_t)y, c, x & 1u ? v & 15u : v >> 4);
        }
}
static void kid_pic(int32_t x, int32_t y, const kid_pic_t *p, uint16_t c) { kid_alpha(x, y, p->w, p->h, p->px, c); }

static const kid_glyph_t *kid_glyph(const kid_font_t *f, char ch)
{
    uint32_t i;
    for (i = 0; i < f->n; i++)
        if (f->g[i].ch == (uint8_t)ch)
            return &f->g[i];
    return &f->g[0];
}
static int32_t kid_text_w(const kid_font_t *f, const char *s)
{
    int32_t w = 0;
    for (; *s; s++)
        w += kid_glyph(f, *s)->adv;
    return w;
}
static int32_t kid_text(int32_t x, int32_t y, const kid_font_t *f, const char *s, uint16_t c)   /* -> the end x */
{
    for (; *s; s++) {
        const kid_glyph_t *g = kid_glyph(f, *s);
        kid_alpha(x + g->x, y + g->y, g->w, g->h, f->px + g->off, c);
        x += g->adv;
    }
    return x;
}
static void kid_round(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)   /* a rounded box */
{
    int32_t i, j;
    cv_rect(x, y + r, w, h - 2 * r, c);
    cv_rect(x + r, y, w - 2 * r, h, c);
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {               /* the corners: 4 x 4 samples a pixel */
            int32_t a = 0, u, v;
            for (v = 0; v < 4; v++)
                for (u = 0; u < 4; u++) {
                    int32_t dx = 8 * (r - i) - 2 * u - 1, dy = 8 * (r - j) - 2 * v - 1;
                    a += dx * dx + dy * dy <= 64 * r * r;
                }
            a = a * 15 / 16;
            kid_blend(x + i, y + j, c, (uint32_t)a);
            kid_blend(x + w - 1 - i, y + j, c, (uint32_t)a);
            kid_blend(x + i, y + h - 1 - j, c, (uint32_t)a);
            kid_blend(x + w - 1 - i, y + h - 1 - j, c, (uint32_t)a);
        }
}

/* the bands: the header 0..27, the note's name and the staff side by side 28..157, the sound's card 158..207, the
 * hints 208..239. Each is drawn again only when what it shows changed */
#define KID_BODY_Y 28
#define KID_BODY_H 130
#define KID_NAME_W 104
#define KID_CARD_Y 158
#define KID_CARD_H 50
#define KID_FOOT_Y 208
#define KID_FOOT_H 32
static int kid_new(uint32_t *was, uint32_t sig)
{
    sig |= 0x80000000u;
    if (!ui.force && *was == sig)
        return 0;
    *was = sig;
    return 1;
}

static void kid_draw_head(void)
{
    int32_t bars = batt_shown(), i, w;
    char b[12] = "Octave ";
    if (!kid_new(&kid.sig_head, (uint32_t)(bars << 4 | (song.octave + 8))))
        return;
    fmt_int(b + 7, 4 + song.octave);            /* (the octave of the keyboard's first C) */
    cv_begin(240, KID_BODY_Y, KC_BLUE);
    kid_text(10, 5, &KF_TEXT, "PLAY", C_WHITE);
    w = kid_text_w(&KF_SMALL, b);
    kid_round(202 - w - 10, 5, w + 10, 18, 5, KC_BLUE_D);
    kid_text(202 - w - 5, 7, &KF_SMALL, b, C_WHITE);
    cv_rect(210, 8, 18, 12, C_WHITE);
    cv_rect(211, 9, 16, 10, KC_BLUE);
    cv_rect(228, 11, 2, 6, C_WHITE);
    for (i = 0; i < bars; i++)
        cv_rect(213 + 4 * i + i / 2, 11, 3, 6, C_WHITE);
    cv_blit(0, 0);
}

static void kid_draw_name(void)
{
    uint32_t pc = kid.note % 12u, st = KID_STEP[pc], sharp = KID_BLACK(pc);
    uint16_t c = kid.held ? KC_NOTE : KC_REST;
    const kid_font_t *f = kid_solfa ? &KF_SOLFA : &KF_NOTE;
    const char *big = (kid_solfa ? KID_SOLFA : KID_LETTER)[st], *sub = (kid_solfa ? KID_LETTER : KID_SOLFA)[st];
    int32_t w, x;
    if (!kid_new(&kid.sig_name, (uint32_t)(kid.note | kid.held << 8 | kid_solfa << 9)))
        return;
    cv_begin(KID_NAME_W, KID_BODY_H, KC_BG);
    if (!kid.note) {                            /* nothing played yet */
        kid_text((KID_NAME_W - kid_text_w(&KF_TEXT, "Play")) / 2 + 4, 44, &KF_TEXT, "Play", C_WHITE);
        kid_text((KID_NAME_W - kid_text_w(&KF_TEXT, "a key!")) / 2 + 4, 66, &KF_TEXT, "a key!", C_WHITE);
        cv_blit(0, KID_BODY_Y);
        return;
    }
    w = kid_text_w(f, big) + (sharp ? KP_SHARP_S.w + 1 : 0);
    x = (KID_NAME_W - w) / 2 + 4;
    x = kid_text(x, 22 + (56 - f->h) / 2, f, big, c);
    if (sharp)
        kid_pic(x + 1, kid_solfa ? 20 : 14, &KP_SHARP_S, c);
    w = kid_text_w(&KF_TEXT, sub) + (sharp ? kid_text_w(&KF_TEXT, "#") : 0);
    x = kid_text((KID_NAME_W - w) / 2 + 4, 92, &KF_TEXT, sub, KC_SOFT);
    if (sharp)
        kid_text(x, 92, &KF_TEXT, "#", KC_SOFT);
    cv_blit(0, KID_BODY_Y);
}

/* A staff position is a white key counted from C-1: 7 to an octave, one position = half a line gap. The treble staff
 * from middle C up, the bass staff below it, as in a piano book; two octaves up or down would run off the screen, so
 * those are written an octave nearer with 8va / 8vb. The newest note picks the staff; what is held with it shows
 * where it fits on the same one */
#define ST_GAP 12                               /* between two lines */
#define ST_BOT 89                               /* the bottom line */
#define ST_X 12
#define ST_W 118
static int32_t kid_pos(uint32_t n) { return (int32_t)(n / 12u * 7u + KID_STEP[n % 12u]); }

static void kid_staff_note(uint32_t n, int32_t base, int32_t shift, int32_t x, uint16_t c)
{
    int32_t p = kid_pos(n) + shift - base, y = ST_BOT - p * ST_GAP / 2, i;   /* p: 0 = the bottom line, 8 the top */
    for (i = -2; i >= p; i -= 2)
        cv_rect(x - 14, ST_BOT - i * ST_GAP / 2, 28, 1, KC_SOFT);
    for (i = 10; i <= p; i += 2)
        cv_rect(x - 14, ST_BOT - i * ST_GAP / 2, 28, 1, KC_SOFT);
    if (KID_BLACK(n % 12u))
        kid_pic(x - 21, y - KP_SHARP.h / 2, &KP_SHARP, c);
    kid_pic(x - KP_HEAD.w / 2, y - KP_HEAD.h / 2, &KP_HEAD, c);
}
static void kid_draw_staff(void)
{
    uint32_t i, treble = kid.note >= 60u || !kid.note, sig = kid.note | (uint32_t)kid.held << 7;
    int32_t base = kid_pos(treble ? 64u : 43u), shift = 0, lo = 99, hi = -99, px = 99, dx = 0;   /* E4, G2: the bottom lines */
    uint16_t c = kid.held ? KC_NOTE : KC_REST;
    for (i = 0; i < kid.n; i++)
        sig = sig * 131u + kid.on[i];
    if (!kid_new(&kid.sig_staff, sig))
        return;
    cv_begin(240 - KID_NAME_W, KID_BODY_H, KC_BG);
    for (i = 0; i < 5u; i++)
        cv_rect(ST_X, ST_BOT - (int32_t)i * ST_GAP, ST_W, 1, KC_SOFT);
    if (treble)
        kid_pic(ST_X + 3, ST_BOT - 4 * ST_GAP - 18, &KP_TREBLE, KC_SOFT);
    else
        kid_pic(ST_X + 3, ST_BOT - 4 * ST_GAP, &KP_BASS, KC_SOFT);
    if (kid.note) {
        if (kid.note > 84u)
            shift = kid.note > 96u ? -14 : -7;
        else if (kid.note < 40u)
            shift = 7;
        if (shift) {
            const char *t = shift == -14 ? "15ma" : shift < 0 ? "8va" : "8vb";
            kid_text(ST_X + ST_W - kid_text_w(&KF_SMALL, t), shift < 0 ? 2 : KID_BODY_H - 16, &KF_SMALL, t, KC_SKY);
        }
        for (i = 0; i < (kid.held ? kid.n : 1u); i++) {
            uint32_t n = kid.held ? kid.on[i] : kid.note;
            int32_t p = kid_pos(n) + shift - base;
            if (p < -5 || p > 12)
                continue;
            dx = p - px == 1 && !dx ? 17 : 0;   /* (neighbours: side by side) */
            px = p;
            lo = p < lo ? p : lo;
            hi = p > hi ? p : hi;
            kid_staff_note(n, base, shift, 84 + dx, n == kid.note ? c : C_WHITE);
        }
        if (lo + hi < 8)                        /* the stem: up from the right, down from the left */
            cv_rect(84 + 7, ST_BOT - hi * ST_GAP / 2 - 38, 2, 36 + (hi - lo) * ST_GAP / 2, c);
        else
            cv_rect(84 - 9, ST_BOT - hi * ST_GAP / 2 + 2, 2, 36 + (hi - lo) * ST_GAP / 2, c);
    }
    cv_blit(KID_NAME_W, KID_BODY_Y);
}

static void kid_draw_card(void)
{
    const kid_snd_t *s = &KID_SND[kid.snd];
    uint32_t fam = s->fam;
    char b[12];
    if (!kid_new(&kid.sig_card, kid.snd))
        return;
    cv_begin(240, KID_CARD_H, KC_BG);
    kid_round(10, 0, 220, KID_CARD_H, 9, KC_CARD);
    kid_round(18, 7, 36, 36, 7, KID_FAM[fam].c);
    kid_pic(21, 12, KID_FAM[fam].pic, C_WHITE);
    kid_text(62, 6, &KF_SMALL, KID_FAM[fam].name, KC_SKY);
    kid_text(62, 24, &KF_TEXT, s->name, C_WHITE);
    fmt_int(b, (int32_t)(kid.snd - kid_first(fam)) + 1);
    str_cpy(b + str_len(b), "/", 2);
    fmt_int(b + str_len(b), (int32_t)kid_count(fam));
    kid_text(222 - kid_text_w(&KF_SMALL, b), 7, &KF_SMALL, b, KC_SOFT);
    cv_blit(0, KID_CARD_Y);
}

static int32_t kid_hint(int32_t x, const char *key, const char *what)
{
    int32_t w = kid_text_w(&KF_SMALL, key);
    kid_round(x, 7, w + 8, 18, 4, KC_PILL);
    kid_text(x + 4, 9, &KF_SMALL, key, C_WHITE);
    return kid_text(x + w + 12, 9, &KF_SMALL, what, KC_SOFT);
}
static void kid_draw_foot(void)                 /* the hints, or a message in their place */
{
    if (!kid_new(&kid.sig_foot, ui.msg_t ? str_hash(1u, ui.msg) : 0u))
        return;
    if (ui.msg_t) {
        cv_begin(240, KID_FOOT_H, KC_BLUE);
        kid_text((240 - kid_text_w(&KF_SMALL, ui.msg)) / 2, 9, &KF_SMALL, ui.msg, C_WHITE);
    } else {
        cv_begin(240, KID_FOOT_H, KC_BG);
        kid_hint(kid_hint(kid_hint(12, "K1", "family") + 11, "K2", "sound") + 11, "OCT", "up");
    }
    cv_blit(0, KID_FOOT_Y);
}

static void kid_draw(void)
{
    ui.frame++;
    if (boot_draw())
        return;
    pads_tick();
    kid_draw_name();
    kid_draw_staff();
    kid_draw_card();
    kid_draw_head();
    kid_draw_foot();
    ui_timers();
    ui.force = 0;
}
