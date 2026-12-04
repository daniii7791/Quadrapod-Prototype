#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>


const char* AP_SSID = "QuadrupedTest";
const char* AP_PASS = "servo123";

const int   SERVO_FREQ = 50;
const int   US_MIN = 600, US_MAX = 2400;   
const int   ANG_MIN = 10, ANG_MAX = 170;   


enum { BR_KNEE=0, BR_HIP=1, BL_HIP=2, BL_KNEE=3, FR_HIP=4, FR_KNEE=5, FL_HIP=6, FL_KNEE=7 };

const float STAND[8] = {125, 90, 90, 50, 90, 50, 90, 120};
const float LAY[8]   = { 28, 90, 90,150, 90,150, 90,  28};


struct Leg { uint8_t hip, knee; int8_t hipDir, kneeDir; };
Leg legs[4] = {
  {FR_HIP, FR_KNEE, +1, +1},  
  {FL_HIP, FL_KNEE, -1, -1},  
  {BR_HIP, BR_KNEE, +1, -1},  
  {BL_HIP, BL_KNEE, -1, +1},  
};

const float LEG_PHASE[4] = {0.0, 0.5, 0.5, 0.0};


float stride = 20;   
float lift   = 50;  
float period = 600;  
const float SWING_FRAC = 0.5;  
float turnCycles = 4;          
int8_t turnDir = 0;             
unsigned long walkEnd = 0;     


Adafruit_PWMServoDriver pwm(0x40);
WebServer server(80);
float cur[8], target[8];
bool walking = false;
unsigned long walkStart = 0, lastTick = 0;


void writeServo(uint8_t ch, float ang) {
  ang = constrain(ang, ANG_MIN, ANG_MAX);
  cur[ch] = ang;
  float us = US_MIN + (US_MAX - US_MIN) * ang / 180.0;
  pwm.setPWM(ch, 0, (uint16_t)(us * 4096.0 / 20000.0));
}
void setTargets(const float* p) { for (int i=0;i<8;i++) target[i]=p[i]; }


void rampStep() {
  for (int i=0;i<8;i++) {
    float d = target[i]-cur[i];
    if (fabs(d) > 0.5) writeServo(i, cur[i] + constrain(d, -3, 3));
  }
}


void gaitStep() {
  float t = fmod((millis() - walkStart) / period, 1.0);
  for (int L=0; L<4; L++) {
    float p = fmod(t + LEG_PHASE[L], 1.0);
    float hipOff, kneeOff;
    if (p < SWING_FRAC) {               
      float s = p / SWING_FRAC;
      hipOff  = -stride + 2*stride*s;
      kneeOff = lift * sin(PI * s);
    } else {                             
      float s = (p - SWING_FRAC) / (1 - SWING_FRAC);
      hipOff  = stride - 2*stride*s;
      kneeOff = 0;
    }
    Leg& g = legs[L];
 
   
    bool rightLeg = (L == 0 || L == 2);
    if ((turnDir > 0 && rightLeg) || (turnDir < 0 && !rightLeg)) hipOff = -hipOff;
    writeServo(g.hip,  STAND[g.hip]  + g.hipDir  * hipOff);
    writeServo(g.knee, STAND[g.knee] + g.kneeDir * kneeOff);
  }
}


struct Frame { uint16_t ms; int8_t o[4][2]; };

#define LEAN {0,35},{0,85}  
const Frame WAVE_SEQ[] = {
  {600, {{0,  0},{0,0},LEAN}},  
  {500, {{0, 90},{0,0},LEAN}},  
  {300, {{0,120},{0,0},LEAN}},  
  {300, {{0, 60},{0,0},LEAN}},   
  {300, {{0,120},{0,0},LEAN}},
  {300, {{0, 60},{0,0},LEAN}},
  {300, {{0,120},{0,0},LEAN}},
  {300, {{0, 60},{0,0},LEAN}},
  {500, {{0,  0},{0,0},LEAN}},  
  {600, {{0,  0},{0,0},{0,0},{0,0}}},  
};
#undef LEAN
const int WAVE_N = sizeof(WAVE_SEQ) / sizeof(Frame);
bool waving = false;
int frameIdx = 0;
unsigned long frameStart = 0;
float frameFrom[8];

