#include <Omnihealth_Motion_AI_inferencing.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>

Adafruit_MPU6050 mpu;
WebServer server(80);
WebSocketsServer webSocket = WebSocketsServer(81);

#define FREQUENCY_HZ 25
#define INTERVAL_MS (1000 / FREQUENCY_HZ)
#define BUFFER_SIZE (FREQUENCY_HZ * 2) 

float raw_feature_buffer[BUFFER_SIZE * 8];
int buffer_index = 0;
unsigned long last_interval_ms = 0;

// --- ফিল্টার ও এআই ভেরিয়েবল ---
float max_acc_in_window = 0; 
String ai_votes[3] = {"RESTING", "RESTING", "RESTING"}; 
int vote_index = 0;
String filteredStatus = "WAITING";
float current_walk_val = 0;
float current_run_val = 0;

// --- ফল ডিটেকশন ভেরিয়েবল (State Machine) ---
enum SystemState { STATE_MONITORING, STATE_FREEFALL, STATE_IMPACT, STATE_VERIFY_IMMOBILITY };
SystemState fallState = STATE_MONITORING;
unsigned long fallTimer = 0;
const float FREEFALL_THRESHOLD = 4.0; // m/s^2 (~0.4g)
const float IMPACT_THRESHOLD   = 28.0; // m/s^2 (~2.8g)
const float GYRO_STILL_LIMIT   = 50.0; // deg/s
bool isFallDetected = false;

int raw_feature_get_data(size_t offset, size_t length, float *out_ptr) {
    memcpy(out_ptr, raw_feature_buffer + offset, length * sizeof(float));
    return 0;
}

