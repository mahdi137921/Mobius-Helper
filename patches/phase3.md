# Phase 3: Arduino IDE upload, saved mapping, config export, better sliders

[New][`arduino/hardware/looper/avr/boards.txt`]
```ini
looper.name=Looper Input (serial adapter)
looper.upload.tool=looperserial
looper.upload.tool.default=looperserial
looper.upload.maximum_size=28672
looper.upload.maximum_data_size=2560
looper.build.mcu=atmega32u4
looper.build.f_cpu=16000000L
looper.build.vid=0x2341
looper.build.pid=0x8036
looper.build.usb_product="Arduino Leonardo"
looper.build.board=AVR_LEONARDO
looper.build.core=arduino:arduino
looper.build.variant=arduino:leonardo
looper.build.extra_flags={build.usb_flags}
```

[New][`arduino/hardware/looper/avr/platform.txt`]
```ini
name=Looper Boards
version=1.0.0
tools.looperserial.upload.params.verbose=
tools.looperserial.upload.params.quiet=
tools.looperserial.upload.pattern=powershell -NoProfile -ExecutionPolicy Bypass -File "{runtime.platform.path}/flash_serial.ps1" -Port "{serial.port}" -App "{build.path}/{build.project_name}.hex"
```

[New][`install_board.ps1`]
```powershell
# Adds the "Looper Input" board to Arduino IDE. Run again if flash_serial.ps1 changes.
param([string]$Sketchbook = (Join-Path ([Environment]::GetFolderPath("MyDocuments")) "Arduino"))
$ErrorActionPreference = "Stop"
$dst = Join-Path $Sketchbook "hardware\looper\avr"
New-Item -ItemType Directory -Force $dst | Out-Null
Copy-Item "$PSScriptRoot\arduino\hardware\looper\avr\*", "$PSScriptRoot\flash_serial.ps1" $dst -Force
"Installed to $dst. Restart Arduino IDE."
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```html
button,input[type=number]{
```
```html
button,select,input[type=number]{
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```css
.fader{writing-mode:vertical-lr;direction:rtl;height:130px;accent-color:#7aa2ff}
```
```css
.fader{width:40px;height:150px;position:relative;cursor:ns-resize;touch-action:none}
.fader:before,.fader:after{content:"";position:absolute;border-radius:4px}
.fader:before{left:16px;width:8px;top:0;bottom:0;background:#080a0f;box-shadow:inset 0 0 4px #000}
.fader:after{left:18px;width:4px;bottom:2px;height:calc(var(--v)*(100% - 4px));background:#7aa2ff;box-shadow:0 0 8px #7aa2ff}
.fader i{position:absolute;z-index:1;left:2px;width:34px;height:18px;bottom:calc(var(--v)*(100% - 20px));border:1px solid #6d7892;border-radius:5px;background:linear-gradient(#59637b,#39415a 44%,#fff 44% 56%,#39415a 56%,#232a3b);box-shadow:0 4px 8px #000a}
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```html
<button id="probe">Connect controller</button><button id="map">Map controls</button>
```
```html
<button id="probe">Connect controller</button><select id="one"></select><button id="map">Map controls</button>
<button id="export">Export config</button>
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
 if(p.input)p.input.value=v;else p.el.style.setProperty('--v',v/127);
```
```javascript
 p.el.style.setProperty('--v',v/127);p.val.textContent=v;
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
function makeKnob(i,parent,name,big){
 const k=el('div','knob'+(big?' big':''),parent);el('i','',k);k.title=name;k.style.setProperty('--v',0);
 pots[i]={name,el:k,v:0};
```
```javascript
function addPot(i,e,parent,name){
 el('i','',e);e.title=name;e.style.setProperty('--v',0);
 pots[i]={name,el:e,v:0,val:el('div','cap',parent)};
 pots[i].val.textContent=0;
}
function makeFader(i,parent,name){
 const f=el('div','fader',parent);addPot(i,f,parent,name);
 const move=e=>{const r=f.getBoundingClientRect();setPot(i,Math.round(clamp((r.bottom-10-e.clientY)/(r.height-20),0,1)*127))};
 f.onpointerdown=e=>{f.setPointerCapture(e.pointerId);move(e)};
 f.onpointermove=e=>{if(f.hasPointerCapture(e.pointerId))move(e)};
}
function makeKnob(i,parent,name,big){
 const k=el('div','knob'+(big?' big':''),parent);addPot(i,k,parent,name);
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
makeKnob(2+i,c,(i<3?'mic':'track')+' send '+(i%3+1));led(n,c)});
```
```javascript
makeKnob(2+i,c,(i<3?'mic':'track')+' send '+(i%3+1));el('div','cap',c,(i<3?'Mic':'Track')+' FX '+(i%3+1)+' send');led(n,c)});
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
 const f=el('input','fader',el('div','col',$('faders')));f.type='range';f.max=127;f.value=0;
 pots[8+i]={name:'slider '+(i+1),input:f,v:0};f.oninput=()=>{pots[8+i].v=+f.value;cc(28+i,+f.value)};
