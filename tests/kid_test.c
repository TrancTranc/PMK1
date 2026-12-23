/* SPDX-License-Identifier: GPL-3.0-only */
/* My First Groovebox (firmware/src/kid.c) on the host: ui_pages_test.c's harness (the real firmware on a framebuffer),
 * built with KARMA_KID=1 and the generated piano (KARMA_KID=1 tools/gen_samples.py).
 *   cc -O2 -w -DKARMA_KID=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal tests/kid_test.c build/host/libplx.a -lc++ -lm
 *   kid_test DIR     DIR/kid-*.ppm: the screens; DIR/kid-sounds.raw + .txt: each sound's middle C, for a listen */
#define KARMA_KID 1
#define UI_PAGES_HARNESS_ONLY 1
#include "ui_pages_test.c"
#include "../firmware/src/kid.c"

static float cap[FS * 4u];
static uint32_t ncap;
static int32_t cap_peak;
static void kframe(void)                         /* one frame, as main.c runs it; the sound into cap[] */
{
    uint32_t q, i;
    static int32_t o[CTL * 2];
    for (q = 0; q < 22u; q++) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t a = o[2u * i] < 0 ? -o[2u * i] : o[2u * i];
            cap_peak = a > cap_peak ? a : cap_peak;
            if (ncap < FS * 4u)
                cap[ncap++] = (float)(o[2u * i] + o[2u * i + 1u]) / 65536.0f;
        }
    }
    kid_input(); kid_leds(); kid_draw(); fm1_ms += 16;
}
static void kframes(uint32_t n) { while (n--) kframe(); }
static void kpress(uint32_t b) { edges_btn |= BT(b); fm1_in.buttons |= BT(b); kframe(); fm1_in.buttons &= ~BT(b); kframe(); }
static void kturn(uint32_t role, int32_t n) { encs[panel.enc[role]] += n * panel.dir[role]; kframe(); }
static void keys(uint32_t m) { fm1_in.notes = m; kframes(2); }
static uint32_t voices(void) { return voices_busy(); }

/* the pitch heard, in semitones from the note's own, by autocorrelation around whole octaves of it */
static double corr_at(const float *x, uint32_t n, double lag)
{
    double a = 0, b = 0, c = 0;
    uint32_t i, l = (uint32_t)lag;
    double f = lag - l;
    for (i = 0; i + l + 1u < n; i++) {
        double y = x[i + l] * (1 - f) + x[i + l + 1u] * f;
        a += x[i] * y, b += x[i] * x[i], c += y * y;
    }
    return a / (sqrt(b * c) + 1e-9);
}

