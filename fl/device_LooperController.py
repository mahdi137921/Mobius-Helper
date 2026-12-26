# name=Looper Controller

# Notes on channel 1 are for Mobius. Stop FL from playing them.
def OnMidiMsg(event):
    if event.midiId in (0x80, 0x90) and event.midiChan == 0:
        event.handled = True