```
```javascript
 makeFader(8+i,el('div','col',$('faders')),'slider '+(i+1));
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
try{map=JSON.parse(localStorage.looperMap)||map}catch(e){}
const save=()=>{try{localStorage.looperMap=JSON.stringify(map)}catch(e){}};
```
```javascript
try{const m=JSON.parse(localStorage.looperMap);if(m&&m.stick&&m.pot)map=m}catch(e){}
map.pot.forEach(m=>{if(m)delete m.last});
const save=()=>{try{localStorage.looperMap=JSON.stringify(map)}catch(e){log('Save failed: '+e.message)}};
['bpm','hold','hi','lo'].forEach(id=>{
 try{const v=localStorage.getItem('looper.'+id);if(v!==null)$(id).value=v}catch(e){}
 $(id).addEventListener('change',()=>{try{localStorage.setItem('looper.'+id,$(id).value)}catch(e){}});
});
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
 if(!wiz||wiz.k>=steps.length){endMap();return}
 const [t,i]=steps[wiz.k],
```
```javascript
 if(!wiz||wiz.k>=wiz.list.length){endMap();return}
 const [t,i]=wiz.list[wiz.k],
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
${wiz.k+1}/${steps.length}
```
```javascript
${wiz.k+1}/${wiz.list.length}
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
 const [t,i]=steps[wiz.k];
```
```javascript
 const [t,i]=wiz.list[wiz.k];
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
 wiz.k++;ask();
```
```javascript
 wiz.k++;save();ask();
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
 $('map').blur();wiz={k:0,rest:[...raw]};map={stick:[],pot:[]};$('wiz').style.display='block';ask();
```
```javascript
 $('map').blur();const one=$('one').value;
 wiz={k:0,rest:[...raw],list:steps.filter(([t,i])=>!one||one===(t==='lo'||t==='hi'?'pot':'stick')+i)};
 $('wiz').style.display='block';ask();
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
wiz.k+=steps[wiz.k][0]
```
```javascript
wiz.k+=wiz.list[wiz.k][0]
```

[Edit][ReplaceWith][`looper-controller-midi.html`]
```javascript
$('stop').onclick=endMap;
```
```javascript
$('stop').onclick=endMap;
$('one').append(new Option('All controls',''),...sticks.map((s,i)=>new Option(s.name,'stick'+i)),...pots.map((p,i)=>new Option(p.name,'pot'+i)));
$('export').onclick=()=>{
 const cfg={version:1,
  channels:'0-15 A0 mux, 16-19 A2 mux, 20-35 A1 mux, 36-45 pin 6 mux',
  format:'up/right: [channel, rest, full]. push: [channel, pressed value]',
  settings:{holdMs:+$('hold').value,pressPercent:+$('hi').value,releasePercent:+$('lo').value},
  sticks:sticks.map((s,i)=>{const m=map.stick[i]||{};return {name:s.name,up:m.u||null,right:m.r||null,push:m.p||null}}),
  pots:pots.map((p,i)=>{const m=map.pot[i];return {name:p.name,cc:20+i,map:m?{channel:m.j,min:m.lo,max:m.hi}:null}})
 };
 const a=document.createElement('a');
 a.href=URL.createObjectURL(new Blob([JSON.stringify(cfg,null,1)],{type:'application/json'}));
 a.download='looper-config.json';a.click();
 setTimeout(()=>URL.revokeObjectURL(a.href),1000);
};
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `bootloader/`, `flash_serial.ps1` | Upload input board through the adapter | Compiled, untested |
```
```markdown
| `bootloader/`, `flash_serial.ps1` | Upload input board through the adapter | Working |
| `arduino/`, `install_board.ps1` | Upload from Arduino IDE through the adapter | Untested |
```

[End]
19 steps ok | New: 3, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 16 -> 5 files written, 0 deleted

---

# What to do

## 1. Apply
    python .apply.py patches\phase3.md . --dry
    python .apply.py patches\phase3.md .

## 2. Add the board to Arduino IDE (once)
    powershell -ExecutionPolicy Bypass -File .\install_board.ps1

If your sketchbook is not `Documents\Arduino`, check **File > Preferences >
Sketchbook location** and add `-Sketchbook "that\folder"`.

## 3. Upload from the IDE
1. Restart Arduino IDE. In the web app, reload the page so it releases the COM port.
2. **Tools > Board > Looper Boards > Looper Input (serial adapter)**.
3. **Tools > Port > COM9**.
4. Click **Upload**. It should end with "Uploaded and verified."

No new bootloader and no ISP wires are needed. Sketches must keep `checkBoot()`.
If one without it is stuck, unplug the 5V wire and plug it back while it says
"Waiting for the board".

## 4. Web app
- Reload it. The mapping now saves after every capture.
- To redo one control, pick it in the list next to **Map controls**.
  With **All controls**, **Skip** keeps the saved value.
- **Export config** downloads `looper-config.json`.

## The send knobs
These are your 6 small knobs. **Mic FX 1-3 send** sets how much mic goes into each
mic effect (mixer inserts 16-18). **Track FX 1-3 send** sets how much of Track FX In
goes into each track effect (inserts 11-13). They send CC 22-27.
Mapping already asks for MINIMUM and MAXIMUM on each of them (steps 35-46 of 62).
