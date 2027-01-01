# name=Looper Controller
# Keeps FL from playing the looper notes, switches each track between its dry
# and FX route, and drives the effects from the two big sticks and big knobs.
import time

import channels
import general
import midi
import mixer
import plugins
import transport
import ui

TRACKS = ((18, 19, 20), (12, 13, 14))  # side 0 = mic, side 1 = track
NAMES = ("Mic FX", "Track FX")
TRACK_IN, TRACK_FX_IN = 10, 11
UNITY = 0.8  # FL API: 0.8 is the default send level

chan = [0, 0]
config = [False, False]
slot_of = {}    # insert -> selected slot
param_of = {}   # (insert, slot) -> selected parameter
last_knob = [None, None]
pickup = False  # set by SuperConfig on the board


def track_fx(track, on):
    # both routes must already exist on the track
    mixer.setRouteToLevel(track, TRACK_IN, 0.0 if on else UNITY)
    mixer.setRouteToLevel(track, TRACK_FX_IN, UNITY if on else 0.0)
    mixer.afterRoutingChanged()
    ui.setHintMsg("Track %d FX %s" % (track, "on" if on else "off"))


def used_slots(track):
    return [s for s in range(10) if plugins.isValid(track, s)]


def current(side):
    track = TRACKS[side][chan[side]]
    slots = used_slots(track)
    if not slots:
        return track, None
    if slot_of.get(track) not in slots:
        slot_of[track] = slots[0]
    return track, slot_of[track]


def step_param(track, slot, start, step):
    count = min(plugins.getParamCount(track, slot), 4096)
    for i in range(1, count + 1):
        p = (start + step * i) % count
        if plugins.getParamName(p, track, slot):
            return p
    return None


def current_param(track, slot):
    if (track, slot) not in param_of:
        param_of[(track, slot)] = step_param(track, slot, -1, 1)
    return param_of[(track, slot)]


def show(side, note=""):
    track, slot = current(side)
    text = "%s %d" % (NAMES[side], chan[side] + 1)
    if slot is None:
        ui.setHintMsg(text + ": no plugin in this insert")
        return
    text += " | " + plugins.getPluginName(track, slot)
    p = current_param(track, slot)
    if p is not None:
        value = plugins.getParamValue(p, track, slot)
        text += " | %s %d%%" % (plugins.getParamName(p, track, slot), round(value * 100))
    if config[side]:
        text += " [config]"
    ui.setHintMsg(text + note)


def set_enabled(track, slot, on):
    event_id = mixer.getTrackPluginId(track, slot) + midi.REC_Plug_Mute
    general.processRECEvent(event_id, 1 if on else 0,
                            midi.REC_UpdateValue | midi.REC_UpdateControl)


default = {}  # (insert, slot, param) -> value when the script first saw it
live = {}     # value when config mode was entered
saved = {}    # value when config mode was last left


def touch(track, slot, p):  # call before changing a parameter
    key = (track, slot, p)
    value = plugins.getParamValue(p, track, slot)
    default.setdefault(key, value)
    live.setdefault(key, value)
    saved.setdefault(key, value)
    return key


def enter_config(side):
    for key in [k for k in live if k[0] in TRACKS[side]]:
        del live[key]


def leave_config(side):
    for key in default:
        track, slot, p = key
        if track in TRACKS[side] and plugins.isValid(track, slot):
            saved[key] = plugins.getParamValue(p, track, slot)


def reset_param(side, track, slot, previous):
    p = current_param(track, slot)
    if p is None:
        return ""
    key = touch(track, slot, p)
    if previous:
        value = live[key] if config[side] else saved[key]
    else:
        value = default[key]
    plugins.setParamValue(value, p, track, slot)
    return " (previous)" if previous else " (default)"


