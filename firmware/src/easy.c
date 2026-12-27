/* SPDX-License-Identifier: GPL-3.0-only */
/* EASY MODE: one screen for a new player, on top of SLOOP. Four parts, four knobs:
 *   KNOB 1 PART   KNOB 2 SOUND   KNOB 3 LOUD   KNOB 4 SPEED
 *   PLAY play / stop   REC record (hold: clear the part)   SAVE undo   OCT-/+ lower / higher
 * The other buttons do nothing. HOME and SAVE held together for three seconds switch between EASY MODE and all of
 * SLOOP. (Not OCT- + OCT+: five seconds of those is SLOOP's UBOOT, off in EASY MODE, main.c.) It always starts in EASY MODE. No setting is stored: projects, presets, samples and backups are SLOOP's own.
 * SOUND also lists the user samples (USR1..4) that hold something, after the presets. */
static uint8_t easy_on = 1, easy_shown;
static uint32_t easy_t0, easy_eat;
static uint32_t easy_c[8];                              /* what each strip shows */
#define EZ_RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
#define EZ_BG EZ_RGB(10, 11, 34)
#define EZ_INK EZ_RGB(14, 15, 45)
#define EZ_FG EZ_RGB(255, 255, 255)
#define EZ_SOFT EZ_RGB(168, 174, 222)
#define EZ_OFF EZ_RGB(44, 47, 92)
#define EZ_RED EZ_RGB(255, 74, 84)
#define EZ_GREEN EZ_RGB(63, 220, 155)
static const uint16_t EZ_COL[4] = {EZ_RGB(255, 122, 89), EZ_RGB(255, 201, 51), EZ_RGB(63, 220, 155), EZ_RGB(116, 172, 255)};
#define EZ_SAMPLE 4u                                    /* the SAMPLE engine, its SET values 8..11 = USR1..4 */
#define EZ_USR 8u

UI_SMALL static int easy_usr_name(uint32_t k, char *b)     /* USRk's name (b holds 12); 0 = an empty slot */
{
    const smp_user_hdr_t *h = (const smp_user_hdr_t *)smp_user_xip(k);
    uint32_t i, n = 0;
    if (!usr_nz[k])
        return 0;
    for (i = 0; i < 8u; i++) {
        char c = ((const char *)h)[8u + i];
        if (!c)
            break;
        if (c >= 32 && c < 127)
            b[n++] = c;
    }
    b[n] = 0;
    if (!n)
        str_cpy(b, "MY SOUND", 12);
    return 1;
}
UI_SMALL static int easy_usr_of(const track_t *t)          /* the user slot a part plays, or -1 */
{
    return !is_drum(t) && t->eng_req == EZ_SAMPLE && t->p[P_E0] >= (int32_t)EZ_USR && t->p[P_E0] < (int32_t)EZ_USR + 4
               ? t->p[P_E0] - (int32_t)EZ_USR : -1;
}
UI_SMALL static void easy_sound(int32_t s)                 /* the next / previous sound of the part */
{
    uint32_t total, cur, n = 0, k, usr[4];
    int32_t to;
    char b[12];
    if (is_drum(TSEL)) {                                  /* the kits SLOOP comes with, round */
        to = TDRUM->p[P_E0] + s;
        TDRUM->p[P_E0] = (int16_t)(to < 0 ? 36 : to > 36 ? 0 : to);
        return;
    }
    cur = preset_pos(&total);
    for (k = 0; k < 4u; k++)
        if (easy_usr_name(k, b))
            usr[n++] = k;
    if (easy_usr_of(TSEL) >= 0)
        for (k = 0; k < n; k++)
            if ((int32_t)usr[k] == easy_usr_of(TSEL))
                cur = total + k;
    to = ((int32_t)cur + s) % (int32_t)(total + n);
    if (to < 0)
        to += (int32_t)(total + n);
    if ((uint32_t)to < total) {
        preset_go((uint32_t)to);
    } else {
        select_engine(EZ_SAMPLE);
        apply_preset(0);
        TSEL->p[P_E0] = (int16_t)(EZ_USR + usr[(uint32_t)to - total]);
    }
}
UI_SMALL static void easy_leave(void) { easy_shown = 0; layer_shown = 0; rec_shown = 0; lcd_fill(0, 0, 240, 240, C_BLACK); ui.force = 1; }

