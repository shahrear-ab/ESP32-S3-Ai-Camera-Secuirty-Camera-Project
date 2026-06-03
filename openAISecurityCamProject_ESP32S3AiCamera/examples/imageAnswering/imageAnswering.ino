#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <OpenAI.h>
#include "camera.h"
#include <Arduino.h>
#include "DFRobot_LTR308.h"

// ============= PIN DEFINITIONS =============
#define LED_PIN 3
#define IR_LED_PIN 47      // IR LED control pin for night vision

// ============= LIGHT SENSOR CONFIGURATION =============
const float LIGHT_CHANGE_THRESHOLD = 0.40;     // 40% change triggers alert
const unsigned long COOLDOWN_SECONDS = 20;     // Wait between triggers
const unsigned long LIGHT_CHECK_INTERVAL = 1000; // Check light every 1 second

// Night vision thresholds
const float NIGHT_VISION_ON_THRESHOLD = 15.0;   // Below 15 Lux = turn on IR
const float NIGHT_VISION_OFF_THRESHOLD = 30.0;  // Above 30 Lux = turn off IR

// ============= WiFi & API CREDENTIALS =============
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const char* api_key = "YOUR_OPENAI_API_KEY";  // Replace with your own key before uploading

// ============= TELEGRAM CREDENTIALS =============
const char* botToken = "YOUR_TELEGRAM_BOT_TOKEN";
const char* chatID = "YOUR_TELEGRAM_CHAT_ID";

// ============= GLOBAL OBJECTS =============
OpenAI openai(api_key);
OpenAI_ChatCompletion chat(openai);
DFRobot_LTR308 lightSensor;

// Telegram objects
WiFiClientSecure secured_client;
UniversalTelegramBot bot(botToken, secured_client);

// State variables
bool isProcessing = false;
bool systemArmed = true;
bool nightVisionActive = false;

// Light sensor tracking
float baselineLux = 0;
float lastTriggerLux = 0;
unsigned long lastTriggerTime = 0;
unsigned long lastLightCheck = 0;

// ============= FORWARD DECLARATIONS =============
void sendTelegramMessage(String message);
void sendTelegramMessage(String message, String parseMode);
void sendTelegramPhoto(camera_fb_t* fb, String caption);
void checkLightAndTrigger();
String analyzeImageWithPrompt(String prompt, camera_fb_t* fb);
void triggerSecurityEvent(String triggerReason, float oldLux, float newLux);
float getCurrentLux();
void setNightVision(bool enable);
void controlNightVision(float currentLux);

// ============= NIGHT VISION CONTROL =============
void setNightVision(bool enable) {
    pinMode(IR_LED_PIN, OUTPUT);
    digitalWrite(IR_LED_PIN, enable ? HIGH : LOW);
    nightVisionActive = enable;
    
    if (enable) {
        Serial.println("🌙 NIGHT VISION ENABLED - IR LEDs ON");
        // Wait for IR LEDs to stabilize
        delay(150);
    } else {
        Serial.println("☀️ NIGHT VISION DISABLED - IR LEDs OFF");
    }
}

void controlNightVision(float currentLux) {
    // Auto control night vision based on ambient light
    if (currentLux < NIGHT_VISION_ON_THRESHOLD && !nightVisionActive) {
        setNightVision(true);
    } else if (currentLux > NIGHT_VISION_OFF_THRESHOLD && nightVisionActive) {
        setNightVision(false);
    }
}

// ============= GET LUX VALUE =============
float getCurrentLux() {
    uint32_t rawData = lightSensor.getData();
    float luxValue = lightSensor.getLux(rawData);
    return luxValue;
}

