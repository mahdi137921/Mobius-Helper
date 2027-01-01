# name=Looper Controller
# The brain of the looper menus: track, mic, bus and effect settings, SuperConfig
# editing and tempo. The box sends stick events; this script sends back what to
# show. Notes for Mobius are relayed through the box.
import json
import os
import time

import channels
import device
import general
import midi
import mixer
import plugins
import transport
import ui

TRACKS = ((18, 19, 20), (12, 13, 14))  # side 0 = mic, side 1 = track
TRACK_IN, TRACK_FX_IN, TRACK_OUT, MIC_OUT, MASTER = 10, 11, 15, 21, 0
UNITY = 0.8
TRIGGER_NAME, TRIGGER_NOTE = "Mobius Trigger", 60

# ---------- colours (index into the box's palette) ----------
OFF, WHITE, PURPLE, BLUE, CYAN, GREEN, LIME, YELLOW, ORANGE, RED, PINK, GREY, MAGENTA, AQUA = range(14)
SOLID, DIM, BLINK = 0, 1, 2

# ---------- track parameters ----------
P_SHOT, P_REV, P_AUTO, P_START, P_LEN, P_GRID, P_SYNC = range(7)
P_MAX = (1, 1, 4, 1, 9, 3, 1)
P_COL = (WHITE, PURPLE, RED, ORANGE, BLUE, YELLOW, GREEN)
M_EMPTY, M_REC, M_DUB, M_MUTE, M_PLAY, M_WAIT = range(6)

# ---------- track bus ----------
B_PLAY, B_AFTER, B_FREE, B_GHOST, B_METRO, B_LEVEL, B_FXQ, B_GRID, B_SRC, B_TEMPO, B_TAP = range(11)
B_DEF = (0, 0, 0, 0, 0, 127, 0, 3, 0, 120, 0)
B_MIN = (0, 0, 0, 0, 0, 0, 0, 0, 0, 30, 0)
B_MAX = (0, 1, 1, 1, 1, 127, 1, 3, 1, 285, 0)
B_COL = (LIME, YELLOW, ORANGE, BLUE, RED, GREEN, PURPLE, WHITE, CYAN, PINK, MAGENTA)
B_NAME = ("Play/Stop all", "After record", "Free Start", "Ghost record", "Metronome",
          "Level", "FX quantize", "Grid of all tracks", "Tempo source", "Tempo", "Tap tempo")

# ---------- SuperConfig ----------
S_MIN = (3, 5, 10, 0, 30, 1, 0, 10, 0, 0, 0, 0, 0, 0)
S_MAX = (100, 100, 100, 240, 100, 29, 100, 100, 100, 1, 1, 3, 1, 1)
S_STEP = (1, 1, 1, 1, 5, 1, 5, 5, 5, 1, 1, 1, 1, 1)
S_DEF = (10, 20, 30, 4, 75, 25, 10, 100, 10, 1, 0, 0, 0, 1)
S_PICK = 10

# ---------- effects ----------
ORDER = {"Delay": ("Preset", "Type", "Time", "Feedback", "Level", "Dry", "Wet"),
         "Reverb": ("Preset", "Type", "Size", "Time", "Decay", "Level", "Dry", "Wet")}
FX_COL = {"Bypass": WHITE, "Delay": PURPLE, "Reverb": BLUE, None: AQUA}
PARAM_COL = {"Preset": WHITE, "Type": PURPLE, "Size": PINK, "Time": RED, "Feedback": ORANGE,
             "Decay": ORANGE, "Level": YELLOW, "Dry": GREEN, "Wet": BLUE}
# parameters that snap to steps. Change "Type" to the number of types you use
STEPS = {"Preset": 8, "Type": 3}
WANTED = set(ORDER["Delay"] + ORDER["Reverb"] + ("Save",))


def track_defaults(i):
    return [1 if i == 6 else 0, 0, 0, 0, 0, 3, 1 if i == 7 else 0]


def folder():
    try:
        return os.path.dirname(os.path.abspath(__file__))
    except NameError:
        return os.path.join(os.path.expanduser("~"), "Documents", "Image-Line",
                            "FL Studio", "Settings", "Hardware", "LooperController")


