/* SPDX-License-Identifier: GPL-3.0-only */
/* EASY MODE: one screen for a new player, over Optimist. Four parts, four knobs, Bluetooth on one button:
 *   KNOB 1 PART   KNOB 2 SOUND   KNOB 3 LOUD   KNOB 4 SPEED
 *   PLAY play / stop   REC record (held: clear the part)   SAVE undo   OCT-/+ lower / higher
 *   GLO Bluetooth: a knob picks the keyboard, SAVE connects (connected: lets go), REC switches Bluetooth off, GLO goes back
 * Any MIDI channel plays the part picked; channel 10 (most controllers' pads) plays the drums (seq_midi.c).
 * HOME and SAVE held three seconds, let go: EASY MODE <-> all of Optimist. It always starts in EASY MODE. Its only settings
 * are Bluetooth's own (the mode and the last device), kept as Optimist keeps them. */
#define EZ_C(r, g, b) RGB(r, g, b)
#define EZ_BG EZ_C(10, 11, 34)
#define EZ_INK EZ_C(14, 15, 45)
#define EZ_FG EZ_C(255, 255, 255)
#define EZ_SOFT EZ_C(168, 174, 222)
#define EZ_OFF EZ_C(44, 47, 92)
#define EZ_RED EZ_C(255, 74, 84)
#define EZ_GREEN EZ_C(63, 220, 155)
#define EZ_BTNS (1u << B_PLAY | 1u << B_REC | 1u << B_SAVE | 1u << B_OCTDN | 1u << B_OCTUP | (FELUCCA_BLE ? 1u << B_GLO : 0u))   /* the buttons in use */
#define EZ_ROWS 5u                                      /* the Bluetooth list's rows on screen */
#define EZ_RETRY_MS 20000u                              /* the last keyboard looked for again, this often, while nothing plays */
#define EZ_USR SMP_NSETS                                /* SAMPLE's SET values from here: USR1.. */
static const uint16_t EZ_COL[4] = {EZ_C(255, 122, 89), EZ_C(255, 201, 51), EZ_C(63, 220, 155), EZ_C(116, 172, 255)};
static struct {
    uint8_t shown, bt, cur, first, eat, scan;
    uint32_t hold, retry, c[8];
    /* what the bands paint (their painters run once a pass: they only draw) */
    const char *say, *kind;
    uint16_t col;
    uint8_t alert, sel, has, link, part;
    uint32_t len, at, lvl, n;
    char nm[24], st[28], row[EZ_ROWS][32];
} ez;

/* the place in the list of the sound a part took last, and its name: a voice of the received DX7 bank is played from the edit
 * buffer, so the list can no longer tell which of its entries it is (nbank.c nb_load) */
