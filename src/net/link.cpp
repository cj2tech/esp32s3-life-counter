// Linking boards: host / join logic. See link.h for the idea.
#include "link.h"
#include "wlan.h"
#include "../game/session.h"
#include "../game/storage.h"
#include <string.h>
#include <stddef.h>
#include <strings.h>
#include <stdio.h>

using namespace game;

// ---------------------------------------------------------------- packets

static constexpr uint16_t MAGIC   = 0x4B4C;   // "LK"
static constexpr uint8_t  VERSION = 2;   // 2: channel in every packet
enum : uint8_t { P_BEACON = 1, P_HELLO = 2, P_CMD = 3, P_COPY = 4, P_BYE = 5, P_PROBE = 6, P_MOVE = 7, P_PICK = 8, P_END = 9 };

#pragma pack(push, 1)
struct Hdr {
    uint16_t magic;
    uint8_t  version;
    uint8_t  type;
    uint8_t  code;      // table code
    uint8_t  channel;   // the sender's channel (neighboring channels can be heard too)
    uint32_t from;      // sender's board id
};
struct Move { Hdr h; uint8_t to; };   // host: the table goes to this channel now
struct Pick {           // host, while "who goes first" runs (older firmware ignores it)
    Hdr      h;
    uint32_t id;
    uint16_t at;        // ms since it began
    uint8_t  players, target, steps, by;
};
struct Beacon {         // host, once a second
    Hdr      h;
    uint32_t game_id;
    uint8_t  format, num_players;
    int16_t  start_life;
    uint8_t  seats_taken, boards;
    char     host_name[NAME_LEN];
    char     names[MAX_PLAYERS][NAME_LEN];
    uint8_t  colors[MAX_PLAYERS];
    int16_t  life[MAX_PLAYERS];
};
static_assert(sizeof(Beacon) <= 250, "beacon too big");
struct Hello {          // joined board, a few times a second until seated, then once a second
    Hdr     h;
    uint8_t want;       // LINK_W_*
    uint8_t mask;       // LINK_W_MANUAL: players picked on it
    char    name[NAME_LEN];   // board name ("" = default)
    uint8_t wifi_on;    // connected to Wi-Fi
    uint8_t wifi_want;  // channel its Wi-Fi network needs (0 = none, or it has it)
};
enum : uint8_t { C_CHANGE = 0, C_UNDO, C_NEW_GAME, C_RESTART, C_RULE, C_TURNS, C_PICK };
struct Cmd {            // joined board -> host
    Hdr      h;
    uint16_t seq;       // per board, from 1
    uint32_t game_id;   // the game it was made in (C_CHANGE / C_UNDO)
    uint8_t  kind;
    Change   c;         // C_CHANGE
    uint8_t  a, b;      // C_NEW_GAME: format, players. C_RULE: on. C_TURNS: Settings::turns
    int16_t  life;      // C_NEW_GAME: starting life
};
// Who sits where, inside every copy of the game.
struct Seat {
    uint32_t id;        // board id, 0 = free slot
    uint8_t  want;      // LINK_W_* the board asked for
    uint8_t  asked;     // LINK_W_MANUAL: the players it asked for
    uint8_t  mask;      // players the host gave it (0 = whole table)
    uint16_t acked;
    char     name[NAME_LEN];   // the board's name     // newest Cmd seq the host has applied from this board
};
struct Roster {
    Seat    slot[LINK_MAX_BOARDS];   // slot 0 = the host
    uint8_t turns;      // host's Settings::turns (shared by the table)
    uint8_t started;    // the host tapped Start game
};
struct CopyHdr {        // the whole game, in chunks
    Hdr      h;
    uint16_t copy_id;   // changes when the game does
    uint8_t  part, parts;
};
#pragma pack(pop)

static constexpr int PKT_MAX = 250;
static constexpr int CHUNK = PKT_MAX - (int)sizeof(CopyHdr);
static constexpr int COPY_SIZE = (int)(sizeof(Roster) + sizeof(State) + sizeof(History) + HISTORY_LEN);
static constexpr int COPY_PARTS = (COPY_SIZE + CHUNK - 1) / CHUNK;
static_assert(COPY_PARTS <= 16, "copy too big");

static constexpr uint32_t BEACON_MS = 1000, IDLE_COPY_MS = 1000, MIN_COPY_MS = 60, AGAIN_MS = 200;
static constexpr uint32_t HELLO_MS = 1000, JOIN_HELLO_MS = 250, RESEND_MS = 150;
static constexpr uint32_t HOST_LOST_MS = 3500, BOARD_GONE_MS = 10000, FOUND_GONE_MS = 6000;
static constexpr uint32_t PICK_MS = 100;    // host: repeats, for boards that missed one
static constexpr int      PENDING_MAX = 48;

// ---------------------------------------------------------------- state

static LinkStatus s_status = LinkStatus::Off;
static bool     s_radio = false;
static uint8_t  s_code = 0;
static uint32_t s_id = 0;
static uint8_t  s_events = 0;

// host
static Roster   s_roster;                 // also kept up to date on joined boards
static uint32_t s_seen[LINK_MAX_BOARDS];  // last packet from each slot
static bool     s_dirty = false;
static uint32_t s_last_copy = 0, s_last_beacon = 0;
static uint16_t s_copy_id = 0;
static uint32_t s_copy_sum = 0;           // checksum of the newest copy
static uint8_t  s_again = 0;              // copies still to repeat soon: a change that got lost on the air would wait a second

// who goes first
static LinkPick s_pick;
static uint8_t  s_pick_asker = 0;
static uint32_t s_pick_len = 0, s_last_pick = 0;   // host: how long to repeat it (0 = not running)

// joined board
static uint32_t s_host_id = 0, s_host_seen = 0, s_last_hello = 0, s_last_resend = 0;
static uint8_t  s_want = LINK_W_AUTO, s_want_mask = 0;   // this board (host or joined)
static uint8_t  s_have_mask = 0xFF;      // share last put on screen (0xFF = none yet)
static uint8_t  s_slot = 0;               // our slot in the roster (= history mark)
static uint16_t s_seq = 0;
static Cmd      s_pending[PENDING_MAX];
static int      s_pending_n = 0;
static uint16_t s_acked = 0;              // newest of our changes the host has confirmed
static bool     s_fresh = true;           // just joined: count on from what the host has
static uint8_t  s_buf[COPY_SIZE];         // copy being put together
static uint16_t s_buf_id = 0;
static uint16_t s_buf_have = 0;           // bit per part received
static bool     s_waiting = true;         // joined, but the host hasn't seated us yet

