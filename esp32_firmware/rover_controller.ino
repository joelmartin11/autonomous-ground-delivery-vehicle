/*
 * rover_controller.ino
 * -----------------------------------------------------------------------
 * Autonomous Ground Delivery Vehicle (AGDV) - Navigation Execution Unit
 *
 * Runs on: ESP32
 * Role:    Reads GPS (Ublox NEO-M8N) + IMU (MPU6050) + Compass (HMC5883L),
 *          computes a fused heading, drives 4 DC motors in tank-steer
 *          configuration using proportional navigation, avoids obstacles
 *          with an HC-SR04 ultrasonic sensor, exposes a Wi-Fi web/JSON
 *          control panel, syncs with the Raspberry Pi 5 OSRM bridge for
 *          waypoint headings, and accepts mission commands over SMS via
 *          a SIM800L GSM module.
 *
 * Project: Development of an Autonomous Ground Delivery Vehicle with
 *          Localized Routing and Multi-Sensor Navigation
 * Authors: Vishvaa A, Joel Martin J, Sreejjesh K V
 * -----------------------------------------------------------------------
 */

#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <ESPmDNS.h>
#include <TinyGPSPlus.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_HMC5883_U.h>
#include <MPU6050.h>

// ================= CONFIGURATION =================
const char* ssid = "HOMEAUTO";
const char* password = "1234567890";
const char* piServer = "http://pi.local:5001/update";
WebServer server(80);

HardwareSerial gpsSerial(2);
HardwareSerial sim800(1);
TinyGPSPlus gps;

Adafruit_HMC5883_Unified compass = Adafruit_HMC5883_Unified(12345);
MPU6050 mpu;

// ================= SYSTEM STATE =================
int16_t ax, ay, az, gx, gy, gz;
float fusedHeading=0, xOffset=0, yOffset=0, northOffset=0;
float targetHeadingFromPi = -1;
double targetLat = 0, targetLon = 0;
int driveSpeed = 180;
bool autoMode = false;
bool ultrasonicEnabled = true;
long currentDist = 999;
String smsBuffer="", smsSender="";
bool waitingBody=false;

// PINS
#define PWMA 25
#define AIN1 26
#define AIN2 27
#define PWMB 14
#define BIN1 12
#define BIN2 13
#define STBY 33
#define TRIG_PIN 4
#define ECHO_PIN 5

// ================= MOTOR CONTROL =================
void stopMotors(){
  ledcWrite(PWMA,0);
  ledcWrite(PWMB,0);
}
void forward(){
  digitalWrite(AIN1,HIGH); digitalWrite(AIN2,LOW);
  digitalWrite(BIN1,LOW); digitalWrite(BIN2,HIGH);
  ledcWrite(PWMA,driveSpeed); ledcWrite(PWMB,driveSpeed);
}
void backward(){
  digitalWrite(AIN1,LOW); digitalWrite(AIN2,HIGH);
  digitalWrite(BIN1,HIGH); digitalWrite(BIN2,LOW);
  ledcWrite(PWMA,driveSpeed); ledcWrite(PWMB,driveSpeed);
}
void left(){
  digitalWrite(AIN1,LOW); digitalWrite(AIN2,HIGH);
  digitalWrite(BIN1,LOW); digitalWrite(BIN2,HIGH);
  ledcWrite(PWMA,driveSpeed); ledcWrite(PWMB,driveSpeed);
}
void right(){
  digitalWrite(AIN1,HIGH); digitalWrite(AIN2,LOW);
  digitalWrite(BIN1,HIGH); digitalWrite(BIN2,LOW);
  ledcWrite(PWMA,driveSpeed); ledcWrite(PWMB,driveSpeed);
}

// ================= SENSOR LOGIC =================
long getDist() {
  digitalWrite(TRIG_PIN, LOW); delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long d = pulseIn(ECHO_PIN, HIGH, 25000);
  currentDist = (d == 0) ? 999 : d * 0.034 / 2;
  return currentDist;
}