/* 1: EASY MODE took this pass. pressed: the buttons that went down */
UI_SMALL static int easy_input(uint32_t *pressed)
{
    uint32_t dn = 1u << panel.btn[B_OCTDN], up = 1u << panel.btn[B_OCTUP], id, k, b;
    uint32_t sw = (1u << panel.btn[B_HOME]) | (1u << panel.btn[B_SAVE]);
    int32_t s;
    if ((fm1_in.buttons & sw) == sw) {
        if (!easy_t0)
            easy_t0 = fm1_ms ? fm1_ms : 1u;
        if (!easy_eat && fm1_ms - easy_t0 >= 3000u) {
            easy_eat = 1;
            ui_message("LET GO TO SWITCH");
        }
    } else {
        easy_t0 = 0;
        if (easy_eat && !(fm1_in.buttons & sw)) {         /* both up: switch (held, they would open SLOOP's own screens) */
            easy_eat = 0;
            easy_on = !easy_on;
            layer_unlock();
            ui.layer = LY_PLAY;
            ui.hold_kind = 0;
            ui.menu = 0;
            ui.sheet = 0;
            vis_on = 0;
            song.seq_mode = 0;
            song.octave = 0;
            go_home();
            easy_leave();
            ui_message(easy_on ? "EASY MODE" : "ALL OF SLOOP");
            return 1;
        }
    }
    if (!easy_on)
        return 0;
    kb_grid = 0;
    holds_input(*pressed, fm1_ms);                        /* REC: record, hold = clear */
    for (id = 0; id < 14u; id++) {
        if (!((*pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        if (b == B_PLAY) {
            if (!ft_owns_press()) {
                arrangement_enabled = 0;
                transport_req = song.playing ? 2 : 1;
            }
        } else if (b == B_OCTDN || b == B_OCTUP) {
            if ((fm1_in.buttons & (dn | up)) == (dn | up))
                song.octave = 0;
            else if (!is_drum(TSEL))
                song.octave += b == B_OCTDN ? (song.octave > -3 ? -1 : 0) : (song.octave < 3 ? 1 : 0);
        } else if (b == B_SAVE && (fm1_in.buttons & sw) != sw) {
            ui_message(undo_swap(0) ? "UNDONE" : "NOTHING TO UNDO");
        }
    }
    if ((s = panel_enc(EN_K1) + panel_enc(EN_ALGO)) != 0 && !ft_on)
        track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NTRK - 1));
    if ((s = panel_enc(EN_K2) + panel_enc(EN_PRESET)) != 0) {
        easy_sound(clamp(s, -4, 4));
        ui.msg_t = 0;          /* (the screen shows it: no "ENGINE ..." message) */
    }
    if ((s = panel_enc(EN_K3)) != 0)
        tracks_edit(1, s);
    if ((s = panel_enc(EN_K4)) != 0 || (s = panel_enc(EN_SELECT)) != 0)
        song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_K4, s, 200), GP[G_BPM].min, GP[G_BPM].max);
    for (k = 0; k < NE; k++)
        enc_hold |= 1u << k;
    return 1;
}

