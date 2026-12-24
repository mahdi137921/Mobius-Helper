# Phase 1: ISP flasher, raw probe, new web app

[New][`programmer/programmer.ino`]
```cpp
// LED Pro Micro as an ISP flasher for the input Pro Micro. Driven by flash.ps1.
// 10->RST, 16->16, 14->14, 15->15, VCC->VCC, GND->GND
const int RST_PIN = 10, MOSI_PIN = 16, MISO_PIN = 14, SCK_PIN = 15;

byte xfer(byte out) {
  byte in = 0;
  for (int i = 7; i >= 0; i--) {
    digitalWrite(MOSI_PIN, (out >> i) & 1);
    delayMicroseconds(5);
    digitalWrite(SCK_PIN, HIGH);
    delayMicroseconds(5);
    in = (in << 1) | digitalRead(MISO_PIN);
    digitalWrite(SCK_PIN, LOW);
  }
  return in;
}

byte send4(byte a, byte b, byte c, byte d) {
  xfer(a); xfer(b); xfer(c);
  return xfer(d);
}

bool enter() {
  pinMode(RST_PIN, OUTPUT); pinMode(MOSI_PIN, OUTPUT);
  pinMode(SCK_PIN, OUTPUT); pinMode(MISO_PIN, INPUT);
  digitalWrite(SCK_PIN, LOW);
  digitalWrite(RST_PIN, HIGH); delay(5);
  digitalWrite(RST_PIN, LOW); delay(25);
  xfer(0xAC); xfer(0x53);
  byte echo = xfer(0);
  xfer(0);
  return echo == 0x53;
}

void release() {
  pinMode(RST_PIN, INPUT); pinMode(MOSI_PIN, INPUT); pinMode(SCK_PIN, INPUT);
}

byte nib(char c) { return c <= '9' ? c - '0' : (c & 0xDF) - 'A' + 10; }
byte hexAt(const String &s, int i) { return (nib(s[i]) << 4) | nib(s[i + 1]); }

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(2000);
}

void loop() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s == "E") {
    if (!enter() || send4(0x30, 0, 0, 0) != 0x1E || send4(0x30, 0, 1, 0) != 0x95 || send4(0x30, 0, 2, 0) != 0x87) {
      release();
      Serial.println("ERR no ATmega32U4 found");
      return;
    }
    send4(0xAC, 0x80, 0, 0);  // chip erase
    delay(20);
    release();
    Serial.println(enter() ? "OK" : "ERR after erase");
  } else if (s.length() == 261 && s[0] == 'P') {
    unsigned int word0 = ((hexAt(s, 1) << 8) | hexAt(s, 3)) >> 1;
    for (byte i = 0; i < 64; i++) {
      send4(0x40, 0, i, hexAt(s, 5 + i * 4));
      send4(0x48, 0, i, hexAt(s, 7 + i * 4));
    }
    send4(0x4C, word0 >> 8, word0 & 0xFF, 0);
    delay(10);
    for (byte i = 0; i < 64; i++) {
      unsigned int w = word0 + i;
      if (send4(0x20, w >> 8, w & 0xFF, 0) != hexAt(s, 5 + i * 4) ||
          send4(0x28, w >> 8, w & 0xFF, 0) != hexAt(s, 7 + i * 4)) {
        Serial.println("ERR verify");
        return;
      }
    }
    Serial.println("OK");
  } else if (s == "X") {
    release();
    Serial.println("OK");
  } else {
    Serial.println("ERR bad command");
  }
}
```