STATE_FILE = os.path.join(folder(), "looper_state.json")
state = {"tracks": [track_defaults(i) for i in range(8)], "bus": list(B_DEF),
         "fx": {}, "presets": {}}
dirty_at = 0.0

mode = [M_EMPTY] * 8
cfg_on = False
super_on = False
cfg_param = 0
cfg_before = [track_defaults(i) for i in range(8)]
bus_before, bus_saved = list(B_DEF), list(B_DEF)
bus_param = 0
taps = []

sv = list(S_DEF)
sv_before = list(S_DEF)
super_sel = 0

chan = [0, 0]
config = [False, False]
plug_of = {}     # insert without effects -> selected plugin slot
param_of = {}    # (insert, slot) or (insert, kind) -> selected parameter
scans = {}       # (insert, slot) -> (kind, {name: index})
last_knob = {}
default, live, saved = {}, {}, {}
last_preset = {}

queue = []       # notes for Mobius: (channel from 0, note)
sent = {}        # last value sent to the box, per CC
last_report = last_relay = last_poll = 0.0
tempo_hi = 0
last_tempo = None


# ---------- storage ----------
def load_state():
    try:
        with open(STATE_FILE) as f:
            data = json.load(f)
        for key in state:
            if key in data:
                state[key] = data[key]
    except Exception as e:
        print("no saved state:", e)
    for t in state["tracks"]:
        t[P_REV] = 0


def changed():
    global dirty_at
    dirty_at = time.time()


def save_state():
    global dirty_at
    dirty_at = 0.0
    try:
        with open(STATE_FILE, "w") as f:
            json.dump(state, f)
    except Exception as e:
        print("could not save state:", e)


# ---------- talking to the box ----------
def raw(status, a, b):
    if device.isAssigned():
        device.midiOutMsg(status | (a << 8) | (b << 16))


def cc(n, v, force=False):
    if force or sent.get(n) != v:
        sent[n] = v
        raw(0xBE, n, v)


def send_sv(k):
    v = sv[k]
    raw(0xBE, 64 + k if v > 127 else k, v & 127)


def relay(channel, note):
    queue.append((channel, note))


def flash(group, colour, twice=False):
    raw(0xBE, 100 + group, colour | (16 if twice else 0))


# ---------- track settings ----------
def kind_of(i):  # 0 Grid, 1 Free, 2 One-shot
    t = state["tracks"][i]
    return 2 if t[P_SHOT] else 1 if t[P_SYNC] else 0


def relay_type(i):
    relay(8, i * 8 + kind_of(i))
    relay_grid(i)


def relay_grid(i):
    if kind_of(i) != 2:
        relay(3, i * 4 + state["tracks"][i][P_GRID])


def set_track(i, p, v):
    t = state["tracks"][i]
    v = max(0, min(P_MAX[p], v))
    if t[p] == v:
        return True
    if p in (P_SHOT, P_SYNC) and (mode[i] != M_EMPTY or (p == P_SYNC and t[P_SHOT])):
        return False
    if p == P_REV and mode[i] not in (M_DUB, M_MUTE, M_PLAY):
        return False
    t[p] = v
    if p in (P_SHOT, P_SYNC):
        relay_type(i)
    elif p == P_REV:
        relay(7, 8 + i)
    elif p == P_AUTO:
        relay(8, i * 8 + 3 + v)
    elif p == P_LEN:
        relay(2, i * 16 + v)
    elif p == P_GRID:
        relay_grid(i)
    changed()
    return True


def track_stick(i, d, hold):
    global cfg_param
    if d in (1, 2):
        if hold:  # groups start at 0 (play), 2 (record), 5 (time)
            g = 0 if cfg_param < 2 else 1 if cfg_param < 5 else 2
            cfg_param = (0, 2, 5)[(g + (1 if d == 2 else 2)) % 3]
        else:
            cfg_param = (cfg_param + (1 if d == 2 else -1)) % 7
        raw(0xBE, 26, P_COL[cfg_param])
        return
    right = d == 4
    p = cfg_param
    if hold:
        v = cfg_before[i][p] if right else track_defaults(i)[p]
    else:
        v = state["tracks"][i][p] + (1 if right else -1)
    if not set_track(i, p, v):
        flash(i, RED, True)