static void ez_mid(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x - text_w(f, s) / 2, y, f, s, c); }
UI_SMALL static int ez_new(uint32_t i, uint32_t sig)
{
    sig = sig * 2u + 1u;
    if (!ui.force && easy_c[i] == sig)
        return 0;
    easy_c[i] = sig;
    return 1;
}
UI_SMALL static void ez_tile(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)   /* soft corners */
{
    cv_rect(x + 3, y, w - 6, h, c);
    cv_rect(x + 1, y + 1, w - 2, h - 2, c);
    cv_rect(x, y + 3, w, h - 6, c);
}
UI_SMALL static void easy_draw(void)
{
    static const char *const PART[4] = {"1", "2", "3", "DRUM"};
    static const char *const KN[4] = {"PART", "SOUND", "LOUD", "SPEED"};
    static const char *const KIND[8] = {"BASS", "KEYS", "ORGAN", "SOFT PAD", "LEAD", "PLUCK", "STAB", "EFFECT"};
    const track_t *t = TSEL;
    uint32_t c, i, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), at = song.playing ? t->seq_idx % len : 0xFFu, lvl;
    uint16_t col = EZ_COL[song.sel & 3u];
    const char *say, *kind;
    char nm[24], b[12];
    int usr = easy_usr_of(t), alert = 0;
    if (!easy_shown || layer_shown) {
        easy_shown = 1;
        layer_shown = 0;
        lcd_fill(0, 0, 240, 240, EZ_BG);
        ui.force = 1;
    }
    /* what is happening now */
    if (ui.msg_t) say = ui.msg;
    else if (ft_on) say = "PRESS REC TO FINISH", alert = 1;
    else if (rec_wait) say = "PLAY A KEY TO START", alert = 1;
    else if (song.rec && song.playing) say = "RECORDING", alert = 1;
    else if (song.playing) say = "PLAYING";
    else say = "PLAY THE KEYS";
    if (ez_new(0, str_hash((uint32_t)alert * 3u + song.playing, say))) {
        cv_begin(240, 30, alert ? EZ_RED : EZ_BG);
        ez_mid(120, 7, &FONT_S, say, alert ? EZ_FG : song.playing ? EZ_GREEN : EZ_SOFT);
        cv_blit(0, 0);
    }
    /* the four parts: the one the keys play is lit; a bar under those with a tune in them */
    for (c = 0; c < 4u; c++) {
        uint32_t has = 0, sel = c == song.sel, l2 = (uint32_t)clamp(trk[c].p[P_SLEN], 1, NSTEP);
        for (i = 0; i < l2 && !has; i++)
            has = step_is_on(&trk[c], i) != 0;
        if (!ez_new(1u + c, sel + has * 2u))
            continue;
        cv_begin(52, 48, EZ_BG);
        ez_tile(0, 0, 52, 48, sel ? EZ_COL[c] : EZ_OFF);
        if (c < 3u)
            ez_mid(26, 5, &FONT_L, PART[c], sel ? EZ_INK : EZ_COL[c]);
        else
            ez_mid(26, 12, &FONT_S, PART[c], sel ? EZ_INK : EZ_COL[c]);
        if (has)
            cv_rect(14, 38, 24, 4, sel ? EZ_INK : EZ_COL[c]);
        cv_blit(8u + c * 57u, 38);
    }
    /* its sound */
    kind = "MY SOUND";
    if (is_drum(t)) {
        str_cpy(nm, DRUM_KIT_DESC.names[t->p[P_E0]], sizeof nm);
        kind = "DRUM KIT";
    } else if (usr >= 0) {
        if (!easy_usr_name((uint32_t)usr, nm))
            str_cpy(nm, "EMPTY", sizeof nm);
    } else {
        trk_short_name(song.sel, nm);
        if (user_of(t) >= UP_SLOTS) {
            uint32_t n = base_pos(&i);
            kind = n < NBANK ? KIND[BANK[n].kind & 7u] : "";
        }
    }
    if (ez_new(5, str_hash(song.sel * 7u + str_hash(1u, kind), nm))) {
        const felucca_font_t *f = text_w(&FONT_L, nm) <= 232 ? &FONT_L : &FONT_S;
        cv_begin(240, 60, EZ_BG);
        ez_mid(120, f == &FONT_L ? 2 : 10, f, nm, EZ_FG);
        ez_mid(120, 38, &FONT_S, kind, col);
        cv_blit(0, 98);
    }
    /* its tune: 16 boxes, the bar being played */
    {
        uint32_t bar = at == 0xFFu ? 0u : at / 16u, sig = steps_hash(t) * 31u + at * 7u + len + song.sel * 1009u;
        if (ez_new(6, sig)) {
            cv_begin(240, 16, EZ_BG);
            for (i = 0; i < 16u; i++) {
                uint32_t st = bar * 16u + i;
                if (st < len)
                    cv_rect(8 + (int32_t)i * 14, 2, 12, 12, st == at ? EZ_FG : step_is_on(t, st) ? col : EZ_OFF);
            }
            cv_blit(0, 164);
        }
    }
    /* what the four knobs do, over the knobs */
    lvl = t->p[P_MUTE] ? 0u : trk_level(song.sel);
    if (ez_new(7, lvl + (uint32_t)song.g[G_BPM] * 131u + song.sel * 65537u)) {
        cv_begin(240, 48, EZ_BG);
        cv_rect(8, 0, 224, 2, EZ_OFF);
        for (c = 0; c < 4u; c++)
            ez_mid(34 + (int32_t)c * 57, 7, &FONT_S, KN[c], EZ_SOFT);
        ez_mid(34, 26, &FONT_S, PART[song.sel & 3u], EZ_FG);
        ez_mid(91, 26, &FONT_S, "<   >", EZ_FG);
        cv_rect(128, 31, 40, 8, EZ_OFF);
        cv_rect(128, 31, (int32_t)lvl * 40 / 127, 8, col);
        fmt_int(b, song.g[G_BPM]);
        ez_mid(205, 26, &FONT_S, b, EZ_FG);
        cv_blit(0, 188);
    }
}