[New][`flash.ps1`]
```powershell
param([Parameter(Mandatory)][string]$Port, [Parameter(Mandatory)][string]$App)
$ErrorActionPreference = "Stop"

function Read-Hex($path) {
  $mem = New-Object byte[] 32768
  for ($i = 0; $i -lt 32768; $i++) { $mem[$i] = 255 }
  foreach ($line in Get-Content $path) {
    if (-not $line.StartsWith(":")) { continue }
    $n = [Convert]::ToInt32($line.Substring(1, 2), 16)
    $a = [Convert]::ToInt32($line.Substring(3, 4), 16)
    if ($line.Substring(7, 2) -ne "00") { continue }
    for ($i = 0; $i -lt $n; $i++) { $mem[$a + $i] = [Convert]::ToByte($line.Substring(9 + 2 * $i, 2), 16) }
  }
  return ,$mem
}

$mem = Read-Hex (Resolve-Path $App)
for ($i = 0x7000; $i -lt 0x8000; $i++) { if ($mem[$i] -ne 255) { throw "App is too big or includes a bootloader" } }
$backup = Read-Hex (Join-Path $PSScriptRoot "flash.hex")
[Array]::Copy($backup, 0x7000, $mem, 0x7000, 0x1000)   # keep the original bootloader

$p = New-Object System.IO.Ports.SerialPort $Port, 115200
$p.DtrEnable = $true; $p.ReadTimeout = 5000; $p.NewLine = "`n"
$p.Open()
function Send($cmd) {
  $p.WriteLine($cmd)
  $r = $p.ReadLine().Trim()
  if ($r -ne "OK") { throw "Programmer said: $r" }
}
try {
  Send "E"
  for ($a = 0; $a -lt 32768; $a += 128) {
    $chunk = $mem[$a..($a + 127)]
    if (-not ($chunk | Where-Object { $_ -ne 255 })) { continue }
    Send ("P{0:X4}{1}" -f $a, (($chunk | ForEach-Object { $_.ToString("X2") }) -join ""))
  }
  Send "X"
  "Flashed and verified."
} finally { $p.Close() }
```

[New][`controller_probe/controller_probe.ino`]
```cpp
// Input Pro Micro: stream raw values on TX (Serial1), 57600 baud.
// Line: R, A0 mux x16, A2 mux x4, A1 mux x16, pin 6 mux x10
const byte SEL[4] = {2, 3, 4, 5};

void pick(byte ch) {
  for (byte i = 0; i < 4; i++) digitalWrite(SEL[i], (ch >> i) & 1);
  delayMicroseconds(10);
}

void analogBank(byte pin, byte count) {
  for (byte ch = 0; ch < count; ch++) {
    pick(ch);
    analogRead(pin);  // let the ADC settle
    Serial1.print(',');
    Serial1.print(analogRead(pin));
  }
}

void setup() {
  for (byte i = 0; i < 4; i++) pinMode(SEL[i], OUTPUT);
  pinMode(6, INPUT);
  Serial1.begin(57600);
}

void loop() {
  Serial1.print('R');
  analogBank(A0, 16);
  analogBank(A2, 4);
  analogBank(A1, 16);
  for (byte ch = 0; ch < 10; ch++) {
    pick(ch);
    Serial1.print(',');
    Serial1.print(digitalRead(6));
  }
  Serial1.println();
  delay(15);
}
```

[New][`controller_probe.md`]
```markdown
# Controller probe

Sends raw readings from the input Pro Micro through a USB-to-serial adapter.

## Wiring when running (adapter to input board)
| Adapter | Pro Micro |
|---|---|
| GND (black) | GND |
| 5V (red) | VCC |
| RXD (green) | TXO (pin 1) |

The adapter's TXD is not needed. Remove the ISP wires and any other power first.
This assumes a 5 V, 16 MHz board.