// channel
static constexpr int      CHANNELS = 13;
static constexpr uint32_t HOP_MS = 120, PROBE_MS = 500, MOVE_GAP_MS = 10000;
static constexpr uint32_t SEEK_MS = 30000, SEEK_REST_MS = 60000;
static uint8_t  s_ch = 1;                 // the channel this board should be on
static bool     s_hopping = false;        // trying every channel
static uint32_t s_hop_at = 0, s_search_start = 0, s_last_move = 0;
static bool     s_search_wifi = false;    // Wi-Fi was connected when the search began
static bool     s_survey = false;         // host: listening for the least busy channel
static bool     s_survey_want = false;
static bool     s_wifi_was_on = false;    // host: Wi-Fi switch at the last tick
static uint8_t  s_wifi_on[LINK_MAX_BOARDS], s_wifi_want[LINK_MAX_BOARDS];   // host: from each board's Hello

// searching
static LinkGame s_found[8];
static int      s_found_n = 0;

static uint32_t now() { return storage_millis(); }

static void hdr(Hdr &h, uint8_t type)
{
    h.magic = MAGIC;
    h.version = VERSION;
    h.type = type;
    h.code = s_code;
    h.channel = s_ch;
    h.from = s_id;
}

static bool radio_on()
{
    if (session_settings().link_off) return false;   // Sync switched off
    if (!s_radio) {
        s_radio = link_hw_begin();
        s_ch = wlan_status() == WlanStatus::Connected ? (uint8_t)link_hw_channel() : 1;
        s_hopping = false;
    }
    if (!s_id) s_id = link_hw_id();
    return s_radio;
}

static void radio_off()
{
    if (s_radio) link_hw_end();
    s_radio = false;
}

static void set_status(LinkStatus st)
{
    if (st != s_status) { s_status = st; s_events |= LINK_EV_STATUS; }
}

static void save_role(uint8_t role)
{
    Settings &st = session_settings();
    st.link_role = role;
    st.link_code = s_code;
    st.link_want = s_want;
    st.link_mask = s_want_mask;
    session_settings_dirty();
    session_save_now();
}

// ---------------------------------------------------------------- channel

// Keeps the radio on the table's channel. While Wi-Fi uses it, the router
// decides, and a host takes the table along (routers sometimes change channel).
static void tune()
{
    int at = link_hw_channel();
    if (wlan_radio_busy()) {
        if (s_status == LinkStatus::Hosting && wlan_status() == WlanStatus::Connected && at > 0) s_ch = (uint8_t)at;
        return;
    }
    if (at != s_ch) link_hw_set_channel(s_ch);
}

static void send_probe()   // hosts answer with a beacon at once
{
    Hdr h;
    hdr(h, P_PROBE);
    link_hw_send(&h, sizeof h);
}

static void hop()
{
    if (wlan_radio_busy() || (int32_t)(now() - s_hop_at) < 0) return;
    for (int i = 0; i < CHANNELS; i++) {   // some channels are not allowed in some countries
        s_ch = (uint8_t)(s_ch % CHANNELS + 1);
        if (link_hw_set_channel(s_ch)) break;
    }
    send_probe();
    s_hop_at = now() + HOP_MS;
}

// Least busy of 1, 6 and 11 (the ones that don't overlap): every network heard
// counts by its strength and by how much it overlaps.
static int best_channel(int found)
{
    static const uint8_t PICK[3] = {1, 6, 11};
    int score[3] = {0, 0, 0}, best = 0;
    WlanNet n;
    for (int i = 0; i < found; i++) {
        if (!wlan_hw_scan_get(i, &n)) continue;
        int power = n.rssi + 95;
        if (power <= 0) continue;
        for (int k = 0; k < 3; k++) {
            int d = n.channel > PICK[k] ? n.channel - PICK[k] : PICK[k] - n.channel;
            if (d < 5) score[k] += power * (5 - d);
        }
    }
    for (int k = 1; k < 3; k++) if (score[k] < score[best]) best = k;
    return PICK[best];
}

static void end_survey()
{
    if (s_survey) wlan_hw_scan_free();
    s_survey = s_survey_want = false;
}

// Host: true while the radio is away listening (1 to 2 seconds).
static bool survey_tick()
{
    if (s_survey_want && !s_survey) {
        if (wlan_status() == WlanStatus::Connected || wlan_status() == WlanStatus::Connecting) { s_survey_want = false; return false; }   // Wi-Fi decides
        if (wlan_radio_busy()) return false;
        s_survey_want = false;
        for (int i = 1; i < LINK_MAX_BOARDS; i++) if (s_roster.slot[i].id && s_wifi_on[i]) return false;   // a board's router decides
        s_survey = wlan_hw_scan_start(0);
        if (!s_survey) return false;
    }
    if (!s_survey) return false;
    int n = wlan_hw_scan_poll();
    if (n == -1) return true;
    int ch = n >= 0 ? best_channel(n) : s_ch;
    end_survey();
    link_hw_set_channel(s_ch);       // boards that joined already are still here
    link_table_move(ch);
    link_hw_set_channel(s_ch);
    return false;
}

int link_wifi_rule()
{
    if (s_radio && s_survey) return LINK_CH_NONE;
    if (!s_radio || s_status == LinkStatus::Off || s_status == LinkStatus::Hosting) return 0;
    if (s_hopping) return LINK_CH_NONE;
    if (s_status == LinkStatus::Linked) return s_ch;
    if (s_status == LinkStatus::Searching) return s_search_wifi ? 0 : LINK_CH_NONE;
    return now() - s_host_seen > SEEK_MS ? 0 : s_ch;   // host gone for long: Wi-Fi may go its own way
}

void link_table_move(int channel)
{
    if (s_status != LinkStatus::Hosting || channel < 1 || channel > CHANNELS || channel == s_ch) return;
    Move m;
    hdr(m.h, P_MOVE);
    m.to = (uint8_t)channel;
    for (int i = 0; i < 4; i++) link_hw_send(&m, sizeof m);   // a board that misses it searches for us
    link_hw_flush();
    s_ch = (uint8_t)channel;
    s_last_move = now();
    s_dirty = true;
}

// Host without Wi-Fi: go to the channel a joined board's Wi-Fi needs, unless
// another board is already connected on this one.
static void move_for_boards()
{
    if (wlan_radio_busy() || (s_last_move && now() - s_last_move < MOVE_GAP_MS)) return;
    int want = 0;
    for (int i = 1; i < LINK_MAX_BOARDS; i++) {
        if (!s_roster.slot[i].id) continue;
        if (s_wifi_on[i]) return;
        if (!want && s_wifi_want[i] != s_ch) want = s_wifi_want[i];
    }
    if (want) link_table_move(want);
}