def stick(side, code, state):
    was = config[side]
    config[side] = bool(state & 4)
    if was and not config[side]:
        leave_config(side)
    elif config[side] and not was:
        enter_config(side)
    chan[side] = min(state & 3, 2)
    track, slot = current(side)
    note = ""
    if slot is not None and code in (0, 1):
        step = -1 if code == 0 else 1
        if config[side]:
            p = current_param(track, slot)
            if p is not None:
                param_of[(track, slot)] = step_param(track, slot, p, step)
        else:
            slots = used_slots(track)
            slot_of[track] = slots[(slots.index(slot) + step) % len(slots)]
    elif slot is not None and code in (2, 3) and config[side]:
        set_enabled(track, slot, code == 2)
        note = " : ON" if code == 2 else " : OFF"
    elif slot is not None and code in (6, 7):
        note = reset_param(side, track, slot, code == 7)
    show(side, note)


def knob(side, value):
    old = last_knob[side]
    last_knob[side] = value
    if old is None:  # the position sent at power-up must not move a parameter
        return
    track, slot = current(side)
    if slot is not None:
        p = current_param(track, slot)
        if p is not None:
            cur = plugins.getParamValue(p, track, slot) * 127
            if pickup and abs(value - cur) > 3 and (old - cur) * (value - cur) > 0:
                show(side, " (pickup)")
                return
            touch(track, slot, p)
            plugins.setParamValue(value / 127, p, track, slot)
    show(side)


tempo_hi = 0
last_tempo = None


def set_tempo(millibpm):
    global last_tempo
    if millibpm == last_tempo:
        return
    last_tempo = millibpm
    print("tempo received", millibpm / 1000)
    general.processRECEvent(midi.REC_Tempo, millibpm,
                            midi.REC_Control | midi.REC_UpdateControl)


def restart():
    # start FL from the top, on the loop's downbeat
    transport.stop()
    transport.start()


TRIGGER_NAME = "Mobius Trigger"  # a MIDI Out channel in the Channel rack
TRIGGER_NOTE = 60
last_report = 0.0


MIC_OUT, MASTER = 21, 0


def ghost(on):
    # ghost record: the mic no longer reaches Master, Mobius still hears it
    mixer.setRouteToLevel(MIC_OUT, MASTER, 0.0 if on else UNITY)
    mixer.afterRoutingChanged()
    ui.setHintMsg("Ghost record %s" % ("on" if on else "off"))


TRACK_OUT = 15


def bus_level(value):
    mixer.setTrackVolume(TRACK_OUT, value / 127 * UNITY)  # full = 0 dB
    ui.setHintMsg("Track bus level %d" % value)


def metronome(on):
    if bool(ui.isMetronomeEnabled()) != on:
        transport.globalTransport(midi.FPT_Metronome, 1)


def OnIdle():
    # ask Mobius for the LED data every 0.1 s
    global last_report
    now = time.time()
    if now - last_report < 0.1:
        return
    last_report = now
    for i in range(channels.channelCount(True)):
        if channels.getChannelName(i, True) == TRIGGER_NAME:
            channels.midiNoteOn(i, TRIGGER_NOTE, 0)    # end the last note
            channels.midiNoteOn(i, TRIGGER_NOTE, 100)
            return


def OnMidiMsg(event):
    if event.midiId in (0x80, 0x90) and event.midiChan in (0, 2, 3, 5, 6, 7, 8):
        event.handled = True
        return
    if event.midiId != 0xB0 or event.midiChan != 1:
        return
    global tempo_hi, pickup
    n = event.data1
    if n == 80:  # (tempo - 60) * 100, high 7 bits
        event.handled = True
        tempo_hi = event.data2
    elif n == 81:  # low 7 bits
        event.handled = True
        set_tempo(60000 + (tempo_hi * 128 + event.data2) * 10)
    elif n == 82:
        event.handled = True
        restart()
    elif n == 83:
        event.handled = True
        ghost(event.data2 > 0)
    elif n == 84:
        event.handled = True
        bus_level(event.data2)
    elif n == 85:
        event.handled = True
        metronome(event.data2 > 0)
    elif n == 86:
        event.handled = True
        pickup = event.data2 > 0
    elif n in (20, 21):
        event.handled = True
        knob(n - 20, event.data2)
    elif 50 <= n <= 57:
        event.handled = True
        track_fx(n - 49, event.data2 > 0)
    elif 60 <= n <= 67 or 70 <= n <= 77:
        event.handled = True
        side = 0 if n < 70 else 1
        stick(side, n - (60 if side == 0 else 70), event.data2)