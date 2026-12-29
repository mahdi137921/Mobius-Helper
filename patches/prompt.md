okay...
so all the things are how i like them except the crash and some other things:
1) so we put track 8 to be on its own (as an example for later use of config that we do on each track --Off-sync or somthing like that) that i can record a flat hum voice on it then overdub with another humb then another hum (so a 3 layer hum harmony) its ganna have a delay and reverb effect on mic when recording to make it more full and also removes the line of start/end so it becomes seamless (the problem is when the 8th track is --off-sync its overdub is also not quantizing (i want a parameter (for example lets call it Overdub Quantize and it should have same settings as Quantize) it to wait to reach the start then start the overdub and also then we make the mobius quantize or not (and for track 8 (for our current example) lets have it `on`) (note that im not talking about quantizing to other tracks, the quantizaion of overdub should be based on the track itself)))
2) i would like there to be a way the we know a loop got halved (then in leds we show it as it is halved (bc technically we are not halving it (so the loop lenght is the same) (i want the led to show the halved version (also it should work with undo/redo and with multiple halves (and also complex halve/double/undo/redo combos)))))
3) also im wontdering why there are too many redo? (and also when we undo somthing we have redo for it and we can redo/undo as much as we want... but after an unde if we do somthing else like overdub or halve or double it should get rid of the redo (redo doesnt make sens (thats not a redo `thats a dumb undo back to that redo` i dont want it)))
4) for oneshot ability i would like us to make the track 7 (in here) (Before we do the config part of phase 7) to be set into oneshot mode (so i can try it)



and about the crash

lets fix it
ill send you the log (note that i used `^(.*)(\r?\n)\1$` and replaced all with `$1` multiple times in vscode regax search to remove any back-to-back duplicate lines (so i wont send you noise) (but note that the last line was repeated at least 50 times))
its almost consistant now
its happening after more than 2-3-4 loops gettin recorded (sometimes even 2) anything it is its related to recording
sometimes it happens in first 30 seconds of working with mobius
sometimes it happens after 10-15 minutes
but it always happend after somthing record related
also...
when it crashes 90% it crashes FL with itself too
but sometimes i got it only crashes itself and FL asks if i want to reload it 
also when FL crashed too the plugin window is still here and an error box comes up (clicking on it sends it behind the plugin window but clicking and draging it behind the window and positioning it where its not under the window anymore makes it readable)
it has some texts like this:
```
Access violation at address 00007FF7D51DA1BF in module ilbridge.exe' (offset 3BA1BF). Read of address 0000000000000088.
```
or like
```
00007FF68410A1BF in module Access violation at address 'ilbridge.exe' (offset 3BA1BF). Read of address 0000000000000088.
```
and sometimse i get 3-4 of them back to back
sometimes only one
and my cpu usage stays high until i end task the `ilbridge.exe` process