bool checkObstacle() {
  if (!ultrasonicEnabled) return false;
  if (getDist() < 25) { stopMotors(); return true; }
  return false;
}

float getHeading() {
  mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);
  sensors_event_t e; compass.getEvent(&e);
  float r = atan2(ay, az);
  float p = atan2(-(ax/16384.0), sqrt((ay/16384.0)*(ay/16384.0) + (az/16384.0)*(az/16384.0)));
  float mX = e.magnetic.x - xOffset; float mY = e.magnetic.y - yOffset; float mZ = e.magnetic.z;
  float Xh = mX * cos(p) + mZ * sin(p);
  float Yh = mX * sin(r) * sin(p) + mY * cos(r) - mZ * sin(r) * cos(p);
  float ch = atan2(-Yh, Xh) * 180 / PI;
  if (ch < 0) ch += 360;
  float finalH = ch - northOffset;
  if (finalH < 0) finalH += 360; if (finalH >= 360) finalH -= 360;
  static float filtH = 0;
  float diff = finalH - filtH;
  if (diff > 180) diff -= 360; if (diff < -180) diff += 360;
  filtH += diff * 0.2;
  fusedHeading = (filtH < 0) ? filtH + 360 : (filtH >= 360) ? filtH - 360 : filtH;
  return fusedHeading;
}

void calibrateCompass(){
  int minX=32767,maxX=-32768,minY=32767,maxY=-32768;
  unsigned long start=millis();
  while(millis()-start<8000){
    right();
    sensors_event_t e; compass.getEvent(&e);
    if(e.magnetic.x<minX)minX=e.magnetic.x; if(e.magnetic.x>maxX)maxX=e.magnetic.x;
    if(e.magnetic.y<minY)minY=e.magnetic.y; if(e.magnetic.y>maxY)maxY=e.magnetic.y;
    delay(50);
  }
  stopMotors();
  xOffset=(maxX+minX)/2.0; yOffset=(maxY+minY)/2.0;
}

// ================= SMS PROCESSING =================
void sendSMS(String n, String m){ sim800.print("AT+CMGS=\""+n+"\"\r"); delay(300); sim800.print(m); delay(300); sim800.write(26); }

void processSMS(String c){
  c.trim(); c.toUpperCase();
  if(c=="STATUS") sendSMS(smsSender, "Lat:"+String(gps.location.lat(),6)+"\nDist:"+String(currentDist)+"cm\nHead:"+String(fusedHeading,1));
  else if(c=="LOC") sendSMS(smsSender, "http://maps.google.com/?q="+String(gps.location.lat(),6)+","+String(gps.location.lng(),6));
  else if(c=="CAL") { calibrateCompass(); sendSMS(smsSender, "CALIBRATION DONE"); }
  else if(c=="SETNORTH") { northOffset = fusedHeading; sendSMS(smsSender, "NORTH SET"); }
  else if(c=="STOP") { autoMode = false; targetHeadingFromPi = -1; stopMotors(); sendSMS(smsSender, "EMERGENCY STOP"); }
  else if(c.startsWith("GO")){
    int comma = c.indexOf(',');
    if(comma > 0) {
       targetLat = c.substring(3, comma).toDouble();
       targetLon = c.substring(comma+1).toDouble();
       autoMode = true;
       sendSMS(smsSender, "TARGET RECEIVED. NAVIGATING...");
    }
  }
}

void handleSMSLine(String l){
  l.trim();
  if(l.startsWith("+CMT:")){
    int q1=l.indexOf("\""); int q2=l.indexOf("\"",q1+1);
    smsSender=l.substring(q1+1,q2); waitingBody=true;
  } else if(waitingBody){ processSMS(l); waitingBody=false; }
}