// ============= SETUP =============
void setup(){
    Serial.begin(115200);
    Serial.println("\n========================================");
    Serial.println("🔐 AI Security Camera System Starting");
    Serial.println("========================================\n");
    
    pinMode(LED_PIN, OUTPUT);
    pinMode(IR_LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);
    digitalWrite(IR_LED_PIN, LOW);  // Start with IR off
    
    // Initialize Camera FIRST (critical for I2C)
    Serial.println("📷 Initializing camera...");
    initCamera();
    delay(100);
    
    // Initialize Light Sensor SECOND
    Serial.println("💡 Initializing light sensor...");
    while(!lightSensor.begin()){
        Serial.println("Light sensor init failed! Retrying...");
        delay(1000);
    }
    Serial.println("✅ Light sensor ready");
    
    // Connect WiFi
    WiFi.begin(ssid, password);
    Serial.print("📡 Connecting to WiFi");
    while (WiFi.status() != WL_CONNECTED) { 
        delay(100);
        Serial.print(".");
    }
    Serial.println(" success!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
    
    // Setup Telegram
    secured_client.setInsecure();
    
    // Initialize OpenAI Chat
    chat.setModel("gpt-4o-mini");
    chat.setSystem("You are a security AI assistant. Analyze images carefully and provide actionable security insights.");
    chat.setMaxTokens(500);
    chat.setTemperature(0.3);
    chat.setUser("OpenAI-Security-Cam");
    
    digitalWrite(LED_PIN, HIGH);
    
    // Read baseline light level
    baselineLux = getCurrentLux();
    lastTriggerLux = baselineLux;
    
    // Initial night vision setup
    controlNightVision(baselineLux);
    
    // Send startup message
    sendTelegramMessage("🟢 *AI Security Camera System ONLINE*", "Markdown");
    
    char msg[350];
    sprintf(msg, "📊 *System Status:*\n✅ Camera: OK\n✅ Light Sensor: OK\n✅ WiFi: Connected\n✅ AI: Ready\n✅ Night Vision: %s\n\n💡 *Initial Light Level:* %.1f Lux\n🔔 Alert threshold: %.0f%% change\n⏱️ Cooldown: %d seconds", 
            nightVisionActive ? "ON" : "OFF", baselineLux, LIGHT_CHANGE_THRESHOLD * 100, COOLDOWN_SECONDS);
    sendTelegramMessage(msg, "Markdown");
    
    Serial.println("✅ System Ready - Monitoring for light changes!");
    Serial.printf("Initial Light: %.1f Lux | Threshold: %.0f%% | Cooldown: %d sec\n", 
                baselineLux, LIGHT_CHANGE_THRESHOLD * 100, COOLDOWN_SECONDS);
    Serial.printf("Night vision: ON below %.0f Lux | OFF above %.0f Lux\n", 
                NIGHT_VISION_ON_THRESHOLD, NIGHT_VISION_OFF_THRESHOLD);
}

// ============= LOOP =============
void loop() {
    if (isProcessing) {
        delay(100);
        return;
    }
    
    // Check light sensor for automatic triggers
    checkLightAndTrigger();
    
    delay(10); 
}

// ============= LIGHT SENSOR MONITORING =============
void checkLightAndTrigger() {
    // Check at intervals
    if (millis() - lastLightCheck < LIGHT_CHECK_INTERVAL) return;
    lastLightCheck = millis();
    
    // Read current light level
    float currentLux = getCurrentLux();
    
    // Auto control night vision based on ambient light
    controlNightVision(currentLux);
    
    // Calculate change from last trigger point
    float changePercent = 0;
    if (lastTriggerLux > 0) {
        changePercent = abs(currentLux - lastTriggerLux) / lastTriggerLux * 100;
    }
    
    // Static print for monitoring
    static unsigned long lastPrint = 0;
    if (millis() - lastPrint > 30000) {  // Print every 30 seconds
        Serial.printf("💡 Light: %.1f Lux | Night Vision: %s | Baseline: %.1f | Last Trigger: %.1f\n", 
                    currentLux, nightVisionActive ? "ON" : "OFF", baselineLux, lastTriggerLux);
        lastPrint = millis();
    }
    
    // Check if significant change detected and system is armed
    if (changePercent > (LIGHT_CHANGE_THRESHOLD * 100) && systemArmed) {
        
        // Check cooldown period
        if (millis() - lastTriggerTime > (COOLDOWN_SECONDS * 1000)) {
            
            Serial.println("\n⚠️ SIGNIFICANT LIGHT CHANGE DETECTED!");
            Serial.printf("Light changed from %.1f Lux to %.1f Lux (%.1f%% change)\n", 
                        lastTriggerLux, currentLux, changePercent);
            
            // Determine trigger reason
            String triggerReason;
            if (currentLux > lastTriggerLux) {
                triggerReason = "💡 Lights TURNED ON or bright event detected";
            } else {
                triggerReason = "🌙 Lights TURNED OFF or dark event detected";
            }
            
            // Send alert message
            char alertMsg[250];
            sprintf(alertMsg, "🚨 *SECURITY ALERT! Light Change Detected*\n\n📊 Light Level: %.1f Lux → %.1f Lux (%.1f%% change)\n📝 %s\n🔦 Night Vision: %s", 
                    lastTriggerLux, currentLux, changePercent, triggerReason.c_str(), 
                    nightVisionActive ? "ACTIVE" : "OFF");
            sendTelegramMessage(alertMsg, "Markdown");
            
            // Trigger the security event
            triggerSecurityEvent(triggerReason, lastTriggerLux, currentLux);
            
            // Update tracking variables
            lastTriggerLux = currentLux;
            lastTriggerTime = millis();
        } else {
            // Light changed but within cooldown
            unsigned long timeLeft = (COOLDOWN_SECONDS * 1000) - (millis() - lastTriggerTime);
            Serial.printf("Light changed (%.1f%%), cooldown active. Next alert in %lu seconds\n", 
                        changePercent, timeLeft / 1000);
        }
    }
}

// ============= SECURITY EVENT HANDLER =============
void triggerSecurityEvent(String triggerReason, float oldLux, float newLux) {
    isProcessing = true;
    digitalWrite(LED_PIN, LOW);
    
    // === CRITICAL: Turn on IR LEDs BEFORE capturing if it's dark ===
    bool nightVisionActivated = false;
    bool isDarkEvent = (newLux < NIGHT_VISION_ON_THRESHOLD);
    
    if (isDarkEvent) {
        Serial.println("🌙 Darkness detected for image capture - Activating IR LEDs...");
        setNightVision(true);
        nightVisionActivated = true;
        // IR LEDs already have stabilization delay inside setNightVision()
    }
    
    // Capture image (with IR illumination if dark)
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
        Serial.println("❌ Camera capture failed!");
        sendTelegramMessage("❌ Camera capture failed during security event!");
        
        // Turn off IR if we turned it on
        if (nightVisionActivated) {
            setNightVision(false);
        }
        
        isProcessing = false;
        digitalWrite(LED_PIN, HIGH);
        return;
    }
    
    Serial.printf("📷 Security image captured: %d bytes\n", fb->len);
    
    // Send image to Telegram with alert caption
    String caption = "🚨 *SECURITY EVENT*\n\n" + triggerReason + "\n📊 Light: " + 
                    String(oldLux, 1) + " → " + String(newLux, 1) + " Lux";
    
    if (nightVisionActivated) {
        caption += "\n🌙 *Night vision activated for this capture*";
    }
    
    sendTelegramPhoto(fb, caption);
    
    // Create AI analysis prompt
    String prompt = "SECURITY ALERT: " + triggerReason + ". ";
    prompt += "Light level changed from " + String(oldLux, 1) + " to " + String(newLux, 1) + " Lux. ";
    
    if (nightVisionActivated) {
        prompt += "Night vision IR illumination was used to capture this image in darkness. ";
    }
    
    prompt += "Analyze this security camera image and tell me:\n";
    prompt += "1. What do you see in this scene?\n";
    prompt += "2. Is there any person visible?\n";
    prompt += "3. Is there any suspicious activity?\n";
    prompt += "4. What is the security status? (Safe/Caution/Alert)\n";
    prompt += "Keep response brief and actionable.";
    
    // Analyze with OpenAI
    String analysis = analyzeImageWithPrompt(prompt, fb);
    esp_camera_fb_return(fb);
    
    // Turn off IR after capture (to save power) but maintain ambient light control
    if (nightVisionActivated) {
        // Check if we should keep IR on based on current light level
        float currentLux = getCurrentLux();
        if (currentLux >= NIGHT_VISION_OFF_THRESHOLD) {
            setNightVision(false);
        } else {
            Serial.println("💡 Keeping IR LEDs ON - environment still dark");
        }
    }
    
    if (analysis.length() > 0) {
        sendTelegramMessage("🧠 *AI Security Analysis:*\n" + analysis, "Markdown");
        Serial.println("✅ Security analysis sent to Telegram");
    } else {
        sendTelegramMessage("❌ AI analysis failed. Please check the image manually.");
    }
    
    digitalWrite(LED_PIN, HIGH);
    isProcessing = false;
}