## Format (57600 baud)
`R` followed by 46 comma-separated values:
0-15 = A0 mux, 16-19 = A2 mux, 20-35 = A1 mux, 36-45 = pin 6 mux (digital).
The control-to-channel mapping is made in the web app and saved in the browser.
```

[New][`looper-controller-midi.html`]
```html
<!doctype html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Looper controller</title>
<style>
:root{color-scheme:dark}
body{margin:0;background:radial-gradient(circle at top,#232a3a,#0d0f14 70%) fixed;color:#e9e7e0;font:13px system-ui,sans-serif;padding:18px}
.bar{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-bottom:12px}
button,input[type=number]{background:#2b3244;color:inherit;border:1px solid #3d465c;border-radius:8px;padding:7px 11px}
button{cursor:pointer}button:hover{border-color:#7aa2ff}
input[type=number]{width:64px}
#wiz{display:none;background:#33290f;border:1px solid #a98a2a;border-radius:10px;padding:12px;margin-bottom:12px}
.scroll{overflow-x:auto}
#dev{min-width:980px;background:linear-gradient(#1c212d,#141821);border:1px solid #353d52;border-radius:22px;padding:22px;box-shadow:0 20px 60px #0009}
.row{display:flex;justify-content:space-between;align-items:center;margin-bottom:18px}
.col{display:flex;flex-direction:column;align-items:center;gap:8px;width:112px}
.cap{color:#8d94a8;font-size:11px}
.led{width:13px;height:13px;border-radius:50%;background:#333a4a}
.ring{position:relative;width:96px;height:44px}.ring .led{position:absolute}
.knob{width:52px;height:52px;border-radius:50%;cursor:ns-resize;touch-action:none;background:conic-gradient(from 225deg,#7aa2ff calc(var(--v)*270deg),#2f3648 0 270deg,#0000 0);position:relative}
.knob.big{width:88px;height:88px}
.knob i{position:absolute;inset:7px;border-radius:50%;background:radial-gradient(circle at 35% 30%,#444d64,#181c26);transform:rotate(calc(var(--v)*270deg - 135deg))}
.knob i:after{content:"";position:absolute;left:calc(50% - 2px);top:4px;width:4px;height:30%;border-radius:2px;background:#fff}
.pad{width:72px;height:72px;border-radius:50%;background:radial-gradient(#111520,#242a39);border:1px solid #414a62;position:relative;touch-action:none;cursor:grab}
.dot{position:absolute;left:22px;top:22px;width:28px;height:28px;border-radius:50%;background:radial-gradient(circle at 35% 30%,#8b95b0,#343b50);pointer-events:none}
.dot.push{background:#7aa2ff}
.fader{writing-mode:vertical-lr;direction:rtl;height:130px;accent-color:#7aa2ff}
#stats,#raw,#log{color:#8d94a8;margin-top:8px}
#raw{font:11px monospace;word-break:break-all}
#log{height:90px;overflow:auto}
</style></head><body>
<div class="bar">
<button id="midi">Connect MIDI</button><button id="usb">Connect LEDs</button>
<button id="probe">Connect controller</button><button id="map">Map controls</button>
<button id="mic">Test mic signal</button>
<label>BPM <input id="bpm" type="number" value="100"></label>
<label>Hold ms <input id="hold" type="number" value="1000" step="100"></label>
<label>Press % <input id="hi" type="number" value="90"></label>
<label>Release % <input id="lo" type="number" value="10"></label>
</div>
<div id="wiz"><b id="ask"></b> Hold it there and press Space.
<button id="cap">Capture</button> <button id="skip">Skip</button> <button id="stop">Finish</button></div>
<div class="scroll"><div id="dev">
<div class="row" id="top"></div><div class="row" id="mid"></div><div class="row" id="faders"></div>
<div class="row" id="rings"></div><div class="row" id="pads"></div>
</div></div>
<div id="stats"></div><div id="raw"></div><div id="log"></div>
<script>
const $=id=>document.getElementById(id), leds=[], sticks=[], pots=[], flashes=[];
const el=(tag,cls,parent,text)=>{const e=document.createElement(tag);e.className=cls;if(text)e.textContent=text;parent.append(e);return e};
const led=(n,p)=>{leds[n]=el('div','led',p);leds[n].title='LED '+n};
const log=m=>{el('div','',$('log'),m);$('log').scrollTop=1e6};
const clamp=(v,a,b)=>Math.min(b,Math.max(a,v));
const tracks=Array.from({length:8},()=>({s:'empty',t0:0,len:0,pos:0,armed:false,fx:false}));
const fx={mic:{ch:0,config:false},track:{ch:0,config:false}};
const beat=()=>60000/(+$('bpm').value||100);
const ringIds=i=>[1,2,3,4].map(n=>i*4+n);
const flash=(ids,color,ms=300,delay=0)=>{const t=performance.now()+delay;flashes.push({ids,color,from:t,to:t+ms})};
let live=false,toMobius,toFL;
const tap=n=>{if(toMobius){toMobius.send([0x90,n,127]);toMobius.send([0x80,n,0],performance.now()+50)}};
const cc=(n,v)=>{if(toFL)toFL.send([0xB1,n,v])};

// ---------- actions ----------
function record(k){k.s='rec';k.t0=performance.now();k.armed=false}
function finish(k){k.len=Math.max(1,Math.round((performance.now()-k.t0)/beat()));k.s='play';k.t0=performance.now()}
function trackAct(i,a){
 const k=tracks[i],r=ringIds(i);
 if(a==='Push press'){k.fx=!k.fx;cc(50+i,k.fx?127:0);flash(r,k.fx?[255,255,255]:[255,80,0]);return}
 if(a==='Down hold')[0,400].forEach(d=>flash(r,[255,0,0],200,d));
 if(a==='Left press')flash(r,[80,200,255]);
 if(a==='Right press')flash(r,[170,60,255]);
 if(live){
  const n={'Up press':k.s==='empty'||k.s==='rec'?0:1,'Down press':2,'Down hold':3,'Left press':4,'Right press':5}[a];
  if(n!==undefined)tap(i*8+n);
  return;
 }
 if(a==='Up press'){if(k.s==='empty')record(k);else if(k.s==='rec')finish(k);else k.s=k.s==='dub'?'play':'dub'}
 else if(a==='Up hold'){if(k.s==='empty')k.armed=!k.armed}
 else if(a==='Down press'){if(k.s==='mute')k.s='play';else if(k.s==='play'||k.s==='dub')k.s='mute'}
 else if(a==='Down hold'){k.s='empty';k.armed=false}
}
function bigAct(side,a){
 const f=fx[side],ids=side==='mic'?[41,42]:[34,33];
 const code=['Up press','Down press','Left press','Right press','Push press','Push hold'].indexOf(a);
 if(code>=0)cc((side==='mic'?60:70)+code,127);
 if(a==='Push press')f.config=!f.config;
 else if(a==='Left press'||a==='Right press'){
  const left=a==='Left press';
  if(f.config)flash(ids,left?[255,255,255]:[255,80,0]);else f.ch=(f.ch+(left?2:1))%3;
 }
}

// ---------- controls ----------
function makeStick(parent,name,handler){
 const pad=el('div','pad',parent),dot=el('div','dot',pad);
 const s={name,handler,dot,x:0,y:0,push:false,drag:false,dir:null};
 let sx,sy,moved,timer;
 pad.onpointerdown=e=>{pad.setPointerCapture(e.pointerId);s.drag=true;moved=false;sx=e.clientX;sy=e.clientY;timer=setTimeout(()=>s.push=true,150)};
 pad.onpointermove=e=>{
  if(!s.drag)return;
  const dx=(e.clientX-sx)/30,dy=(e.clientY-sy)/30;
  if(!moved&&Math.hypot(dx,dy)<.3)return;
  if(!moved){moved=true;clearTimeout(timer);s.push=false}
  s.x=clamp(dx,-1,1);s.y=clamp(-dy,-1,1);
 };
 const end=quick=>{
  if(!s.drag)return;
  clearTimeout(timer);s.drag=false;s.x=s.y=0;
  if(quick&&!moved&&!s.push){s.push=true;setTimeout(()=>s.push=false,60)}else s.push=false;
 };
 pad.onpointerup=()=>end(true);pad.onpointercancel=()=>end(false);
 sticks.push(s);return s;
}
function gesture(s,now){
 const hi=$('hi').value/100,lo=$('lo').value/100;
 const fire=k=>{const a=s.dir+' '+k;log(s.name+': '+a);s.handler(a)};
 if(!s.dir){
  const d=s.push?'Push':s.y>=hi?'Up':s.y<=-hi?'Down':s.x<=-hi?'Left':s.x>=hi?'Right':null;
  if(d){s.dir=d;s.since=now;s.held=false}
 }else if(s.dir==='Push'?!s.push:Math.hypot(s.x,s.y)<=lo){
  if(!s.held)fire('press');
  s.dir=null;
 }else if(!s.held&&now-s.since>=+$('hold').value){s.held=true;fire('hold')}
}
function setPot(i,v){
 const p=pots[i];
 if(v===p.v)return;
 p.v=v;cc(20+i,v);
 if(p.input)p.input.value=v;else p.el.style.setProperty('--v',v/127);
}
function makeKnob(i,parent,name,big){
 const k=el('div','knob'+(big?' big':''),parent);el('i','',k);k.title=name;k.style.setProperty('--v',0);
 pots[i]={name,el:k,v:0};
 let y,start;
 k.onpointerdown=e=>{k.setPointerCapture(e.pointerId);y=e.clientY;start=pots[i].v};
 k.onpointermove=e=>{if(k.hasPointerCapture(e.pointerId))setPot(i,Math.round(clamp(start+y-e.clientY,0,127)))};
}

// ---------- layout ----------
const big=['mic','track'].map((side,n)=>{
 const c=el('div','col',$('top'));
 makeKnob(n,c,side+' big knob',true);led(n?33:42,c);
 const holder=el('div','col',c);led(n?34:41,c);el('div','cap',c,side+' effects');
 return {side,holder};
});
[40,39,38,37,36,35].forEach((n,i)=>{const c=el('div','col',$('mid'));makeKnob(2+i,c,(i<3?'mic':'track')+' send '+(i%3+1));led(n,c)});
tracks.forEach((_,i)=>{
 const f=el('input','fader',el('div','col',$('faders')));f.type='range';f.max=127;f.value=0;
 pots[8+i]={name:'slider '+(i+1),input:f,v:0};f.oninput=()=>{pots[8+i].v=+f.value;cc(28+i,+f.value)};
 const col=el('div','col',$('rings')),ring=el('div','ring',col);
 [[4,28],[24,4],[58,4],[78,28]].forEach(([x,y],j)=>{led(i*4+j+1,ring);leds[i*4+j+1].style.cssText=`left:${x}px;top:${y}px`});
 el('div','cap',col,'Track '+(i+1));
 makeStick(el('div','col',$('pads')),'Track '+(i+1),a=>trackAct(i,a));
});
big.forEach(b=>makeStick(b.holder,b.side+' stick',a=>bigAct(b.side,a)));
$('mic').onclick=()=>tracks.forEach(k=>{if(k.armed)record(k)});

// ---------- raw controller input and mapping ----------
let raw=null,map={stick:[],pot:[]},wiz=null;
try{map=JSON.parse(localStorage.looperMap)||map}catch(e){}
const save=()=>{try{localStorage.looperMap=JSON.stringify(map)}catch(e){}};
function axis(m){
 if(!m)return 0;
 const [j,rest,ext]=m,d=raw[j]-rest;
 const v=d*(ext-rest)>=0?d/(ext-rest):-d/((ext>rest?0:1023)-rest);
 return clamp(v||0,-1,1);
}
function applyRaw(){
 sticks.forEach((s,i)=>{
  const m=map.stick[i];
  if(!m||s.drag)return;
  s.y=axis(m.u);s.x=axis(m.r);
  s.push=!!m.p&&raw[m.p[0]]===m.p[1];
 });
 map.pot.forEach((m,i)=>{
  if(!m||(m.last!==undefined&&Math.abs(raw[m.j]-m.last)<6))return;
  m.last=raw[m.j];
  setPot(i,Math.round(clamp((raw[m.j]-m.lo)/(m.hi-m.lo),0,1)*127));
 });
}
const steps=[];
for(let i=0;i<10;i++)['u','r','p'].forEach(t=>steps.push([t,i]));
for(let i=0;i<16;i++)['lo','hi'].forEach(t=>steps.push([t,i]));
function ask(){
 if(!wiz||wiz.k>=steps.length){endMap();return}
 const [t,i]=steps[wiz.k],what={u:'push UP',r:'push RIGHT',p:'click DOWN',lo:'set to MINIMUM',hi:'set to MAXIMUM'}[t];
 $('ask').textContent=`${wiz.k+1}/${steps.length}: ${t==='lo'||t==='hi'?pots[i].name:sticks[i].name}: ${what}.`;
}
function endMap(){wiz=null;$('wiz').style.display='none';save()}
function capture(){
 if(!wiz)return;
 const [t,i]=steps[wiz.k];
 const best=(a,b,ref)=>{let j=a;for(let n=a;n<=b;n++)if(Math.abs(raw[n]-ref[n])>Math.abs(raw[j]-ref[j]))j=n;return j};
 if(t==='lo')wiz.low=[...raw];
 else if(t==='hi'){
  if(!wiz.low)return log('Capture the minimum first');
  const j=best(20,35,wiz.low);
  if(Math.abs(raw[j]-wiz.low[j])<500)return log('No change seen. Try again.');
  map.pot[i]={j,lo:wiz.low[j],hi:raw[j]};wiz.low=null;
 }else{
  const m=map.stick[i]||(map.stick[i]={});
  const [a,b]=t==='p'?[36,45]:i<8?[0,15]:[16,19],j=best(a,b,wiz.rest);
  if(Math.abs(raw[j]-wiz.rest[j])<(t==='p'?1:300))return log('No change seen. Try again.');
  m[t]=t==='p'?[j,raw[j]]:[j,wiz.rest[j],raw[j]];
 }
 wiz.k++;ask();
}
$('map').onclick=()=>{
 if(!raw)return log('Connect the controller first');
 $('map').blur();wiz={k:0,rest:[...raw]};map={stick:[],pot:[]};$('wiz').style.display='block';ask();
};
$('cap').onclick=()=>{capture();$('cap').blur()};
$('skip').onclick=()=>{if(wiz){wiz.k+=steps[wiz.k][0]==='lo'?2:1;ask()}};
$('stop').onclick=endMap;
document.onkeydown=e=>{if(wiz&&e.code==='Space'){e.preventDefault();if(!e.repeat)capture()}};
$('probe').onclick=async()=>{
 try{
  const port=await navigator.serial.requestPort();await port.open({baudRate:57600});
  const reader=port.readable.pipeThrough(new TextDecoderStream()).getReader();
  log('Controller connected');
  let buf='';
  for(;;){
   const {value,done}=await reader.read();
   if(done)break;
   const lines=(buf+value).split('\n');buf=lines.pop();
   for(const line of lines){
    const v=line.trim().split(',');
    if(v.shift()!=='R'||v.length!==46)continue;
    raw=v.map(Number);
    $('raw').textContent=`A0 ${raw.slice(0,16)} | A2 ${raw.slice(16,20)} | A1 ${raw.slice(20,36)} | D ${raw.slice(36)}`;
    if(!wiz)applyRaw();
   }
  }
 }catch(e){log('Controller: '+e.message)}
};
setInterval(()=>{const now=performance.now();if(!wiz)sticks.forEach(s=>gesture(s,now))},15);

// ---------- MIDI ----------
let ticks=0,clockAt=0,lastTick=0,beats=[],rawTicks=0,fromMobius=0;
function clock(e){
 const b=e.data[0],t=e.timeStamp;
 if(b===0xFA){ticks=0;beats=[];return}
 if(b!==0xF8)return;
 rawTicks++;
 if(t-lastTick<5)return;
 if(t-lastTick>500){ticks=0;beats=[]}
 lastTick=t;
 if(ticks++%24)return;
 clockAt=t;beats.push(t);
 if(beats.length>5)beats.shift();
 if(beats.length>1)$('bpm').value=Math.round(60000*(beats.length-1)/(t-beats[0]));
}
function feedback(e){
 fromMobius++;
 const [status,num,val]=e.data;
 if(status!==0xBF)return;
 if(num>=1&&num<=8){
  const k=tracks[num-1],s=['empty','rec','dub','mute','play'][val];
  if(s!==k.s){if(s==='rec')k.t0=performance.now();k.s=s}
 }else if(num>=11&&num<=18)tracks[num-11].pos=val;
}
$('midi').onclick=async()=>{
 try{
  const m=await navigator.requestMIDIAccess();
  const find=(list,name)=>[...list.values()].find(p=>p.name.includes(name));
  toMobius=find(m.outputs,'SimToMobius');toFL=find(m.outputs,'SimToFL');
  const from=find(m.inputs,'MobiusToSim'),fl=find(m.inputs,'FLClock');
  if(!toMobius||!toFL||!from)return log('Missing a loopMIDI port');
  from.onmidimessage=feedback;if(fl)fl.onmidimessage=clock;
  live=true;tracks.forEach(k=>{k.s='empty';k.pos=0;k.armed=false});
  log('MIDI connected');
 }catch(e){log('MIDI: '+e.message)}
};
setInterval(()=>{if(live)$('stats').textContent=`Last second: ${fromMobius} from Mobius, ${rawTicks} clock ticks`;fromMobius=rawTicks=0},1000);

// ---------- LEDs ----------
function frame(now){
 const c=Array(43).fill([0,0,0]),B=beat();
 tracks.forEach((k,i)=>{
  if(k.armed){c[i*4+1+Math.floor(now/150)%4]=[255,0,0];return}
  if(k.s==='empty')return;
  if(k.s==='mute'){ringIds(i).forEach(n=>c[n]=[0,60,255]);return}
  const b=(now-k.t0)/B,len=k.s==='rec'?4:k.len;
  const step=live&&k.s!=='rec'?Math.floor(k.pos/128*8)+1:Math.floor((b%len)/len*8)+1;
  const base={rec:[255,0,0],dub:[255,200,0],play:[0,255,0]}[k.s];
  const pulse=(clockAt?(now-clockAt)/B:b)%1<.25?1:.6;
  ringIds(i).forEach((n,j)=>{const level=step>=2*j+2?1:step===2*j+1?.4:0;c[n]=base.map(v=>v*level*pulse)});
 });
 [['mic',[40,39,38],42,41],['track',[37,36,35],33,34]].forEach(([side,small,knob,joy])=>{
  const f=fx[side];
  small.forEach((n,j)=>c[n]=j===f.ch?[0,180,255]:[25,35,45]);
  c[knob]=f.config?[255,0,200]:[0,180,255];
  c[joy]=f.config&&now%600<300?[255,0,200]:[60,60,60];
 });
 for(let i=flashes.length-1;i>=0;i--){
  const f=flashes[i];
  if(now>f.to)flashes.splice(i,1);else if(now>=f.from)f.ids.forEach(n=>c[n]=f.color);
 }
 return c;
}
$('usb').onclick=async()=>{
 try{
  const port=await navigator.serial.requestPort();await port.open({baudRate:115200});
  const w=port.writable.getWriter();log('LEDs connected');
  const timer=setInterval(()=>{
   if(w.desiredSize<=0)return;
   const c=frame(performance.now()),out=[0xAA,0x55];
   for(let n=1;n<=42;n++)out.push(...c[n].map(Math.round));
   w.write(new Uint8Array(out)).catch(()=>{clearInterval(timer);log('LEDs disconnected')});
  },33);
 }catch(e){log('LEDs: '+e.message)}
};
(function draw(){
 const c=frame(performance.now());
 leds.forEach((e,n)=>{const [r,g,b]=c[n],col=`rgb(${r},${g},${b})`,on=r+g+b>0;e.style.background=on?col:'';e.style.boxShadow=on?'0 0 12px '+col:''});
 sticks.forEach(s=>{s.dot.style.transform=`translate(${s.x*22}px,${-s.y*22}px)`;s.dot.classList.toggle('push',s.push)});
 requestAnimationFrame(draw);
})();
</script></body></html>
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- **Pro Micro #1 (inputs):** reads multiplexers, sends MIDI. Its micro USB port is
  ripped off. Firmware not dumped, pin mapping unknown. Original behaviour from
  memory: knobs and sliders sent CC, sticks sent notes from C5 up, plus serial debug.
```
```markdown
- **Pro Micro #1 (inputs):** micro USB port is ripped off. Original firmware dumped
  (`flash.hex`, `eeprom.hex` is blank). For now it is flashed over ISP and talks
  through a USB-to-serial adapter.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
### Dumping Pro Micro #1 (not done yet)
```
```markdown
### Dumping Pro Micro #1 (done with a custom ISP sketch; avrdude below failed)
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
## 5. Software architecture
```
```markdown
### Input board pins (from disassembling the original firmware)
- Mux select S0-S3: pins 2, 3, 4, 5 (shared).
- A0 mux ch 0-15: track stick axes. A2 mux ch 0-3: big stick axes.
- Pin 6 mux ch 0-9: stick pushes (original code treats 0 as pressed).
- A1 mux: initialised but never read; probably the 16 knobs and sliders.
- Which channel is which control is mapped in the web app (stored in the browser).

## 5. Software architecture
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `looper-controller-midi.html` | Main app: simulator, MIDI, LED output | In use |
```
```markdown
| `looper-controller-midi.html` | Main app: controls, mapping, MIDI, LEDs | New version, untested |
| `programmer/programmer.ino`, `flash.ps1` | Flash input board through LED board | Untested |
| `controller_probe/controller_probe.ino`, `controller_probe.md` | Raw input streaming | Untested |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- Firmware for Pro Micro #1, USB repair.
```
```markdown
- Standalone USB MIDI firmware for Pro Micro #1 (after FL/Patcher work), USB repair.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
5. Dump Pro Micro #1, map its pins, repair or replace it, write its firmware.
```
```markdown
5. Flash the probe, map controls, finish FL/Patcher, then write standalone firmware.
```

[End]
11 steps ok | New: 5, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 6 -> 6 files written, 0 deleted

---

# What to do

## 1. Apply
    python .apply.py patches\phase1.md . --dry
    python .apply.py patches\phase1.md .

## 2. Build the probe
Open `controller_probe/controller_probe.ino`, choose **Arduino Leonardo**, then
**Sketch > Export Compiled Binary**. Do not click Upload.

## 3. Turn the LED board into the flasher
Upload `programmer/programmer.ino` to the LED board. Close the Serial Monitor.

## 4. Flash the input board
Wire: 10->RST, 16->16, 14->14, 15->15, VCC->VCC, GND->GND. Then, with your port:

    powershell -ExecutionPolicy Bypass -File flash.ps1 -Port COM7 -App controller_probe\build\arduino.avr.leonardo\controller_probe.ino.hex

This erases the input board, writes the probe and puts your original bootloader
back. Wait for "Flashed and verified."

## 5. Restore the LED board
Remove the ISP wires and upload `led_receiver.ino` again.

## 6. Connect the input board
Follow `controller_probe.md`: GND, 5V to VCC, adapter RXD to TXO.

## 7. Run the app
Open the HTML in Chrome or Edge.
1. **Connect controller** and pick the adapter's port. The raw numbers should move.
2. Release all sticks, click **Map controls**, and follow the prompts with Space.
3. **Connect LEDs** and **Connect MIDI** as before.

To go back to the original firmware, run step 4 with a copy of `flash.hex` cut off
below address 0x7000, or ask for a restore option.