static struct { uint32_t sig, at; char nm[14]; } ez_at[NPART];
static uint32_t ez_sig(const track_t *t) { return (t->eng_req + 1u) << 24 | (uint32_t)t->user << 16 | (uint32_t)t->preset << 8 | ((uint32_t)t->p[P_E0] & 255u); }
static uint32_t pre_entry(uint32_t n, char *nm);        /* op_preset.c */
static int ez_smp(const track_t *t)                     /* the user slot a part plays, or -1 */
{
    int32_t v = t->p[P_E0];
    return !is_drum(t) && eng_uid(t->eng_req % NENGINES) == ENG_UID_SAMPLE && v >= (int32_t)EZ_USR &&
           v < (int32_t)(EZ_USR + SMP_USER_SLOTS) ? v - (int32_t)EZ_USR : -1;
}
static int ez_smp_name(uint32_t k, char *b)             /* USRk's name (b holds 12); 0: an empty slot */
{
    const char *h = (const char *)smp_user_xip(k);
    uint32_t i, n = 0;
    if (!usr_nz[k])
        return 0;
    for (i = 0; i < 8u && h[8u + i]; i++)
        if (h[8u + i] >= 32 && h[8u + i] < 127)
            b[n++] = h[8u + i];
    b[n] = 0;
    if (!n)
        str_cpy(b, "MY SOUND", 12);
    return 1;
}
static void ez_sound(int32_t s)                         /* the next / previous sound of the part, round */
{
    uint32_t total, cur, n = 0, k, k_e, usr[SMP_USER_SLOTS], e = 0;
    int32_t to, d = s < 0 ? -1 : 1;
    char b[12];
    if (is_drum(TSEL)) {
        k = drum_kit_pos();
        drum_kit_step(s);
        if (drum_kit_pos() == k)                        /* (at an end: round) */
            for (n = 0; n < DRUM_KITS; n++)
                drum_kit_step(-d);
        return;
    }
    pl_whole = 1;
    cur = preset_pos(&total);
    if (eng_built(ENG_UID_SAMPLE))
        for (k = 0; k < SMP_USER_SLOTS; k++)
            if (ez_smp_name(k, b))
                usr[n++] = k;
    for (k = 0; k < n; k++)
        if ((int32_t)usr[k] == ez_smp(TSEL))
            cur = total + k;
    if (ez_at[song.sel % NPART].sig == ez_sig(TSEL) && ez_at[song.sel % NPART].at < total + n)
        cur = ez_at[song.sel % NPART].at;
    if (cur >= total + n)                               /* (a sound the list does not hold: from its start) */
        cur = d > 0 ? total + n - 1u : 0u;
    to = (int32_t)cur;
    for (k = 0; k < total + n; k++) {
        to = (to + (k ? d : s) + 2 * (int32_t)(total + n)) % (int32_t)(total + n);
        if ((uint32_t)to < total) {
            (void)preset_at((uint32_t)to, &e);
            if (e == PRESET_INIT)                       /* (the engines' bare INITs: passed over) */
                continue;
            k_e = pre_entry((uint32_t)to, ez_at[song.sel % NPART].nm);
            op_preset_go((uint32_t)to);
            if (TSEL->eng_req == k_e)
                break;
        } else {
            set_engine(eng_slot_of(ENG_UID_SAMPLE));
            if (eng_uid(TSEL->eng_req % NENGINES) == ENG_UID_SAMPLE) {
                apply_preset(0);
                TSEL->p[P_E0] = (int16_t)(EZ_USR + usr[(uint32_t)to - total]);
                ez_at[song.sel % NPART].nm[0] = 0;
                break;
            }
        }                                               /* (no memory for its engine now: the next) */
    }
    ez_at[song.sel % NPART].sig = ez_sig(TSEL);
    ez_at[song.sel % NPART].at = (uint32_t)to;
    ui.msg_t = ui.toast_t = 0;
}
#if FELUCCA_BLE
static uint32_t ez_bt_state(void)                       /* 0 off, 1 on, 2 looking / connecting, 3 connected, 4 no calibration */
{
    return !ble_radio_ok() ? 4u : !bt_mode(BT_MIDI) ? 0u : bt_linked(BT_MIDI) ? 3u : bt_connecting(BT_MIDI) ? 2u : 1u;
}
static void ez_bt_open(int on)
{
    ez.bt = (uint8_t)on;
    ez.cur = ez.first = 0;
    if (on && ble_radio_ok() && !bt_mode(BT_MIDI)) {    /* opened: Bluetooth on (AUTO: the last keyboard at power-on) */
        bt_enter(BT_MIDI, BT_AUTO);
        settings_later = 1;
    }
}
static void ez_bt_poll(void)                            /* every pass: the scan follows the screen; the last keyboard again */
{
    uint32_t s = ez_bt_state();
    int want = ez.bt && s == 1u;
    if (want != ez.scan) {
        ez.scan = (uint8_t)want;
        bt_scan(BT_MIDI, want);
    }
    if (s != 1u || song.playing || !bt_has_last(BT_MIDI) || ez.bt || bt_mode(BT_MIDI) != BT_AUTO) {
        ez.retry = fm1_ms;
    } else if (fm1_ms - ez.retry >= EZ_RETRY_MS) {
        ez.retry = fm1_ms;
        bt_go(BT_MIDI);
    }
}
static void ez_bt_save(void)
{
    uint32_t s = ez_bt_state();
    struct ble_dev_key k;
    if (s == 2u || s == 3u) {
        bt_stop(BT_MIDI);
        bt_mode_put(BT_MIDI, BT_MAN);                   /* (let go by hand: not looked for again until it is picked) */
        settings_later = 1;
    } else if (s == 1u && ez.cur < bt_rows(BT_MIDI)) {
        ble_dev_key_of(ez.cur + 1u, &k);
        if (ez.scan)
            ez.scan = 0, bt_scan(BT_MIDI, 0);
        ble_dev_pick_key(&k);
        bt_mode_put(BT_MIDI, BT_AUTO);
        bt_want(BT_MIDI, 1);
        settings_later = 1;
    }
}
static void ez_bt_off(void)
{
    if (ez.scan)
        ez.scan = 0, bt_scan(BT_MIDI, 0);
    bt_enter(BT_MIDI, BT_OFF);
    settings_later = 1;
    ez.bt = 0;
}
#else
static uint32_t ez_bt_state(void) { return 0; }
#endif