// --- অরিজিনাল ওয়েবপেজ (প্রগ্রেস বার ও ফল অ্যালার্ট সহ) ---
const char index_html[] PROGMEM = R"=====(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Omnihealth Pro AI</title>
  <style>
    body { font-family: 'Segoe UI', sans-serif; text-align: center; background-color: #f4f7f6; margin: 0; padding: 15px; }
    .card { background: white; max-width: 400px; margin: 20px auto; padding: 30px 20px; border-radius: 15px; box-shadow: 0 8px 16px rgba(0,0,0,0.1); }
    h2 { color: #2c3e50; margin-bottom: 5px; }
    
    .status-box { font-size: 26px; font-weight: bold; padding: 20px; border-radius: 10px; color: white; background-color: #95a5a6; transition: 0.4s; margin-bottom: 25px; }
    .resting { background-color: #3498db !important; }
    .walking { background-color: #2ecc71 !important; }
    .running { background-color: #e74c3c !important; }
    .uncertain { background-color: #f39c12 !important; }
    .fall { background-color: #c0392b !important; animation: blink 0.5s infinite; }
    
    @keyframes blink { 0% { opacity: 1; } 50% { opacity: 0.5; } 100% { opacity: 1; } }

    .stats-container { text-align: left; background: #f8f9fa; padding: 15px; border-radius: 10px; border: 1px solid #ddd; }
    .progress-bg { width: 100%; background: #e0e0e0; border-radius: 5px; height: 12px; margin-bottom: 10px; }
    .progress-fill { height: 100%; width: 0%; transition: 0.3s; border-radius: 5px; }
  </style>
</head>
<body>
  <div class="card">
    <h2>Omnihealth Pro AI</h2>
    <div id="statusBox" class="status-box">Connecting...</div>
    <div class="stats-container">
      <div>Walking: <span id="walkPct">0%</span></div>
      <div class="progress-bg"><div id="walkFill" class="progress-fill" style="background:#2ecc71"></div></div>
      <div>Running: <span id="runPct">0%</span></div>
      <div class="progress-bg"><div id="runFill" class="progress-fill" style="background:#e74c3c"></div></div>
    </div>
  </div>
  <script>
    var Socket = new WebSocket('ws://' + window.location.hostname + ':81/');
    Socket.onmessage = function(evt) {
      let data = JSON.parse(evt.data);
      let box = document.getElementById("statusBox");
      box.innerText = data.status;
      
      // CSS Class Update
      let statusClass = data.status.toLowerCase().split(' ')[0];
      box.className = "status-box " + statusClass;
      
      // Progress Bar Update
      document.getElementById("walkPct").innerText = data.walk + "%";
      document.getElementById("walkFill").style.width = data.walk + "%";
      document.getElementById("runPct").innerText = data.run + "%";
      document.getElementById("runFill").style.width = data.run + "%";
    };
  </script>
</body>
</html>
)=====";

void setup() {
  Serial.begin(115200);
  Wire.begin(6, 5);
  
  if(!mpu.begin(0x68, &Wire)) {
    Serial.println("MPU6050 not found!");
    while (1) yield();
  }
  mpu.setAccelerometerRange(MPU6050_RANGE_16_G); // Fall Detection এর জন্য 16G বেটার
  mpu.setGyroRange(MPU6050_RANGE_1000_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

  WiFi.mode(WIFI_AP);
  WiFi.setTxPower(WIFI_POWER_2dBm);
  WiFi.softAP("Omni_Advanced_AI", "password123", 1, 0, 4);

  server.on("/", []() { server.send(200, "text/html", index_html); });
  server.begin();
  webSocket.begin();
}

void loop() {
  server.handleClient(); 
  webSocket.loop();      

  unsigned long current_ms = millis();
  if (current_ms - last_interval_ms >= INTERVAL_MS) {
    last_interval_ms += INTERVAL_MS; 

    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    float total_acc = sqrt(sq(a.acceleration.x) + sq(a.acceleration.y) + sq(a.acceleration.z));
    float total_gyro = sqrt(sq(g.gyro.x * 57.29) + sq(g.gyro.y * 57.29) + sq(g.gyro.z * 57.29));

    // Impact Filter এর জন্য সর্বোচ্চ মান ধরে রাখা
    if (total_acc > max_acc_in_window) max_acc_in_window = total_acc;

    // ==========================================
    // ১. ফল ডিটেকশন স্টেট মেশিন (সর্বোচ্চ প্রায়োরিটি)
    // ==========================================
    switch (fallState) {
      case STATE_MONITORING:
        if (total_acc < FREEFALL_THRESHOLD) { 
            fallState = STATE_FREEFALL; fallTimer = millis(); 
        } else if (total_acc > IMPACT_THRESHOLD) { 
            fallState = STATE_IMPACT; fallTimer = millis(); 
        }
        break;
        
      case STATE_FREEFALL:
        if (total_acc > IMPACT_THRESHOLD) { fallState = STATE_IMPACT; fallTimer = millis(); }
        else if (millis() - fallTimer > 500) fallState = STATE_MONITORING; // False alarm (হালকা হাত নামানো)
        break;
        
      case STATE_IMPACT:
        if (millis() - fallTimer > 1000) { fallState = STATE_VERIFY_IMMOBILITY; fallTimer = millis(); }
        break;
        
      case STATE_VERIFY_IMMOBILITY:
        if (total_gyro > GYRO_STILL_LIMIT || total_acc > 12.0) {
            fallState = STATE_MONITORING; // ইউজার নড়াচড়া করছে, ফল বাতিল
            isFallDetected = false;
        } else if (millis() - fallTimer > 2000) {
            isFallDetected = true; // ২ সেকেন্ড স্থির থাকলে ফল কনফার্ম
        }
        break;
    }

    // যদি ফল ডিটেক্ট হয়ে যায়, তবে ইউজার আবার উঠে না দাঁড়ানো পর্যন্ত শুধু FALL অ্যালার্ট যাবে
    if (isFallDetected) {
        if (total_gyro > 50.0 || total_acc > 13.0) {
            isFallDetected = false; // রিকভারি: ইউজার উঠে হাঁটছে
            fallState = STATE_MONITORING;
        } else {
            String payload = "{\"status\":\"FALL DETECTED 🚨\",\"walk\":0,\"run\":0}";
            webSocket.broadcastTXT(payload);
            buffer_index = 0; // এআই বাফার রিসেট
            return; // নিচের এআই কোডে আর যাবে না
        }
    }

    // ==========================================
    // ২. টিয়ার ১: ইনস্ট্যান্ট রেস্টিং চেক
    // ==========================================
    if (total_gyro < 15.0 && abs(total_acc - 9.8) < 1.2) {
        filteredStatus = "RESTING";
        String payload = "{\"status\":\"RESTING 😴\",\"walk\":0,\"run\":0}";
        webSocket.broadcastTXT(payload);
        buffer_index = 0;
        max_acc_in_window = 0;
        return;
    }

    // ==========================================
    // ৩. টিয়ার ২: এজ এআই বাফারিং
    // ==========================================
    if (buffer_index < (BUFFER_SIZE * 8)) {
      raw_feature_buffer[buffer_index++] = a.acceleration.x;
      raw_feature_buffer[buffer_index++] = a.acceleration.y;
      raw_feature_buffer[buffer_index++] = a.acceleration.z;
      raw_feature_buffer[buffer_index++] = total_acc;
      raw_feature_buffer[buffer_index++] = g.gyro.x * 57.29;
      raw_feature_buffer[buffer_index++] = g.gyro.y * 57.29;
      raw_feature_buffer[buffer_index++] = g.gyro.z * 57.29;
      raw_feature_buffer[buffer_index++] = total_gyro;
    }

    // ==========================================
    // ৪. এআই সিদ্ধান্ত এবং ফিল্টারিং
    // ==========================================
    if (buffer_index >= (BUFFER_SIZE * 8)) {
      signal_t features_signal;
      features_signal.total_length = BUFFER_SIZE * 8;
      features_signal.get_data = &raw_feature_get_data;
      ei_impulse_result_t result = { 0 };
      run_classifier(&features_signal, &result, false);

      current_walk_val = 0; 
      current_run_val = 0;

      for (size_t ix = 0; ix < EI_CLASSIFIER_LABEL_COUNT; ix++) {
        if (String(ei_classifier_inferencing_categories[ix]) == "Running") current_run_val = result.classification[ix].value * 100;
        if (String(ei_classifier_inferencing_categories[ix]) == "Walking") current_walk_val = result.classification[ix].value * 100;
      }

      // এআই-এর কাঁচা সিদ্ধান্ত
      String ai_raw_choice = "UNCERTAIN";
      if (current_run_val > 70.0) ai_raw_choice = "RUNNING";
      else if (current_walk_val > 70.0) ai_raw_choice = "WALKING";

      // --- ইমপ্যাক্ট ফিল্টার (চুল আঁচড়ানো/তালি দেওয়া ঠেকানো) ---
      if (ai_raw_choice == "WALKING" && max_acc_in_window < 11.5) ai_raw_choice = "UNCERTAIN";
      if (ai_raw_choice == "RUNNING" && max_acc_in_window < 15.0) ai_raw_choice = "WALKING";

      // --- মেজরিটি ভোটিং (গত ৩টি উইন্ডো চেক) ---
      ai_votes[vote_index] = ai_raw_choice;
      vote_index = (vote_index + 1) % 3;

      int w_votes = 0, r_votes = 0;
      for(int i=0; i<3; i++) {
        if(ai_votes[i] == "WALKING") w_votes++;
        if(ai_votes[i] == "RUNNING") r_votes++;
      }

      if (r_votes >= 2) filteredStatus = "RUNNING 🏃‍♂️";
      else if (w_votes >= 2) filteredStatus = "WALKING 🚶‍♂️";
      else filteredStatus = "UNCERTAIN ❓";

      // ফোনে ডেটা পাঠানো
      String payload = "{\"status\":\"" + filteredStatus + "\",\"walk\":" + String(current_walk_val,1) + ",\"run\":" + String(current_run_val,1) + "}";
      webSocket.broadcastTXT(payload);

      buffer_index = 0;
      max_acc_in_window = 0;
    }
  }
}