// ---------------------------------------------------------------- host

static int popcount8(uint8_t m) { return __builtin_popcount(m); }

// Players a board shows now, as a mask (0 = whole table).
static uint8_t shown_mask()
{
    const Settings &st = session_settings();
    int n = session_game().num_players();
    if (st.view == (uint8_t)ViewMode::Table) return 0;
    uint8_t list[MAX_PLAYERS];
    int k = session_view_players(list);
    if (k >= n) return 0;
    uint8_t m = 0;
    for (int i = 0; i < k; i++) m |= (uint8_t)(1 << list[i]);
    return m;
}

// Puts this board's share of the players on screen: 1 Single, 2 Duo, 3 Trio,
// 4 Quad, none or everyone: the whole table.
static void show_share(uint8_t mask)
{
    Settings &st = session_settings();
    int n = session_game().num_players();
    mask &= (uint8_t)((1 << n) - 1);
    int k = popcount8(mask);
    if (k >= n) { mask = 0; k = 0; }   // everyone = the whole table
    if (mask == s_have_mask) return;
    s_have_mask = mask;
    uint8_t list[MAX_PLAYERS];
    int cnt = 0, start = 0;
    for (int i = 0; i < n; i++)
        if ((mask & (1 << i)) && !(mask & (1 << ((i + n - 1) % n)))) { start = i; break; }
    for (int j = 0; j < n; j++) {
        int i = (start + j) % n;
        if (mask & (1 << i)) list[cnt++] = (uint8_t)i;
    }
    if (k == 0 || k >= n || k > 4) st.view = (uint8_t)ViewMode::Table;   // more than a Quad: the table view
    else {
        st.local_player = list[0];
        st.group = mask;
        if (k == 1) st.view = (uint8_t)ViewMode::Single;
        else if (k == 2) { st.view = (uint8_t)ViewMode::Double; st.opponent = list[1]; }
        else st.view = (uint8_t)(k == 3 ? ViewMode::Trio : ViewMode::Quad);
    }
    session_settings_dirty();
    s_events |= LINK_EV_REBUILD;
}

// Host: hand out the players. Boards that picked their own keep them (the
// first to ask wins); the rest are shared out in seat order between the
// boards on automatic, as evenly as possible with the smaller shares first
// (5 players on 2 boards: 2 + 3). More boards than players: one each.
static bool s_lobby_open = false;   // host: seating screen open (waiting boards count in the split)

// The share of each board in a game with n players (0 = whole table).
static void shares(int n, uint8_t *mask)
{
    uint8_t all = (uint8_t)((1 << n) - 1), taken = 0;
    int autos[LINK_MAX_BOARDS], k = 0;
    for (int i = 0; i < LINK_MAX_BOARDS; i++) {
        const Seat &st = s_roster.slot[i];
        mask[i] = 0;
        if (!st.id) continue;
        if (st.want == LINK_W_MANUAL) { mask[i] = st.asked & all & (uint8_t)~taken; taken |= mask[i]; }
        else if (st.want == LINK_W_AUTO) autos[k++] = i;
    }
    uint8_t free_players[MAX_PLAYERS];
    int f = 0;
    for (int i = 0; i < n; i++) if (!(taken & (1 << i))) free_players[f++] = (uint8_t)i;
    int at = 0;
    for (int j = 0; j < k; j++) {
        int size = f < k ? (j < f ? 1 : 0) : f / k + (j >= k - f % k ? 1 : 0);
        uint8_t m = 0;
        for (int c = 0; c < size && at < f; c++) m |= (uint8_t)(1 << free_players[at++]);
        if (k == 1 && !taken) m = 0;   // alone on automatic: the whole table
        mask[autos[j]] = m;
    }
}

static void split_players()
{
    uint8_t m[LINK_MAX_BOARDS];
    shares(session_game().num_players(), m);
    for (int i = 0; i < LINK_MAX_BOARDS; i++) {
        Seat &st = s_roster.slot[i];
        if (st.id && st.mask != m[i]) { st.mask = m[i]; s_dirty = true; }
    }
}

// Players this board will show in a game with n players, in seat order. 0: not
// linked to another board, so the view decides.
int link_view_players(int n, uint8_t *out)
{
    if (!link_is_client() && (s_status != LinkStatus::Hosting || link_boards() < 2)) return 0;
    uint8_t all[LINK_MAX_BOARDS];
    shares(n, all);
    const uint8_t m = all[link_is_client() ? s_slot : 0];
    const int k = popcount8(m);
    int start = 0, cnt = 0;
    if (k == 0 || k >= n || k > 4) {   // the whole table
        for (int i = 0; i < n; i++) out[i] = (uint8_t)i;
        return n;
    }
    for (int i = 0; i < n; i++)
        if ((m & (1 << i)) && !(m & (1 << ((i + n - 1) % n)))) { start = i; break; }
    for (int j = 0; j < n; j++) if (m & (1 << (start + j) % n)) out[cnt++] = (uint8_t)((start + j) % n);
    return cnt;
}

static void copy_name(char *dst, const char *src)
{
    strncpy(dst, src, NAME_LEN - 1);
    dst[NAME_LEN - 1] = 0;
}

// A board's name counts unless it is empty or the default "Player".
static bool real_name(const char *n)
{
    while (*n == ' ') n++;
    return *n && strcasecmp(n, "Player") != 0;
}

// Host: players take the name of the board they are on. Others are
// "Player N"; a name on more than one player gets numbers: "Mike 1", "Mike 2".
static void apply_names()
{
    Game &g = session_game();
    int n = g.num_players();
    const char *base[MAX_PLAYERS];
    for (int p = 0; p < n; p++) {
        base[p] = nullptr;
        // A board's name goes to its first player only; its other players keep "Player N".
        for (int i = 0; i < LINK_MAX_BOARDS; i++) {
            uint8_t m = s_roster.slot[i].mask;
            if (s_roster.slot[i].id && m && (m & -m) == (1 << p) && real_name(s_roster.slot[i].name))
                base[p] = s_roster.slot[i].name;
        }
    }
    bool changed = false;
    for (int p = 0; p < n; p++) {
        char nm[NAME_LEN];
        if (!base[p]) snprintf(nm, sizeof nm, "Player %d", p + 1);
        else {
            int same = 0, idx = 0;
            for (int q = 0; q < n; q++)
                if (base[q] && !strcasecmp(base[q], base[p])) { same++; if (q < p) idx++; }
            if (same == 1) copy_name(nm, base[p]);
            else {   // keep room for the number
                char b[NAME_LEN];
                copy_name(b, base[p]);
                b[NAME_LEN - 3] = 0;
                snprintf(nm, sizeof nm, "%s %d", b, idx + 1);
            }
        }
        if (strcmp(nm, g.player(p).name)) { g.set_name(p, nm); changed = true; }
    }
    if (changed) { s_dirty = true; s_events |= LINK_EV_STATE; session_settings_dirty(); }
}