void startWave() {
  walking = false;
  for (int i=0;i<8;i++) frameFrom[i] = cur[i];
  frameIdx = 0; frameStart = millis(); waving = true;
}

void waveStep() {
  const Frame& f = WAVE_SEQ[frameIdx];
  float t = min(1.0f, (millis() - frameStart) / (float)f.ms);
  t = t * t * (3 - 2 * t);                  
  float goal[8];
  for (int i=0;i<8;i++) goal[i] = STAND[i];
  for (int L=0; L<4; L++) {
    goal[legs[L].hip]  += legs[L].hipDir  * f.o[L][0];
    goal[legs[L].knee] += legs[L].kneeDir * f.o[L][1];
  }
  for (int i=0;i<8;i++) writeServo(i, frameFrom[i] + (goal[i] - frameFrom[i]) * t);
  if (t >= 1) {
    for (int i=0;i<8;i++) frameFrom[i] = goal[i];
    frameStart = millis();
    if (++frameIdx >= WAVE_N) { waving = false; setTargets(STAND); }
  }
}

// ---------- Web page ----------
const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Quadruped</title><style>
body{font-family:sans-serif;background:#111;color:#eee;margin:0;padding:12px;max-width:520px}
h2{margin:6px 0}button{font-size:18px;padding:12px;margin:4px;border:0;border-radius:8px;background:#333;color:#fff;flex:1}
.row{display:flex;flex-wrap:wrap}.go{background:#2a7}.stop{background:#c33}
.s{margin:8px 0}.s label{display:flex;justify-content:space-between}input[type=range]{width:100%}
fieldset{border:1px solid #444;border-radius:8px;margin:10px 0}#st{color:#8c8}
</style></head><body>
<h2>Quadruped Control</h2><div id="st">ready</div>
<div class="row"><button class="go" onclick="cmd('/walk?on=1')">Walk Fwd</button>
<button class="stop" onclick="cmd('/walk?on=0')">STOP</button></div>
<div class="row"><button onclick="cmd('/turn?dir=l')">&#8634; Left 90&deg;</button>
<button onclick="cmd('/turn?dir=r')">Right 90&deg; &#8635;</button></div>
<div class="row"><button onclick="cmd('/pose?n=stand')">Stand</button>
<button onclick="cmd('/pose?n=lay')">Lay</button>
<button onclick="cmd('/wave')">Wave</button></div>
<fieldset><legend>Gait</legend><div id="gait"></div></fieldset>
<fieldset><legend>Servos (manual — stops walking)</legend><div id="sv"></div></fieldset>
<script>
const N=["BR Knee","BR Hip","BL Hip","BL Knee","FR Hip","FR Knee","FL Hip","FL Knee"];
const G=[["stride",0,40],["lift",0,50],["period",300,2000],["turnCycles",1,12]];
let tm={};
function cmd(u){fetch(u).then(r=>r.text()).then(t=>{st.textContent=t;if(u.startsWith('/pose'))setTimeout(load,1500)})}
function deb(k,u){clearTimeout(tm[k]);tm[k]=setTimeout(()=>cmd(u),60)}
function slider(par,id,lbl,min,max,val,url){
 par.insertAdjacentHTML('beforeend',`<div class="s"><label>${lbl}<b id="v${id}">${val}</b></label>
 <input type="range" min="${min}" max="${max}" value="${val}" id="r${id}"></div>`);
 document.getElementById('r'+id).oninput=e=>{document.getElementById('v'+id).textContent=e.target.value;deb(id,url(e.target.value))}}
function load(){fetch('/state').then(r=>r.json()).then(s=>{sv.innerHTML='';gait.innerHTML='';
 s.a.forEach((a,i)=>slider(sv,'c'+i,'CH'+i+' '+N[i],10,170,Math.round(a),v=>`/set?ch=${i}&a=${v}`));
 G.forEach(([k,mn,mx])=>slider(gait,k,k,mn,mx,Math.round(s[k]),v=>`/params?${k}=${v}`));})}
load();
</script></body></html>)HTML";

void handleState() {
  String j = "{\"a\":[";
  for (int i=0;i<8;i++){ j += String(cur[i],1); if(i<7) j+=","; }
  j += "],\"stride\":"+String(stride)+",\"lift\":"+String(lift)+",\"period\":"+String(period)+",\"turnCycles\":"+String(turnCycles)+"}";
  server.send(200, "application/json", j);
}

void setup() {
  Serial.begin(115200);
  Wire.begin();                  
  pwm.begin();
  pwm.setOscillatorFrequency(25000000);
  pwm.setPWMFreq(SERVO_FREQ);
  delay(10);
  for (int i=0;i<8;i++) writeServo(i, STAND[i]);   
  setTargets(STAND);

  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.print("AP IP: "); Serial.println(WiFi.softAPIP());

  server.on("/", []{ server.send_P(200, "text/html", PAGE); });
  server.on("/state", handleState);
  server.on("/set", []{
    int ch = server.arg("ch").toInt(); float a = server.arg("a").toFloat();
    if (ch<0 || ch>7) { server.send(400,"text/plain","bad ch"); return; }
    walking = false; waving = false; target[ch] = constrain(a, ANG_MIN, ANG_MAX); writeServo(ch, target[ch]);
    server.send(200,"text/plain","CH"+String(ch)+"="+String(target[ch],0));
  });
  server.on("/wave", []{ startWave(); server.send(200,"text/plain","waving"); });
  server.on("/pose", []{
    walking = false; waving = false;
    if (server.arg("n")=="lay") setTargets(LAY); else setTargets(STAND);
    server.send(200,"text/plain","pose: "+server.arg("n"));
  });
  server.on("/walk", []{
    bool on = server.arg("on")=="1";
    waving = false;
    turnDir = 0; walkEnd = 0;
    if (on && !walking) {
      for (int i=0;i<8;i++) writeServo(i, STAND[i]); 
      walkStart = millis();
    }
    walking = on;
    if (!on) setTargets(STAND);                   
    server.send(200,"text/plain", on ? "walking" : "stopped");
  });
  server.on("/turn", []{
    waving = false;
    turnDir = server.arg("dir") == "l" ? -1 : 1;
    for (int i=0;i<8;i++) writeServo(i, STAND[i]);
    walkStart = millis();
    walkEnd = walkStart + (unsigned long)(turnCycles * period);
    walking = true;
    server.send(200,"text/plain", turnDir > 0 ? "turning right 90" : "turning left 90");
  });
  server.on("/params", []{
    if (server.hasArg("stride")) stride = constrain(server.arg("stride").toFloat(), 0, 40);
    if (server.hasArg("lift"))   lift   = constrain(server.arg("lift").toFloat(),   0, 50);
    if (server.hasArg("turnCycles")) turnCycles = constrain(server.arg("turnCycles").toFloat(), 1, 12);
    if (server.hasArg("period")) period = constrain(server.arg("period").toFloat(), 300, 2000);
    server.send(200,"text/plain","stride "+String(stride,0)+" lift "+String(lift,0)+" period "+String(period,0));
  });
  server.begin();
}

void loop() {
  server.handleClient();
  if (millis() - lastTick >= 20) {   
    lastTick = millis();
    if (walking && walkEnd && millis() >= walkEnd) {   
      walking = false; walkEnd = 0; turnDir = 0; setTargets(STAND);
    }
    if (walking) gaitStep(); else if (waving) waveStep(); else rampStep();
  }
}