def ring_byte(i):
    p, v = cfg_param, state["tracks"][i][cfg_param]
    colour = P_COL[p]
    if p == P_SHOT:
        n = 4 if v else 0
    elif p == P_REV:
        n = 7 if v else 0
    elif p == P_AUTO:
        n = v
    elif p == P_START:
        n = 4 if v else 1
    elif p == P_SYNC:
        n = 1 if v else 4
    elif p == P_GRID:
        n, colour = 4, (WHITE, PURPLE, CYAN, GREEN)[v]
    else:
        n, colour = 4, v + 1
    return (n << 4) | colour


# ---------- tempo, ghost, level, metronome ----------
def set_tempo(millibpm):
    global last_tempo
    if millibpm == last_tempo:
        return
    last_tempo = millibpm
    print("tempo", millibpm / 1000)
    general.processRECEvent(midi.REC_Tempo, millibpm,
                            midi.REC_Control | midi.REC_UpdateControl)


def relay_tempo():
    n = state["bus"][B_TEMPO] - 30  # two notes: high and low nibble
    relay(9, n // 16)
    relay(9, 16 + n % 16)


def relay_source(i):
    relay(5, 16 + i * 2 + state["bus"][B_SRC])


def tempo_locked():
    return any(kind_of(i) == 0 and mode[i] not in (M_EMPTY, M_WAIT) for i in range(8))


def ghost(on):
    mixer.setRouteToLevel(MIC_OUT, MASTER, 0.0 if on else UNITY)
    mixer.afterRoutingChanged()


def bus_level(value):
    mixer.setTrackVolume(TRACK_OUT, value / 127 * UNITY)


def metronome(on):
    if bool(ui.isMetronomeEnabled()) != on:
        transport.globalTransport(midi.FPT_Metronome, 1)


# ---------- track bus ----------
def bus_set(p, v):
    bus = state["bus"]
    v = max(B_MIN[p], min(B_MAX[p], v))
    if bus[p] == v:
        return
    if p in (B_SRC, B_TEMPO) and tempo_locked():
        flash(9, RED, True)
        return
    bus[p] = v
    changed()
    if p == B_GHOST:
        ghost(bool(v))
    elif p == B_METRO:
        metronome(bool(v))
    elif p == B_LEVEL:
        bus_level(v)
    elif p == B_GRID:
        for i in range(8):
            state["tracks"][i][P_GRID] = v
            relay_grid(i)
    elif p == B_SRC:
        for i in range(8):
            relay_source(i)
        if v:
            set_tempo(bus[B_TEMPO] * 1000)
            relay_tempo()
    elif p == B_TEMPO:
        set_tempo(v * 1000)
        relay_tempo()
        bus_set(B_SRC, 1)  # choosing a tempo means: use it


def tap():
    now = time.time()
    if taps and now - taps[-1] > 2.0:
        taps.clear()
    taps.append(now)
    del taps[:-4]
    flash(9, MAGENTA)
    if len(taps) > 1:
        bus_set(B_TEMPO, round(60 * (len(taps) - 1) / (taps[-1] - taps[0])))


def bus_stick(d, hold):
    global bus_param
    bus, p = state["bus"], bus_param
    if hold:
        if d in (3, 4) and p not in (B_PLAY, B_TAP):
            bus_set(p, B_DEF[p] if d == 3 else bus_before[p] if config[1] else bus_saved[p])
    elif d == 5:
        config[1] = not config[1]
        (bus_before if config[1] else bus_saved)[:] = bus
    elif d in (1, 2):
        bus_param = (p + (1 if d == 2 else -1)) % len(B_DEF)
        ui.setHintMsg("Track bus: " + B_NAME[bus_param])
    elif p == B_PLAY:  # left = mute all, right = unmute all
        raw(0xBE, 35, 1 if d == 4 else 0)
        flash(9, LIME if d == 4 else BLUE)
    elif p == B_TAP and d == 4:
        tap()
    elif config[1] and p != B_TAP:
        step = 6 if p == B_LEVEL else 1
        bus_set(p, bus[p] + (step if d == 4 else -step))
    else:
        chan[1] = 2 if d == 3 else 0


def bus_knob(old, v):
    p = bus_param
    if p in (B_PLAY, B_TAP):
        return

    def scale(x):
        if p == B_LEVEL:
            return x
        if p == B_TEMPO:
            return 53 + x
        return x * (B_MAX[p] + 1) // 128

    cur = state["bus"][p]
    if sv[S_PICK] and abs(scale(v) - cur) > 2 and (scale(old) - cur) * (scale(v) - cur) > 0:
        return
    bus_set(p, scale(v))


# ---------- effects ----------
def used_slots(track):
    return [s for s in range(10) if plugins.isValid(track, s)]


def scan(track, slot):
    if (track, slot) not in scans:
        names = {}
        for p in range(min(plugins.getParamCount(track, slot), 4096)):
            name = plugins.getParamName(p, track, slot)
            if name in WANTED and name not in names:
                names[name] = p
        kind = "Reverb" if "Decay" in names else "Delay" if "Feedback" in names else None
        scans[(track, slot)] = (kind, names)
        print("insert", track, "slot", slot + 1, plugins.getPluginName(track, slot), kind, names)
    return scans[(track, slot)]


def effects(track):  # {kind: slot}
    found = {}
    for slot in used_slots(track):
        kind = scan(track, slot)[0]
        if kind:
            found[kind] = slot
    return found


def choice(track):
    c = state["fx"].get(str(track), "Bypass")
    return c if c == "Bypass" or c in effects(track) else "Bypass"


def set_enabled(track, slot, on):
    event_id = mixer.getTrackPluginId(track, slot) + midi.REC_Plug_Mute
    general.processRECEvent(event_id, 1 if on else 0,
                            midi.REC_UpdateValue | midi.REC_UpdateControl)


def apply_choice(track):
    for kind, slot in effects(track).items():
        set_enabled(track, slot, kind == choice(track))


def step_param(track, slot, start, step):
    count = min(plugins.getParamCount(track, slot), 4096)
    for i in range(1, count + 1):
        p = (start + step * i) % count
        if plugins.getParamName(p, track, slot):
            return p
    return None


def current(side):
    """insert, plugin slot, effect kind, parameter name, parameter index"""
    track = TRACKS[side][min(chan[side], 2)]
    if effects(track):
        kind = choice(track)
        if kind == "Bypass":
            return track, None, kind, None, None
        slot = effects(track)[kind]
        names = scan(track, slot)[1]
        order = [n for n in ORDER[kind] if n in names]
        name = order[param_of.get((track, kind), 0) % len(order)]
        return track, slot, kind, name, names[name]
    slots = used_slots(track)
    if not slots:
        return track, None, None, None, None
    if plug_of.get(track) not in slots:
        plug_of[track] = slots[0]
    slot = plug_of[track]
    if (track, slot) not in param_of:
        param_of[(track, slot)] = step_param(track, slot, -1, 1)
    p = param_of[(track, slot)]
    name = None if p is None else plugins.getParamName(p, track, slot)
    return track, slot, None, name, p


def get(track, slot, p):
    return plugins.getParamValue(p, track, slot)


def touch(track, slot, p):  # call before changing a parameter
    key = (track, slot, p)
    value = get(track, slot, p)
    default.setdefault(key, value)
    live.setdefault(key, value)
    saved.setdefault(key, value)
    return key


def enter_config(side):
    for key in [k for k in live if k[0] in TRACKS[side]]:
        del live[key]
    for track in TRACKS[side]:
        for kind, slot in effects(track).items():
            for name, p in scan(track, slot)[1].items():
                if name != "Save":
                    touch(track, slot, p)


def leave_config(side):
    for key in default:
        track, slot, p = key
        if track in TRACKS[side] and plugins.isValid(track, slot):
            saved[key] = get(track, slot, p)


def preset_index(value):
    return round(value * (STEPS["Preset"] - 1))


def load_preset(track, slot):
    kind, names = scan(track, slot)
    index = preset_index(get(track, slot, names["Preset"]))
    last_preset[(track, slot)] = index
    data = state["presets"].get(kind, {}).get(str(index), {})
    for name, value in data.items():
        if name in names:
            touch(track, slot, names[name])
            plugins.setParamValue(value, names[name], track, slot)


def set_value(track, slot, name, p, value):
    value = max(0.0, min(1.0, value))
    if name in STEPS:
        value = round(value * (STEPS[name] - 1)) / (STEPS[name] - 1)
    touch(track, slot, p)
    plugins.setParamValue(value, p, track, slot)
    if name == "Preset":
        load_preset(track, slot)


def reset_param(side, previous):
    track, slot, kind, name, p = current(side)
    if p is None or slot is None:
        return
    table = (live if config[side] else saved) if previous else default
    keys = [touch(track, slot, p)]
    if previous and name == "Preset":  # previous preset: restore every value
        keys = [k for k in table if k[0] == track and k[1] == slot]
    for key in keys:
        plugins.setParamValue(table[key], key[2], track, slot)


def fx_stick(side, d, hold):
    track, slot, kind, name, p = current(side)
    if hold:
        if d in (3, 4):
            reset_param(side, d == 4)
        return
    if d == 5:
        config[side] = not config[side]
        if config[side]:
            scans.clear()
            enter_config(side)
        else:
            leave_config(side)
    elif d in (1, 2):
        step = 1 if d == 2 else -1
        if config[side]:
            if kind in ORDER:
                param_of[(track, kind)] = param_of.get((track, kind), 0) + step
            elif p is not None:
                param_of[(track, slot)] = step_param(track, slot, p, step)
        elif effects(track):
            names = ["Bypass"] + [k for k in ("Delay", "Reverb") if k in effects(track)]
            state["fx"][str(track)] = names[(names.index(choice(track)) + step) % len(names)]
            apply_choice(track)
            changed()
        else:
            slots = used_slots(track)
            if slots:
                plug_of[track] = slots[(slots.index(slot) + step) % len(slots)]
    elif not config[side]:
        chan[side] = (chan[side] + (1 if d == 4 else -1)) % (4 if side else 3)
    elif kind in ORDER:  # left = less, right = more
        if p is not None:
            amount = 1.0 / (STEPS[name] - 1) if name in STEPS else 0.02
            set_value(track, slot, name, p, get(track, slot, p) + (amount if d == 4 else -amount))
    elif slot is not None:  # any other plugin: left = off, right = on
        set_enabled(track, slot, d == 4)
        flash(8 + side, ORANGE if d == 4 else WHITE)


def big_knob(side, old, value):
    if side == 1 and chan[1] == 3:
        bus_knob(old, value)
        return
    track, slot, kind, name, p = current(side)
    if slot is None or p is None:
        return
    cur = get(track, slot, p) * 127
    if sv[S_PICK] and abs(value - cur) > 3 and (old - cur) * (value - cur) > 0:
        return
    set_value(track, slot, name, p, value / 127)


def wet_knob(side, j, value):
    track = TRACKS[side][j]
    if not effects(track) or choice(track) == "Bypass":
        return
    slot = effects(track)[choice(track)]
    names = scan(track, slot)[1]
    if "Wet" in names:
        set_value(track, slot, "Wet", names["Wet"], value / 127)


def poll_effects():  # preset changed in FL, or Save ticked
    for side in (0, 1):
        for track in TRACKS[side]:
            for kind, slot in effects(track).items():
                names = scan(track, slot)[1]
                if "Preset" not in names:
                    continue
                index = preset_index(get(track, slot, names["Preset"]))
                if "Save" in names and get(track, slot, names["Save"]) > 0.5:
                    state["presets"].setdefault(kind, {})[str(index)] = {
                        n: get(track, slot, names[n]) for n in ORDER[kind]
                        if n in names and n != "Preset"}
                    plugins.setParamValue(0.0, names["Save"], track, slot)
                    last_preset[(track, slot)] = index
                    save_state()
                    flash(8 + side, GREEN)
                    print("saved", kind, "preset", index + 1)
                elif last_preset.setdefault((track, slot), index) != index:
                    load_preset(track, slot)


# ---------- SuperConfig ----------
def set_s(k, v):
    v = max(S_MIN[k], min(S_MAX[k], v))
    if sv[k] != v:
        sv[k] = v
        send_sv(k)


def super_stick(d, hold):
    global super_sel
    if d in (1, 2):
        if hold:
            g = 0 if super_sel < 4 else 1 if super_sel < 7 else 2 if super_sel < 10 else 3
            super_sel = (0, 4, 7, 10)[(g + (1 if d == 2 else 3)) % 4]
        else:
            super_sel = (super_sel + (1 if d == 2 else -1)) % len(sv)
    elif hold:
        set_s(super_sel, S_DEF[super_sel] if d == 3 else sv_before[super_sel])
    else:
        set_s(super_sel, sv[super_sel] + (S_STEP[super_sel] if d == 4 else -S_STEP[super_sel]))


def super_knob(old, value):
    k = super_sel
    n = (S_MAX[k] - S_MIN[k]) // S_STEP[k] + 1

    def scale(x):
        return S_MIN[k] + x * n // 128 * S_STEP[k]

    if sv[S_PICK] and (scale(old) - sv[k]) * (scale(value) - sv[k]) > 0:
        return
    set_s(k, scale(value))


# ---------- what the box shows ----------
def bar(value, colour):  # three small LEDs, value 0..1
    n = int(value * 3 + 0.5)
    return [colour | ((SOLID if j < n else DIM) << 4) for j in range(3)]


def side_leds(side):
    if side == 1 and chan[1] == 3:
        p = bus_param
        colour = B_COL[p]
        span = (180 - 53) if p == B_TEMPO else max(1, B_MAX[p] - B_MIN[p])
        low = 53 if p == B_TEMPO else B_MIN[p]
        value = max(0.0, min(1.0, (state["bus"][p] - low) / span))
        return bar(value, colour) + [WHITE, colour | ((BLINK if config[1] else SOLID) << 4)]
    track, slot, kind, name, p = current(side)
    effect = FX_COL.get(kind, AQUA)
    param = PARAM_COL.get(name, AQUA)
    if config[side] and p is not None and slot is not None:
        value = get(track, slot, p)
        if name in STEPS:
            small = [(round(value * (STEPS[name] - 1)) % 10) + 1] * 3
        else:
            small = bar(value, param)
        return small + [effect, param | (BLINK << 4)]
    small = []
    for j in range(3):
        t = TRACKS[side][j]
        colour = FX_COL[choice(t)] if effects(t) else AQUA
        small.append(colour | ((SOLID if j == chan[side] else DIM) << 4))
    return small + [effect, (MAGENTA | (BLINK << 4)) if config[side] else GREY]


def refresh(force=False):
    bus = state["bus"]
    for i in range(8):
        t = state["tracks"][i]
        cc(16 + i, kind_of(i) | (t[P_START] << 2) | (t[P_GRID] << 3), force)
        cc(40 + i, ring_byte(i), force)
    cc(24, bus[B_FREE] | (bus[B_AFTER] << 1) | (bus[B_GHOST] << 2) | (bus[B_FXQ] << 3), force)
    cc(25, super_sel, force)
    cc(27, (sv[super_sel] - S_MIN[super_sel]) * 32 // (S_MAX[super_sel] - S_MIN[super_sel]), force)
    for side in (0, 1):
        for j, v in enumerate(side_leds(side)):
            cc(54 + side * 5 + j, v, force)


def resync():  # Mobius has just started: give it every setting
    queue.clear()
    for i in range(8):
        relay_type(i)
        relay(8, i * 8 + 3 + state["tracks"][i][P_AUTO])
        relay(2, i * 16 + state["tracks"][i][P_LEN])
        relay_source(i)
        state["tracks"][i][P_REV] = 0
    bus = state["bus"]
    if bus[B_SRC] and not tempo_locked():
        set_tempo(bus[B_TEMPO] * 1000)
        relay_tempo()
    ghost(bool(bus[B_GHOST]))
    if bus[B_METRO]:
        metronome(True)
    if bus[B_LEVEL] != B_DEF[B_LEVEL]:
        bus_level(bus[B_LEVEL])
    for side in (0, 1):
        for track in TRACKS[side]:
            apply_choice(track)


def reset_all():  # every track, mic and bus value. Not SuperConfig, not the loops
    for i in range(8):
        for p in range(7):
            set_track(i, p, track_defaults(i)[p])
    if not tempo_locked():
        state["bus"][B_TEMPO] = B_DEF[B_TEMPO]
    for p in (B_AFTER, B_FREE, B_GHOST, B_METRO, B_LEVEL, B_FXQ, B_GRID, B_SRC):
        bus_set(p, B_DEF[p])
    for (track, slot, p), value in default.items():
        if plugins.isValid(track, slot):
            plugins.setParamValue(value, p, track, slot)
    changed()


# ---------- FL callbacks ----------
def OnInit():
    load_state()
    sent.clear()
    raw(0xBE, 99, 1)  # ask the box to introduce itself


def OnDeInit():
    save_state()


def OnProjectLoad(status):
    scans.clear()


def OnIdle():
    global last_report, last_relay, last_poll
    now = time.time()
    if queue and now - last_relay >= 0.025:
        last_relay = now
        channel, note = queue.pop(0)
        raw(0x9E, note, channel)
    if now - last_poll >= 0.2:
        last_poll = now
        poll_effects()
        refresh()
        if dirty_at and now - dirty_at > 1.0:
            save_state()
    if now - last_report >= 0.1:  # ask Mobius for the LED data
        last_report = now
        for i in range(channels.channelCount(True)):
            if channels.getChannelName(i, True) == TRIGGER_NAME:
                channels.midiNoteOn(i, TRIGGER_NOTE, 0)
                channels.midiNoteOn(i, TRIGGER_NOTE, 100)
                return


def OnMidiMsg(event):
    if event.midiId in (0x80, 0x90) and event.midiChan in (0, 2, 3, 5, 6, 7, 8, 9):
        event.handled = True
        return
    if event.midiId != 0xB0 or event.midiChan != 1:
        return
    if 28 <= event.data1 <= 35:  # sliders stay free for FL's own links
        return
    event.handled = True
    handle(event.data1, event.data2)
    refresh()


def handle(n, v):
    global tempo_hi, cfg_on, super_on
    if n < 14 or 64 <= n < 78:  # SuperConfig values stored on the box
        if n < 14:
            sv[n] = v
        else:
            sv[n - 64] = v + 128
    elif n == 80:
        tempo_hi = v
    elif n == 81:  # Mobius tempo: (bpm - 60) * 100
        millibpm = 60000 + (tempo_hi * 128 + v) * 10
        state["bus"][B_TEMPO] = round(millibpm / 1000)
        set_tempo(millibpm)
    elif n == 82:
        transport.stop()
        transport.start()
    elif 20 <= n <= 27:
        old = last_knob.get(n)
        last_knob[n] = v
        if old is None:
            return
        if n == 20 and super_on:
            super_knob(old, v)
        elif n in (20, 21):
            big_knob(n - 20, old, v)
        else:
            wet_knob((n - 22) // 3, (n - 22) % 3, v)
    elif 50 <= n <= 57:
        track, on = n - 49, v > 0
        mixer.setRouteToLevel(track, TRACK_IN, 0.0 if on else UNITY)
        mixer.setRouteToLevel(track, TRACK_FX_IN, UNITY if on else 0.0)
        mixer.afterRoutingChanged()
    elif 90 <= n <= 97:
        mode[n - 90] = v
        if v == M_EMPTY:
            state["tracks"][n - 90][P_REV] = 0
    elif 100 <= n <= 109:
        s, d, hold = n - 100, v & 7, bool(v & 8)
        if s < 8:
            track_stick(s, d, hold)
        elif super_on:
            super_stick(d, hold)
        elif s == 9 and hold and d in (1, 2):
            raw(0xBE, 35, 1 if d == 1 else 0)  # start / stop all
        elif s == 9 and chan[1] == 3:
            bus_stick(d, hold)
        else:
            fx_stick(s - 8, d, hold)
    elif n == 110:
        was_cfg, was_super = cfg_on, super_on
        cfg_on, super_on = bool(v & 1), bool(v & 2)
        if cfg_on and not was_cfg:
            cfg_before[:] = [list(t) for t in state["tracks"]]
            raw(0xBE, 26, P_COL[cfg_param])
        if super_on and not was_super:
            sv_before[:] = sv
    elif n == 111:
        sent.clear()
        if v:
            resync()
    elif n == 112:
        reset_all()