static void roster_host_self()
{
    s_roster.slot[0].id = s_id;
    copy_name(s_roster.slot[0].name, session_settings().board_name);
    s_roster.slot[0].want = s_want;        // the host picks its own players, like everyone
    s_roster.slot[0].asked = s_want_mask;
    s_roster.slot[0].acked = 0;
    s_roster.turns = session_settings().turns;
}

// Players boards picked for themselves (the seat picker grays these out).
static uint8_t seats_taken()
{
    uint8_t m = 0;
    for (int i = 0; i < LINK_MAX_BOARDS; i++)
        if (s_roster.slot[i].id && s_roster.slot[i].want == LINK_W_MANUAL) m |= s_roster.slot[i].mask;
    return m;
}

static void send_beacon()
{
    const Game &g = session_game();
    Beacon b{};
    hdr(b.h, P_BEACON);
    b.game_id = g.state().game_id;
    b.format = g.state().format;
    b.num_players = (uint8_t)g.num_players();
    b.start_life = g.state().start_life;
    b.seats_taken = seats_taken();
    b.boards = (uint8_t)link_boards();
    if (real_name(session_settings().board_name)) copy_name(b.host_name, session_settings().board_name);
    else snprintf(b.host_name, NAME_LEN, "Board 1");
    for (int i = 0; i < g.num_players(); i++) {
        memcpy(b.names[i], g.player(i).name, NAME_LEN);
        b.names[i][NAME_LEN - 1] = 0;
        b.colors[i] = g.player(i).color;
        b.life[i] = g.player(i).life;
    }
    link_hw_send(&b, sizeof(b));
    s_last_beacon = now();
}

static void send_copy()
{
    Game &g = session_game();
    roster_host_self();
    split_players();
    static uint8_t blob[COPY_SIZE];   // static: keeps the LVGL task stack small
    int o = 0;
    memcpy(blob + o, &s_roster, sizeof(Roster)); o += sizeof(Roster);
    memcpy(blob + o, &g.raw_state(), sizeof(State)); o += sizeof(State);
    memcpy(blob + o, &g.raw_history(), sizeof(History)); o += sizeof(History);
    memcpy(blob + o, g.raw_origins(), HISTORY_LEN);
    // The same game keeps its number, so a board can fill in parts it missed from a repeat.
    uint32_t sum = 2166136261u;
    for (int i = 0; i < COPY_SIZE; i++) sum = (sum ^ blob[i]) * 16777619u;
    if (sum != s_copy_sum) { s_copy_sum = sum; s_copy_id++; }
    uint8_t pkt[PKT_MAX];
    for (int part = 0; part < COPY_PARTS; part++) {
        CopyHdr *ch = (CopyHdr *)pkt;
        hdr(ch->h, P_COPY);
        ch->copy_id = s_copy_id;
        ch->part = (uint8_t)part;
        ch->parts = (uint8_t)COPY_PARTS;
        int len = COPY_SIZE - part * CHUNK;
        if (len > CHUNK) len = CHUNK;
        memcpy(pkt + sizeof(CopyHdr), blob + part * CHUNK, len);
        link_hw_send(pkt, (int)sizeof(CopyHdr) + len);
    }
    s_last_copy = now();
    if (s_dirty) s_again = 2;
    else if (s_again) s_again--;
    s_dirty = false;
}

static int slot_of(uint32_t id)
{
    for (int i = 1; i < LINK_MAX_BOARDS; i++) if (s_roster.slot[i].id == id) return i;
    return -1;
}

static void host_hello(const Hello &p)
{
    int sl = slot_of(p.h.from);
    if (sl < 0) {
        for (int i = 1; i < LINK_MAX_BOARDS; i++)
            if (!s_roster.slot[i].id) { sl = i; break; }
        if (sl < 0) return;   // table full
        memset(&s_roster.slot[sl], 0, sizeof(Seat));
        s_roster.slot[sl].id = p.h.from;
        s_dirty = true;
        s_events |= LINK_EV_STATUS;
    }
    Seat &st = s_roster.slot[sl];
    char nm[NAME_LEN];
    copy_name(nm, p.name);
    if (strcmp(nm, st.name)) { memcpy(st.name, nm, NAME_LEN); s_dirty = true; s_events |= LINK_EV_STATUS; }
    if (st.want != p.want || st.asked != p.mask) {
        st.want = p.want;
        st.asked = p.mask;
        s_dirty = true;
        s_events |= LINK_EV_STATUS;
    }
    s_wifi_on[sl] = p.wifi_on;
    s_wifi_want[sl] = p.wifi_want;
    s_seen[sl] = now();
}

static void host_cmd(const Cmd &p)
{
    int sl = slot_of(p.h.from);
    if (sl < 0) return;
    s_seen[sl] = now();
    Seat &st = s_roster.slot[sl];
    if (p.seq != (uint16_t)(st.acked + 1)) {   // repeat of one we have, or one went missing: wait for the resend
        if (p.seq == st.acked) s_dirty = true;  // let it see the ack again
        return;
    }
    st.acked = p.seq;
    s_dirty = true;
    Game &g = session_game();
    bool same_game = p.game_id == g.state().game_id;
    uint8_t before_players = (uint8_t)g.num_players(), before_fmt = g.state().format;
    uint32_t before_id = g.state().game_id;
    switch (p.kind) {
    case C_CHANGE:   if (same_game) session_apply_from(p.c, (uint8_t)sl); break;
    case C_UNDO:     if (same_game) session_undo_from((uint8_t)sl); break;
    case C_NEW_GAME: if (s_roster.started) session_new_game((Format)p.a, p.b, p.life); break;   // in the lobby the host decides
    case C_RESTART:  if (s_roster.started) session_restart(); break;
    case C_RULE:     session_set_cmd_dmg_hits_life(p.a); break;
    case C_TURNS:    session_settings().turns = p.a; session_settings_changed(); break;
    case C_PICK:     if (!s_roster.started) break; s_pick_asker = (uint8_t)sl; s_events |= LINK_EV_PICK; break;
    }
    bool rebuild = g.num_players() != before_players || g.state().format != before_fmt || g.state().game_id != before_id;
    s_events |= rebuild ? (LINK_EV_REBUILD | LINK_EV_STATE) : LINK_EV_STATE;
    if (p.kind == C_TURNS) s_events |= LINK_EV_REBUILD;
}