static int easy_input(uint32_t pressed, uint32_t held)  /* 1: EASY MODE took this pass */
{
    uint32_t sw = BIT(B_HOME) | BIT(B_SAVE), oc = BIT(B_OCTDN) | BIT(B_OCTUP), id, k, b;
    int32_t s;
    if ((held & sw) == sw) {
        if (!ez.hold)
            ez.hold = fm1_ms ? fm1_ms : 1u;
        if (!ez.eat && fm1_ms - ez.hold >= 3000u) {
            ez.eat = 1;
            ui_message("LET GO TO SWITCH");
        }
    } else {
        ez.hold = 0;
        if (ez.eat && !(held & sw)) {
            ez.eat = 0;
            easy_on = !easy_on;
#if FELUCCA_BLE
            if (ez.scan)
                ez.scan = 0, bt_scan(BT_MIDI, 0);
#endif
            ez.bt = ez.shown = 0;
            song.octave = 0;
            op_clean = 0;
            go_home();
            ui.force = 1;
            ui_message(easy_on ? "EASY MODE" : "ALL OF OPTIMIST");
            op_held = held;
            return 1;
        }
    }
    if (!easy_on)
        return 0;
#if FELUCCA_BLE
    ez_bt_poll();
#endif
    for (id = 0; id < 14u; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        op_t0[id] = op_btn_ms(id, 0);
        b = panel_btn_of(id);
        if (b == B_PLAY) {
            if (!ft_owns_press()) {
                arrangement_enabled = 0;
                transport_req = song.playing ? 2 : 1;
            }
#if FELUCCA_BLE
        } else if (b == B_GLO) {
            ez_bt_open(!ez.bt);
        } else if (ez.bt && b == B_HOME) {
            ez_bt_open(0);
        } else if (ez.bt && b == B_SAVE) {
            ez_bt_save();
        } else if (ez.bt && b == B_REC) {
            ez_bt_off();
#endif
        } else if (b == B_REC) {
            rh.trk = song.sel;                          /* (as op_press: held then, rec_held undoes the press and clears) */
            rh.lane = -1;
            rh.prev_rec = song.rec;
            rh.prev_wait = rec_wait;
            rh.t0 = op_t0[id];
            rh.ring = rh.motion = rh.scn = 0;
            arrangement_enabled = 0;
            rh.on = (uint8_t)op_rec();
        } else if (b == B_OCTDN || b == B_OCTUP) {
            if ((held & oc) == oc)
                song.octave = 0;
            else if (!is_drum(TSEL))
                song.octave += b == B_OCTDN ? (song.octave > -3 ? -1 : 0) : (song.octave < 3 ? 1 : 0);
        } else if (b == B_SAVE && (held & sw) != sw) {
            ui_message(undo_apply(0) ? "UNDONE" : "NOTHING TO UNDO");
        }
    }
    rec_held(held);
    if (ez.bt) {
        for (s = 0, k = 0; k < NE; k++)
            s += panel_enc(k);
#if FELUCCA_BLE
        k = bt_rows(BT_MIDI);
        ez.cur = (uint8_t)(k ? clamp((int32_t)ez.cur + (s > 0) - (s < 0), 0, (int32_t)k - 1) : 0);
#endif
    } else {
        if ((s = panel_enc(EN_K1) + panel_enc(EN_ALGO)) != 0 && !ft_on)
            track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, (int32_t)NTRK - 1));
        if ((s = panel_enc(EN_K2) + panel_enc(EN_PRESET)) != 0)
            ez_sound(clamp(s, -4, 4));
        if ((s = panel_enc(EN_K3)) != 0) {
            int16_t *v = is_drum(TSEL) ? &song.g[G_DRLVL] : &TSEL->p[P_LEVEL];
            const param_desc_t *d = is_drum(TSEL) ? &GP[G_DRLVL] : &TP[P_LEVEL];
            TSEL->p[P_MUTE] = 0;
            *v = (int16_t)clamp(*v + accel(EN_K3, s, d->max - d->min), d->min, d->max);
        }
        if ((s = panel_enc(EN_K4) + panel_enc(EN_SELECT)) != 0)
            song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_K4, s, 200), GP[G_BPM].min, GP[G_BPM].max);
    }
    op_held = held;
    op_clean = 0;
    if (ly_lock != LY_PLAY)
        ly_lock = LY_PLAY;                              /* (the keys always play) */
    return 1;
}

