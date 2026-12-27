/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of EASY MODE with Bluetooth (firmware/src/ui/optimist/op_easy.c) over the UI test's panel, screen and stand-in radio. */
#define UI_OPTIMIST_NO_MAIN 1
#include "ui_optimist_test.c"

#define CK(x) check(!!(x), #x)
static int nsteps(uint32_t c) { int n = 0; for (uint32_t i = 0; i < NSTEP; i++) n += ez_has(&trk[c], i) != 0; return n; }
static uint32_t snd(void) { return is_drum(TSEL) ? drum_kit_pos() : TSEL->eng_req * 100u + TSEL->preset + (ez_at[song.sel % 3u].at + 1u) * 10000u + (ez_smp(TSEL) >= 0 ? 90000000u : 0u); }
static void shot(const char *n) { ui.force = 1; frames(2); ppm(n); }
static void nk(uint32_t k) { kdown(k); frames(8); kup(k); frames(8); }
static void quiet(void) { while (ui.msg_t || ui.toast_t) frame(); frames(2); }
static void toggle(void) { press(B_HOME); press(B_SAVE); frames(200); release(B_HOME); release(B_SAVE); frames(3); }
int main(int argc, char **argv)
{
    static const int8_t REAL[4][11] = {{5, 11, 4, 10, 3, 9, 2, 8, -1, -1, -1}, {34, 35, 36, 37, 38, 40, 39, 13, 7, 6, 12},
        {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33}, {0, 1, 15, 14, 17, 16, 19, 18, 20, 21, 22}};
    uint32_t i, j, a, b, seen, first;
    outdir = argc > 1 ? argv[1] : "build/host";
    for (i = 0; i < 80u; i++) FM1_KEYMAP[i / 16u][i % 16u] = -1;
    for (i = 0; i < 44u; i++) FM1_KEYMAP[1u + i / 11u][i % 11u] = REAL[i / 11u][i % 11u];
    host_tracks_init(); tracks_default();
    band_y = 240; band_h = 0;
    panel = PANEL_DEFAULT; settings_init(); layers_init(); go_home(); frames(5);
    CK(easy_on); CK(!ble_on);
    shot("ez-1-home");
    /* knobs */
    turn(EN_K2, 1); a = snd(); turn(EN_K2, 1); CK(snd() != a); turn(EN_K2, -1); CK(snd() == a);
    turn(EN_K2, 1); first = snd(); seen = 0;
    for (i = 0; i < 1000u; i++) { turn(EN_K2, 1); seen++; if (snd() == first) break; }
    printf("sounds in the list: %u\n", seen); CK(seen > 40u && seen < 1000u);
    turn(EN_K1, 1); CK(song.sel == 1u); a = trk[1].p[P_LEVEL]; turn(EN_K3, -9); CK(trk[1].p[P_LEVEL] < (int)a);
    a = song.g[G_BPM]; turn(EN_K4, 3); CK(song.g[G_BPM] > (int)a);
    tap(B_OCTUP); CK(song.octave == 1); tap(B_OCTDN); CK(song.octave == 0);
    /* the buttons not used do nothing */
    for (i = 0; i < 14u; i++)
        if (i != B_PLAY && i != B_REC && i != B_OCTDN && i != B_OCTUP && i != B_SAVE && i != B_GLO) { press(i); frames(80); release(i); frames(3); }
    CK(easy_on && ui.scr == SCR_HOME && !lay.shown && !ez.bt);
    /* record on part 2, play, undo, clear */
    tap(B_REC); CK(rec_wait); shot("ez-2-rec");
    nk(7); nk(9); nk(11); shot("ez-3-take"); frames(20); tap(B_REC); frames(80);
    printf("steps %d playing %d\n", nsteps(1), song.playing); CK(nsteps(1) >= 3); CK(song.playing); quiet(); shot("ez-4-play");
    tap(B_PLAY); frames(20); CK(!song.playing);
    a = nsteps(1); press(B_REC); frames(60); CK(rh.ring); shot("ez-5-clear"); frames(200); release(B_REC); frames(5);
    CK(nsteps(1) == 0); tap(B_SAVE); frames(3); CK(nsteps(1) == (int)a); quiet();
    /* drums */
    turn(EN_K1, 1); turn(EN_K1, 1); CK(is_drum(TSEL)); a = snd(); turn(EN_K2, 1); CK(snd() != a);
    tap(B_PLAY); frames(10); tap(B_REC); frames(5); printf("rec %x lane %d %d\n", song.rec, fm1_in.notes, nsteps(3)); nk(0); frames(6); nk(4); frames(6); nk(0); printf("drum steps %d rec %x\n", nsteps(3), song.rec); CK(nsteps(3) >= 2); quiet(); shot("ez-6-drums"); tap(B_REC); tap(B_PLAY); frames(20);
    turn(EN_K1, -1); turn(EN_K1, -1); turn(EN_K1, -1); CK(song.sel == 0u);
#if FELUCCA_BLE
    /* Bluetooth: on with GLO, the list, connect */
    CK(!ble_on); tap(B_GLO); CK(ez.bt); CK(ble_on); frames(5); CK(blefk.want); quiet(); shot("ez-7-bt-empty");
    dev_hear(0x10, "RockJam"); dev_hear(0x20, "Piano BT 88"); ble_fake_rep(0, 0x30, 0, "Someones TV", 0x0405); ble_devices_poll(); frames(3);
    printf("rows %u\n", bt_rows(BT_MIDI)); CK(bt_rows(BT_MIDI) == 2u); quiet(); shot("ez-8-bt-list");
    turn(EN_K1, 1); CK(ez.cur == 1u); turn(EN_K3, 5); CK(ez.cur == 1u); turn(EN_K2, -1); CK(ez.cur == 0u); CK(song.sel == 0u);
    tap(B_SAVE); frames(5); CK(cenfk.connects == 1); CK(cenfk.p.addr[0] == 0x10); CK(!blefk.want); shot("ez-9-bt-connecting");
    cen_up(); frames(10);
    CK(ez_bt_state() == 3u); quiet(); shot("ez-10-bt-on");
    CK(bt_mode(BT_MIDI) == BT_AUTO); CK(bt_has_last(BT_MIDI));
    tap(B_GLO); CK(!ez.bt); CK(ble_on && ble_link); quiet(); shot("ez-11-home-bt");
    /* its notes: the part picked, whatever the channel; 10 the drums */
    for (i = 0; i < 16u; i++) { midi_note_on(i, 60, 100); frames(2); if (i == 9u) CK(midi_nheld == 0u); else CK(midi_nheld == 1u && midi_held[0].trk == 0u); midi_note_off(i, 60); frames(2); CK(midi_nheld == 0u); }
    midi_note_on(0, 64, 100); frames(2); turn(EN_K1, 1); midi_note_off(0, 64); frames(4); CK(!midi_nheld && !trk[0].nheld && !trk[1].nheld);
    /* recorded from it */
    for (i = 0; i < 1u; i++) { op_clear_track(1); tap(B_REC); CK(rec_wait); midi_note_on(0, 60, 90); frames(8); midi_note_off(0, 60); frames(8); midi_note_on(0, 67, 90); frames(8); midi_note_off(0, 67); frames(8); tap(B_REC); frames(60); CK(nsteps(1) >= 2); tap(B_PLAY); frames(20); }
    /* the link lost: looked for again by itself, not while it plays */
    a = cenfk.connects; cen_gone(BLE_CF_NONE); ble_devices_poll(); frames(10); printf("lost: state %u fail %u\n", ez_bt_state(), brc.phase); CK(ez_bt_state() == 1u);
    for (i = 0; i < 2000u && cenfk.connects == (int)a; i++) { fm1_ms += 16u; ble_devices_poll(); frame(); }
    CK(cenfk.connects == (int)a + 1);
    for (i = 0; i < 3000u && ez_bt_state() == 2u; i++) { fm1_ms += 16u; ble_devices_poll(); frame(); }      /* no answer: gives up, waits, tries */
    printf("state after no answer %u\n", ez_bt_state()); CK(ez_bt_state() == 1u);
    b = cenfk.connects; tap(B_PLAY); for (i = 0; i < 3000u; i++) { fm1_ms += 16u; if (!(i % 4u)) frame(); } CK(cenfk.connects == (int)b); tap(B_PLAY); frames(10);
    for (i = 0; i < 3000u && cenfk.connects == (int)b; i++) { fm1_ms += 16u; ble_devices_poll(); frame(); } CK(cenfk.connects == (int)b + 1);
    cen_up(); frames(10); CK(ez_bt_state() == 3u);
    /* let go by hand: stays let go; off: off */
    tap(B_GLO); quiet(); tap(B_SAVE); ble_link = 0; cenfk.central = 0; frames(5); CK(cenfk.cancels > 0); CK(ez_bt_state() == 1u); b = cenfk.connects; tap(B_GLO);
    for (i = 0; i < 3000u; i++) { fm1_ms += 16u; ble_devices_poll(); frame(); } CK(cenfk.connects == (int)b);
    tap(B_GLO); tap(B_REC); CK(!ble_on && !ez.bt); frames(5); CK(!blefk.want);
    tap(B_GLO); CK(ble_on); tap(B_HOME); CK(!ez.bt); tap(B_GLO); tap(B_REC);
    quiet();
#endif
    /* full Optimist and back */
    for (i = 0; i < 9u; i++) { press(B_HOME); press(B_SAVE); frames(150); release(B_HOME); release(B_SAVE); frames(1); fm1_ms++; CK(easy_on); }
    quiet();
    press(B_OCTDN); press(B_OCTUP); frames(400); release(B_OCTDN); release(B_OCTUP); CK(easy_on);
    tap(B_OCTDN); tap(B_OCTUP);
    toggle(); CK(!easy_on); quiet(); shot("ez-12-full"); tap(B_ENV); frames(5); toggle(); CK(easy_on); quiet(); shot("ez-13-back");
    /* any hands: nothing leaves EASY MODE, no value out of its range */
    srand(5);
    for (i = 0; i < 20000u; i++) {
        if (rand() % 4 == 0) encs[rand() % 7] += rand() % 7 - 3;
        if (rand() % 9 == 0) { b = 1u << (rand() % 14); fm1_in.buttons ^= b; if (fm1_in.buttons & b) edges_btn |= b; }
        if (rand() % 5 == 0) fm1_in.notes ^= 1u << (rand() % 27);
        if (rand() % 50 == 0) midi_note_on(rand() % 16, rand() % 128, 1 + rand() % 127);
        if (rand() % 50 == 0) midi_note_off(rand() % 16, rand() % 128);
#if FELUCCA_BLE
        if (rand() % 90 == 0) dev_hear(rand() % 9, "KEYS"), ble_devices_poll();
        if (rand() % 400 == 0 && cenfk.st == BLE_CS_CONNECTING) cen_up();
        if (rand() % 900 == 0 && ble_link) cen_gone(BLE_CF_NONE);
        ble_devices_poll();
#endif
        frame();
        for (j = 0; j < NTRK; j++) for (a = 0; a < P_COUNT; a++)
            if (TP[a].max > TP[a].min && a != P_E0 && (trk[j].p[a] < TP[a].min || trk[j].p[a] > TP[a].max) && !(a >= P_E0 && a <= P_E0 + 7)) { static int once; if (!once++) printf("range t%u p%u %d (%d..%d)\n", j, a, trk[j].p[a], TP[a].min, TP[a].max), fails++; }
    }
    CK(ui.scr == SCR_HOME || !easy_on);
    printf("EASY BT FAILS %d\n", fails);
    return fails != 0;
}