static void send_pick()
{
    Pick p{};
    hdr(p.h, P_PICK);
    p.id = s_pick.id;
    p.at = (uint16_t)(now() - s_pick.start_ms);
    p.players = s_pick.players;
    p.target = s_pick.target;
    p.steps = s_pick.steps;
    p.by = s_pick.by;
    link_hw_send(&p, sizeof p);
    s_last_pick = now();
}

static void host_tick()
{
    uint32_t t = now();
    if (s_pick_len && t - s_pick.start_ms >= s_pick_len) s_pick_len = 0;
    for (int i = 1; i < LINK_MAX_BOARDS; i++)
        if (s_roster.slot[i].id && t - s_seen[i] > BOARD_GONE_MS) {   // switched off or walked away
            s_roster.slot[i].id = 0;
            s_dirty = true;
            s_events |= LINK_EV_STATUS;
        }
    if (s_roster.turns != session_settings().turns) s_dirty = true;
    if (s_wifi_was_on && !wlan_enabled()) s_survey_want = true;   // Wi-Fi switched off: free to pick again
    s_wifi_was_on = wlan_enabled();
    if (survey_tick()) return;
    move_for_boards();
    tune();
    roster_host_self();
    split_players();
    apply_names();
    show_share(s_roster.slot[0].mask);
    if (t - s_last_beacon >= BEACON_MS) send_beacon();
    if (s_pick_len && t - s_last_pick >= PICK_MS) send_pick();
    if ((s_dirty && t - s_last_copy >= MIN_COPY_MS) || (s_again && t - s_last_copy >= AGAIN_MS) || t - s_last_copy >= IDLE_COPY_MS) send_copy();
}

// ---------------------------------------------------------------- joined board

static void send_hello()
{
    Hello p{};
    hdr(p.h, P_HELLO);
    p.want = s_want;
    p.mask = s_want_mask;
    copy_name(p.name, session_settings().board_name);
    p.wifi_on = wlan_status() == WlanStatus::Connected;
    p.wifi_want = (uint8_t)wlan_want_channel();
    link_hw_send(&p, sizeof(p));
    s_last_hello = now();
}

static void queue(Cmd &c)
{
    hdr(c.h, P_CMD);
    if (s_pending_n == PENDING_MAX) return;   // host gone for long; a gap in the numbers would block all later ones
    c.seq = ++s_seq;
    c.game_id = session_game().state().game_id;
    s_pending[s_pending_n++] = c;
    if (s_status == LinkStatus::Linked) link_hw_send(&c, sizeof(c));
}

static void resend()
{
    // In order, so the host can take them one after another.
    int n = s_pending_n < 8 ? s_pending_n : 8;
    for (int i = 0; i < n; i++) link_hw_send(&s_pending[i], sizeof(Cmd));
    s_last_resend = now();
}

static void client_copy_done()
{
    static Roster r;   // static: keeps the LVGL task stack small
    static State st;
    static History h;
    static uint8_t origins[HISTORY_LEN];
    int o = 0;
    memcpy(&r, s_buf + o, sizeof(Roster)); o += sizeof(Roster);
    memcpy(&st, s_buf + o, sizeof(State)); o += sizeof(State);
    memcpy(&h, s_buf + o, sizeof(History)); o += sizeof(History);
    memcpy(origins, s_buf + o, HISTORY_LEN);
    if (st.magic != Game::MAGIC || st.version != Game::VERSION || st.num_players < 1 || st.num_players > MAX_PLAYERS) return;

    int sl = -1;
    for (int i = 1; i < LINK_MAX_BOARDS; i++) if (r.slot[i].id == s_id) sl = i;
    if (memcmp(&r, &s_roster, sizeof(Roster))) s_events |= LINK_EV_STATUS;   // boards came, went or got other players
    s_roster = r;
    if (sl < 0) {   // not seated (yet, or the host forgot us): keep asking
        if (s_status == LinkStatus::Linked) set_status(LinkStatus::Joining);
        return;
    }

    Game &g = session_game();
    Settings &set = session_settings();
    bool first = s_status != LinkStatus::Linked;
    if (st.num_players != g.num_players()) s_have_mask = 0xFF;   // shares change with the player count
    bool rebuild = first || st.num_players != g.num_players() || st.format != g.state().format ||
                   st.game_id != g.state().game_id || r.turns != set.turns;
    s_slot = (uint8_t)sl;

    // Drop what the host has applied. The host only takes the next number, so
    // when it counts from somewhere else (we joined again, it restarted, or it
    // gave our seat away meanwhile) ours start over behind its count.
    uint16_t acked = r.slot[sl].acked;
    if (s_fresh || (int16_t)(acked - s_acked) < 0 || (int16_t)(s_seq - acked) < 0) {
        s_seq = acked;
        for (int i = 0; i < s_pending_n; i++) s_pending[i].seq = ++s_seq;
        s_fresh = false;
    }
    s_acked = acked;
    int keep = 0;
    for (int i = 0; i < s_pending_n; i++)
        if ((int16_t)(s_pending[i].seq - acked) > 0) s_pending[keep++] = s_pending[i];
    s_pending_n = keep;

    // Same as what we show (the usual case when idle): leave it alone, so
    // nothing gets redrawn or saved for no reason.
    bool same = !s_pending_n && !memcmp(&st, &g.raw_state(), sizeof(State)) &&
                !memcmp(&h, &g.raw_history(), sizeof(History)) && !memcmp(origins, g.raw_origins(), HISTORY_LEN);
    if (!same) {
        session_load_copy(st, h, origins);
        for (int i = 0; i < s_pending_n; i++) {   // our changes still on the way
            const Cmd &c = s_pending[i];
            if (c.game_id != st.game_id) continue;   // made in the game before: the host skips it too
            if (c.kind == C_CHANGE) session_apply_from(c.c, s_slot);
            else if (c.kind == C_UNDO) session_undo_from(s_slot);
        }
    }

    // Our share of the players. Picked players another board had first are gone.
    uint8_t mine = r.slot[sl].mask;
    const bool current = r.slot[sl].want == s_want && (s_want != LINK_W_MANUAL || r.slot[sl].asked == s_want_mask);
    if (current && s_want == LINK_W_MANUAL) {
        const uint8_t here = s_want_mask & (uint8_t)((1 << st.num_players) - 1);
        if (!here) {   // a smaller game without any of them: back to sharing the players out
            s_want = LINK_W_AUTO;
            s_want_mask = 0;
            save_role(LINK_ROLE_CLIENT);
            send_hello();
        } else if (mine != here) {
            s_events |= LINK_EV_SEAT_LOST;
            s_want_mask = mine;
            if (!mine) s_want = LINK_W_CENTER;
            save_role(LINK_ROLE_CLIENT);
        }
    }
    if (r.started && current) show_share(mine);   // the game is on: show our players
    bool waiting = !r.started;   // the host hasn't started the game yet
    if (waiting != s_waiting) { s_waiting = waiting; s_events |= LINK_EV_STATUS; }
    if (first || set.turns != r.turns) {
        set.turns = r.turns;
        session_settings_dirty();
        session_save_now();
    }
    if (!same || rebuild) s_events |= rebuild ? (LINK_EV_REBUILD | LINK_EV_STATE) : LINK_EV_STATE;
    set_status(LinkStatus::Linked);
}