/* ---- the screen: bands drawn again only when what they show changes */
static uint32_t ez_h(uint32_t h, const char *s) { for (; *s; s++) h = h * 31u + (uint8_t)*s; return h; }
static int ez_new(uint32_t i, uint32_t sig)
{
    sig = sig * 2u + 1u;
    if (!ui.force && ez.c[i] == sig)
        return 0;
    ez.c[i] = sig;
    return 1;
}
static void ez_mid(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x - text_w(f, s) / 2, y, f, s, c); }
static int ez_has(const track_t *t, uint32_t i) { return is_drum(t) ? dstep_mask(&t->dstep[i]) != 0u : step_on(&t->step[i]); }
static const char *const EZ_PART[4] = {"1", "2", "3", "DRUM"};
static void ez_p_say(void)
{
    if (ez.alert)
        cv_rect(0, 0, 240, 30, EZ_RED);
    ez_mid(120, 7, &FONT_S, ez.say, ez.alert ? EZ_FG : ez.col);
    if (ez.link)                                        /* Bluetooth: on (grey), connected (blue) */
        cv_text(214, 7, &FONT_S, "BT", ez.alert ? EZ_FG : ez.link == 3u ? EZ_COL[3] : EZ_OFF);
}
static void ez_p_part(void)
{
    uint16_t c = EZ_COL[ez.part], f = ez.sel ? EZ_INK : c, b = ez.sel ? c : EZ_OFF;
    cv_rect(3, 0, 46, 48, b);
    cv_rect(1, 1, 50, 46, b);
    cv_rect(0, 3, 52, 42, b);
    ez_mid(26, ez.part < 3u ? 5 : 12, ez.part < 3u ? &FONT_L : &FONT_S, EZ_PART[ez.part], f);
    if (ez.has)
        cv_rect(14, 38, 24, 4, f);
}
static void ez_p_name(void)
{
    const felucca_font_t *f = text_w(&FONT_L, ez.nm) <= 232 ? &FONT_L : &FONT_S;
    ez_mid(120, f == &FONT_L ? 2 : 10, f, ez.nm, EZ_FG);
    ez_mid(120, 38, &FONT_S, ez.kind, ez.col);
}
static void ez_p_tune(void)
{
    uint32_t i, bar = ez.at == 0xFFu ? 0u : ez.at / 16u;
    for (i = 0; i < 16u; i++) {
        uint32_t st = bar * 16u + i;
        if (st < ez.len)
            cv_rect(8 + (int32_t)i * 14, 2, 12, 12, st == ez.at ? EZ_FG : ez_has(TSEL, st) ? ez.col : EZ_OFF);
    }
}
static void ez_p_knobs(void)
{
    static const char *const KN[4] = {"PART", "SOUND", "LOUD", "SPEED"};
    uint32_t c;
    char b[12];
    cv_rect(8, 0, 224, 2, EZ_OFF);
    for (c = 0; c < 4u; c++)
        ez_mid(34 + (int32_t)c * 57, 7, &FONT_S, KN[c], EZ_SOFT);
    ez_mid(34, 26, &FONT_S, EZ_PART[song.sel & 3u], EZ_FG);
    ez_mid(91, 26, &FONT_S, "<   >", EZ_FG);
    cv_rect(128, 31, 40, 8, EZ_OFF);
    cv_rect(128, 31, (int32_t)ez.lvl * 40 / 127, 8, ez.col);
    fmt_int(b, song.g[G_BPM]);
    ez_mid(205, 26, &FONT_S, b, EZ_FG);
}
#if FELUCCA_BLE
static void ez_p_bhead(void)
{
    ez_mid(120, 4, &FONT_L, "BLUETOOTH", EZ_COL[3]);
    ez_mid(120, 42, &FONT_S, ez.st, ez.alert ? EZ_RED : ez.link == 3u ? EZ_GREEN : EZ_SOFT);
}
static void ez_p_list(void)
{
    uint32_t i;
    if (ez.link == 3u)                                  /* connected: its name, large */
        ez_mid(120, 40, text_w(&FONT_L, ez.nm) <= 232 ? &FONT_L : &FONT_S, ez.nm, EZ_FG);
    for (i = 0; ez.link == 1u && i < EZ_ROWS && ez.first + i < ez.n; i++) {
        int on = ez.first + i == ez.cur;
        if (on)
            cv_rect(8, (int32_t)i * 24, 224, 22, EZ_COL[3]);
        ez_mid(120, (int32_t)i * 24 + 3, &FONT_S, ez.row[i], on ? EZ_INK : EZ_FG);
    }
}
static void ez_p_bfoot(void)
{
    cv_rect(8, 0, 224, 2, EZ_OFF);
    ez_mid(120, 6, &FONT_S, ez.link == 2u ? "SAVE: STOP" : ez.link == 3u ? "SAVE: DISCONNECT" : ez.link == 1u && ez.n ? "SAVE: CONNECT" : "", EZ_FG);
    ez_mid(120, 26, &FONT_S, "GLO: BACK    REC: OFF", EZ_SOFT);
}
static void ez_bt_draw(void)
{
    const char *tag;
    int32_t bars;
    uint32_t i, s = ez_bt_state(), sig;
    char nm[BLE_NAME_MAX + 1u];
    ez.link = (uint8_t)s;
    ez.n = s == 1u ? bt_rows(BT_MIDI) : 0u;
    if (ez.cur >= ez.n)
        ez.cur = (uint8_t)(ez.n ? ez.n - 1u : 0u);
    if (ez.cur < ez.first)
        ez.first = ez.cur;
    if (ez.cur >= ez.first + EZ_ROWS)
        ez.first = (uint8_t)(ez.cur - EZ_ROWS + 1u);
    ez.alert = s == 4u;
    str_cpy(ez.st, s == 4u ? "NOT SET UP ON THIS FM-1" : s == 3u ? "CONNECTED" : s == 2u ? "CONNECTING..." :
                   ez.n ? "TURN A KNOB TO CHOOSE" : "SWITCH YOUR KEYBOARD ON", sizeof ez.st);
    if (s == 1u && ui.msg_t)                            /* (why the last try failed) */
        str_cpy(ez.st, ui.msg, sizeof ez.st);
    if (ez_new(0, ez_h(s + 1u, ez.st)))
        cv_whole(0, 68, EZ_BG, ez_p_bhead);
    bt_last_name(BT_MIDI, nm);
    str_cpy(ez.nm, nm[0] ? nm : "KEYBOARD", sizeof ez.nm);
    sig = ez_h(s * 7u + ez.cur * 131u + ez.first * 1009u + ez.n * 65537u, ez.nm);
    for (i = 0; i < EZ_ROWS && ez.first + i < ez.n; i++) {
        bt_row(BT_MIDI, ez.first + i, ez.row[i], &tag, &bars);
        if (!ez.row[i][0])
            str_cpy(ez.row[i], "NO NAME", sizeof ez.row[i]);
        sig = ez_h(sig, ez.row[i]);
    }
    if (ez_new(1, sig))
        cv_whole(70, 120, EZ_BG, ez_p_list);
    if (ez_new(2, s * 2u + (ez.n != 0u)))
        cv_whole(192, 48, EZ_BG, ez_p_bfoot);
}
#endif
static void easy_draw(void)
{
    static const char *const KIND[8] = {"BASS", "KEYS", "ORGAN", "SOFT PAD", "LEAD", "PLUCK", "STAB", "EFFECT"};
    const track_t *t = TSEL;
    uint32_t c, i, sig, view = 1u + ez.bt;
    int u = ez_smp(t);
    if (!bank_ready)
        bank_resolve();
    if (ez.shown != view || ui.force) {
        ez.shown = (uint8_t)view;
        lcd_fill(0, 0, 240, 240, EZ_BG);
        memset(ez.c, 0, sizeof ez.c);
    }
#if FELUCCA_BLE
    if (ez.bt) {
        ez_bt_draw();
        ui.force = 0;
        return;
    }
#endif
    ez.link = (uint8_t)ez_bt_state();
    if (ez.link == 4u)
        ez.link = 0;
    ez.len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    ez.at = song.playing ? t->seq_idx % ez.len : 0xFFu;
    ez.alert = 0;
    if (rh.ring) ez.say = "KEEP HOLDING TO CLEAR", ez.alert = 1;
    else if (ui.msg_t || ui.toast_t) ez.say = ui.msg;
    else if (ft_on) ez.say = "PRESS REC TO FINISH", ez.alert = 1;
    else if (rec_wait) ez.say = "PLAY A KEY TO START", ez.alert = 1;
    else if (song.rec && song.playing) ez.say = "RECORDING", ez.alert = 1;
    else if (song.playing) ez.say = "PLAYING";
    else ez.say = "PLAY THE KEYS";
    ez.col = song.playing ? EZ_GREEN : EZ_SOFT;
    if (ez_new(0, ez_h(ez.alert * 3u + song.playing + ez.link * 11u, ez.say)))
        cv_whole(0, 30, EZ_BG, ez_p_say);
    for (c = 0; c < 4u && c < NTRK; c++) {              /* the parts: the one picked is lit; a bar under a part with a tune */
        uint32_t l2 = (uint32_t)clamp(trk[c].p[P_SLEN], 1, NSTEP);
        ez.part = (uint8_t)c;
        ez.sel = c == song.sel;
        for (ez.has = 0, i = 0; i < l2 && !ez.has; i++)
            ez.has = ez_has(&trk[c], i) != 0;
        if (ez_new(1u + c, ez.sel + ez.has * 2u))
            cv_whole_w(8u + c * 57u, 38, 52, 48, EZ_BG, ez_p_part);
    }
    ez.col = EZ_COL[song.sel & 3u];
    ez.kind = "MY SOUND";
    if (is_drum(t)) {
        str_cpy(ez.nm, drum_kit_name(), sizeof ez.nm);
        ez.kind = "DRUM KIT";
    } else if (u >= 0) {
        if (!ez_smp_name((uint32_t)u, ez.nm))
            str_cpy(ez.nm, "EMPTY", sizeof ez.nm);
    } else if (ez_at[song.sel % NPART].nm[0] && ez_at[song.sel % NPART].sig == ez_sig(t)) {
        str_cpy(ez.nm, ez_at[song.sel % NPART].nm, sizeof ez.nm);
    } else if (user_of(t) < UP_SLOTS) {
        up_name(user_of(t), ez.nm);
    } else {
        str_cpy(ez.nm, preset_name(t->eng_req % NENGINES, t->preset), sizeof ez.nm);
    }
    if (!is_drum(t) && u < 0) {
        ez.kind = ENGINES[t->eng_req % NENGINES]->name;
        for (i = 0; i < NBANK && user_of(t) >= UP_SLOTS; i++)
            if (bank_ready && bank_eng(bank_ix[i]) == t->eng_req % NENGINES && bank_pi[bank_ix[i]] == t->preset) {
                ez.kind = KIND[BANK[bank_ix[i]].kind & 7u];
                break;
            }
    }
    if (ez_new(5, ez_h(ez_h(song.sel * 7u + 1u, ez.kind), ez.nm)))
        cv_whole(98, 60, EZ_BG, ez_p_name);
    for (sig = ez.at * 7u + ez.len + song.sel * 1009u, i = 0; i < ez.len; i++)
        sig = sig * 31u + (uint32_t)ez_has(t, i);
    if (ez_new(6, sig))
        cv_whole(164, 16, EZ_BG, ez_p_tune);
    ez.lvl = t->p[P_MUTE] ? 0u : (uint32_t)clamp(is_drum(t) ? song.g[G_DRLVL] : t->p[P_LEVEL], 0, 127);
    if (ez_new(7, ez.lvl + (uint32_t)song.g[G_BPM] * 131u + song.sel * 65537u))
        cv_whole(188, 48, EZ_BG, ez_p_knobs);
    ui.force = 0;
}