// ================= WEB SERVER =================
void handleRoot() {
  String p = R"rawliteral(
  <!DOCTYPE html><html><head><meta name="viewport" content="width=device-width, initial-scale=1">
  <style>body{background:#000;color:#0f0;font-family:monospace;text-align:center}
  .b{border:1px solid #0f0;padding:15px;margin:10px} button{padding:10px;background:#222;color:#0f0;border:1px solid #0f0;cursor:pointer}
  input{background:#111;color:#0f0;border:1px solid #0f0;padding:5px} .toggle{width:150px;background:#400}
  .abort{background:#600 !important; color:#fff !important; width: 200px; font-weight:bold; border: 2px solid #f00 !important;}
  .start{background:#040 !important; color:#fff !important; width: 200px; font-weight:bold;}
  </style></head>
  <body><h2>ROVER MASTER CONSOLE</h2>
  <div class="b">Heading: <span id="h">0</span> | Dist: <span id="d">0</span>cm</div>
  <div class="b">GPS: <span id="g">WAITING</span></div>
  <div class="b">
    Obstacle Sensor: <button class="toggle" id="obsBtn" onclick="toggleObs()">ENABLED</button><br><br>
    <button onclick="fetch('/cal')">CALIBRATE COMPASS</button>
    <button onclick="fetch('/setnorth')">SET NORTH</button>
  </div>
  <div class="b">SPEED: <input type="range" min="120" max="255" value="180" oninput="updateSpeed(this.value)"> <span id="spdVal">180</span></div>
  <div class="b"><button onclick="c('F')">FWD</button><br><button onclick="c('L')">L</button><button onclick="c('S')">STOP</button><button onclick="c('R')">R</button><br><button onclick="c('B')">REV</button></div>
  <div class="b">DESTINATION:<br><input id="lt" placeholder="LAT"> <input id="ln" placeholder="LON"><br><br>
    <button id="navBtn" class="start" onclick="toggleNav()">START AUTO DRIVE</button>
  </div>
  <script>
  let navigating = false;
  function c(m){ navigating=false; updateNavBtn(); fetch('/cmd?m='+m); }
  function updateSpeed(v){ document.getElementById('spdVal').innerText=v; fetch('/speed?v='+v); }
  function toggleObs(){fetch('/toggleobs').then(r=>r.text()).then(t=>{document.getElementById('obsBtn').innerText=t;document.getElementById('obsBtn').style.background=(t=='ENABLED'?'#242':'#400')})}
  function toggleNav(){
    if(!navigating){
      let lat = document.getElementById('lt').value; let lon = document.getElementById('ln').value;
      if(!lat || !lon) { alert("Enter Lat/Lon"); return; }
      navigating = true; fetch('/settarget?lat='+lat+'&lon='+lon);
    } else {
      navigating = false; fetch('/abort');
    }
    updateNavBtn();
  }
  function updateNavBtn(){
    let btn = document.getElementById('navBtn');
    if(navigating){ btn.innerText="ABORT MISSION"; btn.className="abort"; }
    else { btn.innerText="START AUTO DRIVE"; btn.className="start"; }
  }
  setInterval(()=>{
    fetch('/data').then(r=>r.json()).then(d=>{
      document.getElementById('h').innerText=d.h;
      document.getElementById('d').innerText=d.d;
      document.getElementById('g').innerText=d.lat+','+d.lon;
      if(d.auto != navigating) { navigating = d.auto; updateNavBtn(); }
    });
  },800);
  </script></body></html>)rawliteral";
  server.send(200, "text/html", p);
}

// ================= SETUP & ROUTES =================
void setup(){
  Serial.begin(115200); Wire.begin(21,22);
  compass.begin(); mpu.initialize();
  gpsSerial.begin(9600,SERIAL_8N1,34,-1);
  sim800.begin(9600,SERIAL_8N1,16,17);
  delay(2000); sim800.println("AT+CMGF=1\r"); sim800.println("AT+CNMI=2,2,0,0,0\r");

  pinMode(AIN1,OUTPUT); pinMode(AIN2,OUTPUT); pinMode(BIN1,OUTPUT); pinMode(BIN2,OUTPUT); pinMode(STBY,OUTPUT); digitalWrite(STBY,HIGH);
  ledcAttach(PWMA, 1000, 8); ledcAttach(PWMB, 1000, 8);
  pinMode(TRIG_PIN, OUTPUT); pinMode(ECHO_PIN, INPUT);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(500);
  MDNS.begin("rover");

  server.on("/", handleRoot);
  server.on("/data", [](){ server.send(200,"application/json","{\"h\":"+String(getHeading(),1)+",\"lat\":"+String(gps.location.lat(),6)+",\"lon\":"+String(gps.location.lng(),6)+",\"d\":"+String(currentDist)+",\"auto\":"+(autoMode?"true":"false")+"}"); });
  server.on("/cmd", [](){
    autoMode=false; targetHeadingFromPi = -1; String m=server.arg("m");
    if(m=="F" && checkObstacle()) { server.send(200, "BLOCKED"); }
    else { if(m=="F")forward(); else if(m=="B")backward(); else if(m=="L")left(); else if(m=="R")right(); else stopMotors(); server.send(200); }
  });
  server.on("/abort", [](){ autoMode=false; targetHeadingFromPi = -1; stopMotors(); server.send(200, "ABORTED"); });
  server.on("/toggleobs", [](){ ultrasonicEnabled = !ultrasonicEnabled; server.send(200, "text/plain", ultrasonicEnabled?"ENABLED":"DISABLED"); });
  server.on("/speed", [](){ driveSpeed = server.arg("v").toInt(); server.send(200); });
  server.on("/settarget", [](){ targetLat=server.arg("lat").toDouble(); targetLon=server.arg("lon").toDouble(); autoMode=true; server.send(200); });
  server.on("/cal", [](){ calibrateCompass(); server.send(200); });
  server.on("/setnorth", [](){ northOffset = fusedHeading; server.send(200); });
  server.begin();
}

void loop(){
  server.handleClient();
  while(gpsSerial.available()) gps.encode(gpsSerial.read());
  while(sim800.available()){ char c = sim800.read(); if(c=='\n'){ handleSMSLine(smsBuffer); smsBuffer=""; } else if(c!='\r') smsBuffer+=c; }

  // Sync with Raspberry Pi for OSRM Route
  static unsigned long lastPiSync = 0;
  if (millis() - lastPiSync > 5000 && autoMode) {
    HTTPClient http;
    http.begin(piServer);
    http.addHeader("Content-Type", "application/json");
    String payload = "{\"curr_lat\":"+String(gps.location.lat(),6)+",\"curr_lon\":"+String(gps.location.lng(),6)+",\"dest_lat\":"+String(targetLat,6)+",\"dest_lon\":"+String(targetLon,6)+",\"heading\":"+String(fusedHeading,1)+"}";
    int code = http.POST(payload);
    if (code > 0) {
      String resp = http.getString();
      int idx = resp.indexOf("\"targetH\":");
      if (idx != -1) {
        targetHeadingFromPi = resp.substring(idx+10, resp.indexOf("}", idx)).toFloat();
      }
    } else {
       // If Pi is unreachable, fail-safe: stop the mission
       // autoMode = false; stopMotors();
    }
    http.end();
    lastPiSync = millis();
  }

  // Auto Navigation Loop
  if (autoMode && !checkObstacle() && targetHeadingFromPi != -1) {
    float err = targetHeadingFromPi - getHeading();
    if(err > 180) err -= 360; if(err < -180) err += 360;

    if(abs(err) > 30) { if(err > 0) right(); else left(); }
    else if(abs(err) > 8) {
       // Scaled turn using global driveSpeed
       if(err > 0) { ledcWrite(PWMA, driveSpeed); ledcWrite(PWMB, (int)(driveSpeed * 0.4)); }
       else { ledcWrite(PWMA, (int)(driveSpeed * 0.4)); ledcWrite(PWMB, driveSpeed); }
    } else {
      forward(); // Uses global driveSpeed
    }
  }
}