static void client_copy_part(const uint8_t *pkt, int len)
{
    const CopyHdr *ch = (const CopyHdr *)pkt;
    if (ch->parts != COPY_PARTS || ch->part >= COPY_PARTS) return;   // other firmware version
    if (ch->copy_id != s_buf_id) { s_buf_id = ch->copy_id; s_buf_have = 0; }
    int n = len - (int)sizeof(CopyHdr);
    int at = ch->part * CHUNK;
    if (n <= 0 || at + n > COPY_SIZE) return;
    memcpy(s_buf + at, pkt + sizeof(CopyHdr), n);
    s_buf_have |= (uint16_t)(1 << ch->part);
    if (s_buf_have == (uint16_t)((1 << COPY_PARTS) - 1)) {
        s_buf_have = 0;
        client_copy_done();
    }
}

static void client_pick(const Pick &p)
{
    if (p.id == s_pick.id || p.players < 2 || p.players > MAX_PLAYERS || p.target >= p.players || !p.steps) return;
    s_pick.id = p.id;
    s_pick.start_ms = now() - p.at;
    s_pick.players = p.players;
    s_pick.target = p.target;
    s_pick.steps = p.steps;
    s_pick.by = p.by;
    s_events |= LINK_EV_PICK;
}

static void client_tick()
{
    uint32_t t = now();
    if (s_status == LinkStatus::Linked && t - s_host_seen > HOST_LOST_MS) set_status(LinkStatus::Lost);
    // Host quiet: it may be on another channel now. Try them all for a while,
    // then rest (Wi-Fi can come back meanwhile) and try again without Wi-Fi.
    uint32_t quiet = t - s_host_seen;
    bool wifi = wlan_status() == WlanStatus::Connected;
    uint32_t from = s_status == LinkStatus::Joining ? 1500 : wifi ? 8000 : HOST_LOST_MS;
    s_hopping = s_status != LinkStatus::Linked && quiet > from && !(wifi && quiet > from + SEEK_MS) &&
                (quiet - from) % (SEEK_MS + SEEK_REST_MS) < SEEK_MS;
    if (s_hopping) { hop(); return; }
    tune();
    uint32_t every = s_status == LinkStatus::Linked ? HELLO_MS : JOIN_HELLO_MS;
    if (t - s_last_hello >= every) send_hello();
    if (s_pending_n && s_status == LinkStatus::Linked && t - s_last_resend >= RESEND_MS) resend();
}

// ---------------------------------------------------------------- searching

static void found_beacon(const Beacon &b)
{
    int i = 0;
    while (i < s_found_n && s_found[i].code != b.h.code) i++;
    if (i == s_found_n) {
        if (s_found_n == 8) return;
        s_found_n++;
        s_events |= LINK_EV_FOUND;
    }
    LinkGame &f = s_found[i];
    LinkGame old = f;
    f.code = b.h.code;
    f.channel = b.h.channel;
    f.format = b.format;
    f.num_players = b.num_players;
    f.start_life = b.start_life;
    f.seats_taken = b.seats_taken;
    f.boards = b.boards;
    memcpy(f.host_name, b.host_name, NAME_LEN);
    f.host_name[NAME_LEN - 1] = 0;
    memcpy(f.names, b.names, sizeof(f.names));
    for (int k = 0; k < MAX_PLAYERS; k++) f.names[k][NAME_LEN - 1] = 0;
    memcpy(f.colors, b.colors, sizeof(f.colors));
    memcpy(f.life, b.life, sizeof(f.life));
    f.seen_ms = now();
    old.seen_ms = f.seen_ms;
    if (memcmp(&old, &f, sizeof(f))) s_events |= LINK_EV_FOUND;
}

static void search_tick()
{
    uint32_t t = now();
    for (int i = 0; i < s_found_n; i++)
        if (t - s_found[i].seen_ms > FOUND_GONE_MS) {
            s_found[i] = s_found[--s_found_n];
            i--;
            s_events |= LINK_EV_FOUND;
        }
    // On Wi-Fi: first look on this channel only (the usual case, everyone on
    // the same router), so the connection can stay up.
    uint32_t on = t - s_search_start;
    s_hopping = !(s_search_wifi && (on < 2000 || (s_found_n && on < 10000)));
    if (s_hopping) { s_search_wifi = false; hop(); }
    else if ((int32_t)(t - s_hop_at) >= 0) { send_probe(); s_hop_at = t + PROBE_MS; }
}

// ---------------------------------------------------------------- public

static void reset_all()
{
    memset(&s_roster, 0, sizeof(s_roster));
    memset(s_seen, 0, sizeof(s_seen));
    s_pending_n = 0;
    s_seq = s_acked = 0;
    s_copy_id = (uint16_t)storage_random();   // not one a board has parts of from before a restart
    s_copy_sum = 0;
    s_fresh = true;
    s_buf_have = 0;
    s_slot = 0;
    s_host_id = 0;
    s_found_n = 0;
    memset(&s_pick, 0, sizeof s_pick);
    s_pick_len = 0;
    memset(s_wifi_on, 0, sizeof s_wifi_on);
    memset(s_wifi_want, 0, sizeof s_wifi_want);
}