// ============= ANALYZE IMAGE WITH OPENAI =============
String analyzeImageWithPrompt(String prompt, camera_fb_t* fb) {
    if (!fb) return "";
    
    Serial.println("🧠 Sending to OpenAI for analysis...");
    
    OpenAI_StringResponse result = chat.message(prompt, fb->buf, fb->len);
    
    String response = "";
    if(result.length() >= 1){
        for (unsigned int i = 0; i < result.length(); ++i){
            response = result.getAt(i);
            response.trim();
        }
    }
    return response;
}

// ============= TELEGRAM FUNCTIONS =============
void sendTelegramMessage(String message) {
    bot.sendMessage(chatID, message, "");
    Serial.println("📨 Telegram message sent");
}

void sendTelegramMessage(String message, String parseMode) {
    bot.sendMessage(chatID, message, parseMode);
    Serial.println("📨 Telegram message sent");
}

void sendTelegramPhoto(camera_fb_t* fb, String caption) {
    if (!fb) return;
    
    Serial.println("📤 Sending photo to Telegram...");
    
    String boundary = "----TelegramBoundary";
    String head = "--" + boundary + "\r\n"
                "Content-Disposition: form-data; name=\"chat_id\"\r\n\r\n" + String(chatID) + "\r\n" +
                "--" + boundary + "\r\n"
                "Content-Disposition: form-data; name=\"caption\"\r\n\r\n" + caption + "\r\n" +
                "--" + boundary + "\r\n"
                "Content-Disposition: form-data; name=\"photo\"; filename=\"security.jpg\"\r\n"
                "Content-Type: image/jpeg\r\n\r\n";
    String tail = "\r\n--" + boundary + "--\r\n";
    
    WiFiClientSecure tgClient;
    tgClient.setInsecure();
    
    if (!tgClient.connect("api.telegram.org", 443)) {
        Serial.println("❌ Telegram connection failed");
        return;
    }
    
    uint16_t extraLen = head.length() + tail.length();
    uint16_t totalLen = fb->len + extraLen;
    
    tgClient.println("POST /bot" + String(botToken) + "/sendPhoto HTTP/1.1");
    tgClient.println("Host: api.telegram.org");
    tgClient.println("Content-Length: " + String(totalLen));
    tgClient.println("Content-Type: multipart/form-data; boundary=" + boundary);
    tgClient.println();
    tgClient.print(head);
    
    // Send image in chunks
    uint8_t *fbBuf = fb->buf;
    size_t fbLen = fb->len;
    for (size_t n = 0; n < fbLen; n += 1024) {
        size_t chunk = (n + 1024 < fbLen) ? 1024 : (fbLen - n);
        tgClient.write(fbBuf, chunk);
        fbBuf += chunk;
    }
    tgClient.print(tail);
    
    while (tgClient.available()) {
        tgClient.read();
    }
    tgClient.stop();
    
    Serial.println("✅ Photo sent!");
}