int main(int argc, char **argv)
{
    uint32_t i, k, ok;
    char path[512], nm[64];
    outdir = argc > 1 ? argv[1] : "build/host";
    panel = PANEL_DEFAULT;
    layers_init();
    settings.palette = 4;
    palette_set(4);
    host_tracks_init();
    for (i = 0; i < NPART; i++) { set_engine_of(&trk[i], TRK_DEF[i][0]); apply_preset_to(&trk[i], TRK_DEF[i][1]); trk[i].engine = trk[i].eng_req; }

    for (ok = 1, i = 0; i < KID_NSND; i++) {
        if (kid_preset(&KID_SND[i]) < 0)
            ok = 0, printf("ui: no preset %s\n", KID_SND[i].preset);
        if (i && KID_SND[i].fam != KID_SND[i - 1u].fam && KID_SND[i].fam != KID_SND[i - 1u].fam + 1u)
            ok = 0, printf("ui: %s out of its family\n", KID_SND[i].name);
        if (62 + kid_text_w(&KF_TEXT, KID_SND[i].name) > 226)
            ok = 0, printf("ui: %s too wide\n", KID_SND[i].name);
    }
    check(ok, "every sound is a factory preset, in its family's row, and its name fits the card");
    for (ok = 1, i = 0; i < KID_NFAM; i++)
        ok &= kid_count(i) >= 3u;
    check(ok, "every family has three sounds or more");

    /* power-on over what someone left in KARMA */
    for (i = 0; i < NPART; i++) {
        trk[i].p[P_QUANT] = 2, trk[i].p[P_SCALE] = 5, trk[i].p[P_ROOT] = 3, trk[i].p[P_CHORD] = 1;
        trk[i].p[P_MUTE] = 1, trk[i].p[P_LEVEL] = 0, trk[i].p[P_TFLT] = -60, trk[i].p[P_TRANS] = 5;
    }
    song.sel = 3, song.octave = 2, ly_lock = LY_FX, song.solo = 2;
    kid_start();
    kframes(3);
    ppm("kid-start");
    check(!strcmp(KID_SND[kid.snd].name, "Grand Piano") && TSEL->eng_req == ENGI_SAMPLE, "power-on: the grand piano");
    for (ok = 1, k = 0; k < 27u; k++) {
        keys(1u << k);
        ok &= kid.note == 53u + k && kid.held && kid.n == 1u && voices() >= 1u;
        ok &= KID_BLACK(kid.note % 12u) == (strlen(N_NOTE[kid.note % 12u]) == 2u);
        ok &= KID_LETTER[KID_STEP[kid.note % 12u]][0] == N_NOTE[kid.note % 12u][0];
        keys(0);
        ok &= !kid.held && kid.note == 53u + k;
    }
    check(ok, "27 keys, F3 to G5, each its own piano note, named right, whatever scale or chord was left on");
    keys(1u << 11); ppm("kid-e4");
    keys(0); ppm("kid-e4-off");
    keys(1u << 7 | 1u << 11 | 1u << 14); ppm("kid-chord");
    check(kid.n == 3u && kid.on[0] == 60 && kid.on[1] == 64 && kid.on[2] == 67 && kid.note == 67, "a chord: three notes on the staff, the top one named");
    keys(1u << 7 | 1u << 11);
    check(kid.note == 64 && kid.held, "the top one let go: the next one named");
    keys(0);
    keys(1u << 13); ppm("kid-fsharp");
    kpress(B_SCL); kframe(); ppm("kid-solfa");
    check(kid_solfa && (lights_word() >> 30 & 1u), "SEL: Do Re Mi, kept in the settings word");
    lights_from_word(lights_word());
    check(kid_solfa, "read back from it");
    kpress(B_SCL); check(!kid_solfa, "SEL again: C D E");
    keys(0);
    keys(1u << 0); ppm("kid-f3"); keys(0);
    keys(1u << 5); ppm("kid-bflat"); keys(0);
    keys(1u << 7 | 1u << 9); ppm("kid-second"); keys(0);

    for (ok = 1, i = 0; i < NB; i++) {              /* KARMA's layers are out of reach */
        if (i == B_OCTDN || i == B_OCTUP || i == B_SCL)
            continue;
        edges_btn |= BT(i); fm1_in.buttons |= BT(i); kframes(20);
        keys(1u << 7);
        ok &= kid.note == 60u && kid.held && ui.layer == LY_PLAY && !ui.menu;
        keys(0);
        fm1_in.buttons &= ~BT(i); kframes(3);
        ok &= !song.playing && !song.rec && !rec_wait;
    }
    check(ok, "any other button held: the keys still play notes, no layer, menu, transport or recording");
    kpress(B_EDIT); ppm("kid-soon");
    kframes(60);

    for (i = 0; i < 5u; i++) kpress(B_OCTUP);
    check(song.octave == KID_OCT, "OCT+ stops two octaves up");
    keys(1u << 26); check(kid.note == 103u, "the highest key: G7"); ppm("kid-g7"); keys(0);
    keys(1u << 19); ppm("kid-c7"); keys(0);
    for (i = 0; i < 9u; i++) kpress(B_OCTDN);
    check(song.octave == -KID_OCT, "OCT- stops two octaves down");
    keys(1u << 0); check(kid.note == 29u, "the lowest key: F1"); ppm("kid-f1"); keys(0);
    edges_btn |= BT(B_OCTDN) | BT(B_OCTUP); fm1_in.buttons |= BT(B_OCTDN) | BT(B_OCTUP); kframe();
    fm1_in.buttons = 0; kframe();
    check(song.octave == 0, "both: back to the middle");
    keys(1u << 7); kpress(B_OCTUP); kframe();
    check(kid.note == 60u && kid.held, "OCT+ under a held key: it keeps its name");
    keys(0); kpress(B_OCTDN); kframes(4);
    check(!voices() || TSEL->v[0].gate == 0, "and lets go");

    for (ok = 1, i = 0; i < KID_NFAM; i++) {
        snprintf(nm, sizeof nm, "kid-fam%u", i); kframe(); ppm(nm);
        ok &= KID_SND[kid.snd].fam == i && kid.snd == kid_first(i);
        kturn(EN_K1, 1);
    }
    check(ok && kid.snd == 0, "KNOB 1: the eight families, round to the piano");
    for (i = 0; i < kid_count(KF_PIANO); i++) kturn(EN_K2, 1);
    check(kid.snd == 0, "KNOB 2: round the family's sounds");
    kturn(EN_K2, -1); check(kid.snd == 2, "and back"); kturn(EN_PRESET, 1); check(kid.snd == 0, "PRESETS does the same");
    kturn(EN_SELECT, -1); check(KID_SND[kid.snd].fam == KF_SPACE, "SELECT walks the families"); kturn(EN_SELECT, 1);

    {   /* every sound: heard, not clipped, in tune with the name on the screen, silent after */
        FILE *raw, *txt;
        uint32_t quiet = 1, tune = 1, ends = 1;
        snprintf(path, sizeof path, "%s/kid-sounds.raw", outdir); raw = fopen(path, "wb");
        snprintf(path, sizeof path, "%s/kid-sounds.txt", outdir); txt = fopen(path, "w");
        for (i = 0; i < KID_NSND; i++) {
            double rms = 0, best = -1, at = 0, c, s, per = (double)FS / 261.6256;
            uint32_t j, n0;
            kid_sound(i); kframes(120);
            ncap = 0, cap_peak = 0;
            fm1_in.notes = 1u << 7; kframes(60); n0 = ncap;
            fm1_in.notes = 0; kframes(60);
            for (j = 0; j < n0; j++) rms += cap[j] * cap[j];
            rms = 10 * log10(rms / n0 + 1e-12);
            for (s = -2.5; s <= 2.5; s += 0.05) {   /* four periods: an octave or two below lines up too */
                c = corr_at(cap + 8000, 14000, 4 * per / pow(2, s / 12));
                if (c > best) best = c, at = s;
            }
            fprintf(txt, "%-14s rms %6.1f dB peak %5d  pitch %+5.2f (%.2f)\n", KID_SND[i].name, rms, cap_peak, at, best);
            fwrite(cap, 4, ncap, raw);
            if (rms < -45 || cap_peak > 32767) quiet = 0, printf("ui: %s: %.1f dB, peak %d\n", KID_SND[i].name, rms, cap_peak);
            if (best > 0.8 && fabs(at) > 0.35) tune = 0, printf("ui: %s: %+.2f semitones off (%.2f)\n", KID_SND[i].name, at, best);
            for (j = 0; j < 900u && voices(); j++) kframe();
            if (voices()) ends = 0, printf("ui: %s: still sounding\n", KID_SND[i].name);
        }
        fclose(raw); fclose(txt);
        check(quiet, "every sound is heard and does not clip");
        check(tune, "every sound plays the note the screen names");
        check(ends, "every sound ends after its key");
    }
    srand(7);                                       /* hands all over it: every draw on the screen, nothing hangs */
    for (i = 0; i < 20000u; i++) {
        uint32_t r = (uint32_t)rand();
        if (r % 3u == 0) fm1_in.notes ^= 1u << (r / 7u % 27u);
        if (r % 11u == 0) { uint32_t b = 1u << (r / 13u % 14u); edges_btn |= b & ~fm1_in.buttons; fm1_in.buttons ^= b; }
        if (r % 17u == 0) encs[r / 19u % 7u] += (int32_t)(r / 23u % 7u) - 3;
        if (r % 997u == 0) ui.force = 1;
        kframe();
    }
    fm1_in.notes = 0; fm1_in.buttons = 0; kframes(900);
    check(!voices() && kid.n == 0 && !kid.held, "20000 frames of random play: every note let go");
    check(!song.playing && !song.rec && ui.layer == LY_PLAY && !ui.menu, "still in PLAY");
    printf("ui: %d failed\n", fails);
    return fails != 0;
}