void link_init()
{
    const Settings &st = session_settings();
    if (st.link_off) { s_events |= LINK_EV_STATUS; return; }
    if (st.link_role == LINK_ROLE_HOST && st.link_code) {   // pick up after a restart
        s_code = st.link_code;
        s_want = st.link_want;
        s_want_mask = st.link_mask;
        if (radio_on()) {
            reset_all();
            s_survey_want = true;
            s_roster.started = 1;   // the game was on: boards that come back go straight in
            set_status(LinkStatus::Hosting);
            s_dirty = true;
        }
    } else if (st.link_role == LINK_ROLE_CLIENT && st.link_code) {
        link_join(st.link_code, st.link_want, st.link_mask);
    }
    s_events |= LINK_EV_STATUS;
}

void link_host_start()
{
    if (!radio_on()) return;
    reset_all();
    s_survey_want = true;
    s_code = (uint8_t)(10 + storage_random() % 90);
    s_want = LINK_W_AUTO;
    s_want_mask = 0;
    s_have_mask = 0xFF;
    s_roster.started = 0;   // boards wait in the lobby until Start game
    s_lobby_open = true;
    // This board's changes keep mark 0; joined boards get 1..7.
    memset(session_game().raw_origins(), 0, HISTORY_LEN);
    set_status(LinkStatus::Hosting);
    roster_host_self();     // the lobby lists this board at once
    split_players();
    s_dirty = true;
    s_last_beacon = now() - BEACON_MS;
    save_role(LINK_ROLE_HOST);
}

void link_search_start()
{
    if (s_status == LinkStatus::Hosting || link_is_client()) return;
    if (!radio_on()) return;
    s_found_n = 0;
    s_search_start = s_hop_at = now();
    s_search_wifi = wlan_status() == WlanStatus::Connected;
    s_hopping = !s_search_wifi;
    set_status(LinkStatus::Searching);
}

void link_join(uint8_t code, uint8_t want, uint8_t mask)
{
    if (!radio_on()) return;
    for (int i = 0; i < s_found_n; i++) if (s_found[i].code == code) s_ch = s_found[i].channel;
    s_hopping = false;
    reset_all();
    s_code = code;
    s_waiting = true;
    s_want = want > LINK_W_MANUAL ? LINK_W_AUTO : want;
    s_want_mask = s_want == LINK_W_MANUAL ? mask : 0;
    s_have_mask = 0xFF;
    s_host_seen = now();
    s_last_hello = 0;
    set_status(LinkStatus::Joining);
    save_role(LINK_ROLE_CLIENT);
    send_hello();
}

void link_take_over()
{
    if (!link_is_client()) return;
    uint8_t code = s_code;
    // Our marks become the host's mark 0; the others' changes can no longer be undone from their boards.
    uint8_t *o = session_game().raw_origins();
    for (int i = 0; i < HISTORY_LEN; i++) o[i] = o[i] == s_slot ? 0 : 0xFE;
    reset_all();
    s_code = code;
    s_hopping = false;
    s_have_mask = 0xFF;
    s_roster.started = 1;
    set_status(LinkStatus::Hosting);
    s_dirty = true;
    s_last_beacon = now() - BEACON_MS;
    save_role(LINK_ROLE_HOST);
}

void link_end_table()
{
    if (s_status == LinkStatus::Hosting && s_radio) {
        Hdr h;
        hdr(h, P_END);
        for (int i = 0; i < 4; i++) link_hw_send(&h, sizeof h);   // a board that misses all of them shows "Host lost"
        link_hw_flush();
    }
    link_stop();
}

void link_stop()
{
    const bool was = s_status == LinkStatus::Hosting || link_is_client();
    if (s_radio && s_status != LinkStatus::Off && s_status != LinkStatus::Searching) {
        Hdr h;
        hdr(h, P_BYE);
        link_hw_send(&h, sizeof(h));
    }
    end_survey();
    radio_off();
    reset_all();
    s_code = 0;
    s_lobby_open = false;
    s_want = LINK_W_AUTO;
    s_want_mask = 0;
    s_have_mask = 0xFF;
    memset(session_game().raw_origins(), 0, HISTORY_LEN);   // every change is this board's again
    if (was && session_settings().view != (uint8_t)ViewMode::Table) {   // on its own again: everyone, not just its share
        session_settings().view = (uint8_t)ViewMode::Table;
        session_settings_dirty();
        s_events |= LINK_EV_REBUILD;
    }
    set_status(LinkStatus::Off);
    save_role(LINK_ROLE_NONE);
}

void link_tick()
{
    if (!s_radio) return;
    uint8_t pkt[PKT_MAX];
    int len;
    while ((len = link_hw_recv(pkt, sizeof(pkt))) > 0) {
        if (len < (int)sizeof(Hdr)) continue;
        const Hdr *h = (const Hdr *)pkt;
        if (h->magic != MAGIC || h->version != VERSION || h->from == s_id) continue;
        if (s_status == LinkStatus::Searching) {
            if (h->type == P_BEACON && len >= (int)sizeof(Beacon)) found_beacon(*(const Beacon *)pkt);
            continue;
        }
        if (s_status == LinkStatus::Hosting && h->type == P_PROBE && (!h->code || h->code == s_code)) {
            if (now() - s_last_beacon > 60) send_beacon();   // someone looks for a table on this channel
            continue;
        }
        if (h->code != s_code) continue;
        if (s_status == LinkStatus::Hosting) {
            if (h->type == P_HELLO && len >= (int)sizeof(Hello)) host_hello(*(const Hello *)pkt);
            else if (h->type == P_CMD && len >= (int)sizeof(Cmd)) host_cmd(*(const Cmd *)pkt);
            else if (h->type == P_BYE) {
                int sl = slot_of(h->from);
                if (sl > 0) { s_roster.slot[sl].id = 0; s_dirty = true; s_events |= LINK_EV_STATUS; }
            }
        } else if (link_is_client()) {
            if (h->type == P_PICK && len >= (int)sizeof(Pick)) {
                if (h->from == s_host_id) client_pick(*(const Pick *)pkt);
            } else if (h->type == P_END) {
                if (h->from == s_host_id) s_events |= LINK_EV_ENDED;
            } else if (h->type == P_MOVE && len >= (int)sizeof(Move)) {
                s_ch = ((const Move *)pkt)->to;
                s_host_seen = now();
            } else if (h->type == P_BEACON || h->type == P_COPY) {
                s_ch = h->channel;
                s_hopping = false;
                if (s_host_id != h->from) { s_host_id = h->from; s_buf_have = 0; }   // a new host (took over)
                s_host_seen = now();
                if (s_status == LinkStatus::Lost) set_status(LinkStatus::Linked);
                if (h->type == P_COPY) client_copy_part(pkt, len);
            }
        }
    }
    switch (s_status) {
    case LinkStatus::Hosting:   host_tick(); break;
    case LinkStatus::Searching: search_tick(); break;
    case LinkStatus::Joining: case LinkStatus::Linked: case LinkStatus::Lost: client_tick(); break;
    default: break;
    }
}

LinkStatus link_status() { return s_status; }
bool link_is_client()
{
    return s_status == LinkStatus::Joining || s_status == LinkStatus::Linked || s_status == LinkStatus::Lost;
}
uint8_t link_code() { return s_status == LinkStatus::Off || s_status == LinkStatus::Searching ? 0 : s_code; }

int link_boards()
{
    if (s_status == LinkStatus::Off || s_status == LinkStatus::Searching) return 1;
    int n = 0;
    for (int i = 0; i < LINK_MAX_BOARDS; i++) if (s_roster.slot[i].id) n++;
    if (s_status == LinkStatus::Hosting && !s_roster.slot[0].id) n++;   // the host itself before its first copy
    return n;
}

int link_board_count()
{
    int n = 0;
    for (int i = 0; i < LINK_MAX_BOARDS; i++) if (s_roster.slot[i].id) n++;
    return n;
}

bool link_board(int i, LinkBoard *out)
{
    for (int k = 0; k < LINK_MAX_BOARDS; k++) {
        if (!s_roster.slot[k].id) continue;
        if (i-- == 0) {
            out->self = s_roster.slot[k].id == s_id;
            out->host = k == 0;
            out->want = s_roster.slot[k].want;
            out->mask = s_roster.slot[k].mask;
            out->number = (uint8_t)(k + 1);
            copy_name(out->name, s_roster.slot[k].name);
            out->seated = s_roster.started;
            return true;
        }
    }
    return false;
}

uint8_t link_want() { return s_want; }

// ---------------------------------------------------------------- host lobby

bool link_started() { return s_roster.started; }
bool link_waiting() { return link_is_client() && (s_status != LinkStatus::Linked || s_waiting); }
uint8_t link_my_number()
{
    if (s_status == LinkStatus::Hosting) return 1;
    return s_slot ? (uint8_t)(s_slot + 1) : 0;
}

void link_lobby_open(bool open) { s_lobby_open = open; }

void link_lobby_start()
{
    if (s_status != LinkStatus::Hosting) return;
    s_roster.started = 1;
    s_lobby_open = false;
    s_dirty = true;
    s_events |= LINK_EV_STATUS;
}

void link_set_players(uint8_t want, uint8_t mask)
{
    s_want = want > LINK_W_MANUAL ? LINK_W_AUTO : want;
    s_want_mask = s_want == LINK_W_MANUAL ? mask : 0;
    s_have_mask = 0xFF;
    if (s_status == LinkStatus::Hosting) { roster_host_self(); split_players(); s_dirty = true; save_role(LINK_ROLE_HOST); }
    else if (link_is_client()) { save_role(LINK_ROLE_CLIENT); send_hello(); }
    s_events |= LINK_EV_STATUS;
}

void link_auto_split() { link_set_players(LINK_W_AUTO, 0); }

void link_pause(bool on)
{
    static bool was = false;
    if (on) {
        if (!s_radio) return;
        was = true;
        end_survey();
        radio_off();
    } else if (was) {
        was = false;
        uint8_t ch = s_ch;
        if (!radio_on()) return;
        if (wlan_status() != WlanStatus::Connected) s_ch = ch;   // the table was here
        s_host_seen = now();
        s_dirty = true;
    }
}

bool link_enabled() { return !session_settings().link_off; }

void link_enable(bool on)
{
    if (!on) link_stop();   // also turns the radio off
    session_settings().link_off = on ? 0 : 1;
    session_settings_dirty();
    session_save_now();
    s_events |= LINK_EV_STATUS;
}

void link_name_changed()
{
    if (s_status == LinkStatus::Hosting) s_dirty = true;   // names are worked out on the next tick
    else if (link_is_client()) send_hello();
}

// ---------------------------------------------------------------- who goes first

const LinkPick &link_pick() { return s_pick; }
uint8_t link_pick_asker() { return s_pick_asker; }

bool link_ask_pick()
{
    if (s_status != LinkStatus::Linked) return false;
    Cmd p{};
    p.kind = C_PICK;
    queue(p);
    return true;
}

void link_share_pick(const LinkPick &p, uint32_t length_ms)
{
    s_pick = p;
    s_pick_len = 0;
    if (s_status != LinkStatus::Hosting) return;
    s_pick_len = length_ms;
    if (s_radio) send_pick();
}

int link_found_count() { return s_found_n; }
const LinkGame *link_found(int i) { return i >= 0 && i < s_found_n ? &s_found[i] : nullptr; }
uint8_t link_origin() { return link_is_client() ? s_slot : 0; }

uint8_t link_take_events()
{
    uint8_t e = s_events;
    s_events = 0;
    return e;
}

// ---------------------------------------------------------------- session hooks

void link_on_change(const Change &c)
{
    if (s_status == LinkStatus::Hosting) { s_dirty = true; return; }
    if (!link_is_client()) return;
    Cmd p{};
    p.kind = C_CHANGE;
    p.c = c;
    queue(p);
}

void link_on_undo()
{
    if (s_status == LinkStatus::Hosting) { s_dirty = true; return; }
    if (!link_is_client()) return;
    Cmd p{};
    p.kind = C_UNDO;
    queue(p);
}

void link_on_new_game(uint8_t format, uint8_t players, int16_t start_life)
{
    Cmd p{};
    p.kind = C_NEW_GAME;
    p.a = format;
    p.b = players;
    p.life = start_life;
    queue(p);
}

void link_on_restart()
{
    Cmd p{};
    p.kind = C_RESTART;
    queue(p);
}

void link_on_rule(bool on)
{
    if (s_status == LinkStatus::Hosting) { s_dirty = true; return; }
    if (!link_is_client()) return;
    Cmd p{};
    p.kind = C_RULE;
    p.a = on;
    queue(p);
}

void link_on_settings()
{
    if (s_status == LinkStatus::Hosting) { s_dirty = true; return; }
    if (!link_is_client()) return;
    // A view or "This device is" picked here just changes this board's screen; the host seats players.
    const Settings &set = session_settings();
    if (set.turns == s_roster.turns) return;
    Cmd p{};
    p.kind = C_TURNS;
    p.a = session_settings().turns;
    s_roster.turns = p.a;   // don't send it again
    queue(p);
}

void link_on_host_change()
{
    if (s_status == LinkStatus::Hosting) s_dirty = true;
}
