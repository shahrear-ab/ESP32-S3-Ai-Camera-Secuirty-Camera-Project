#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <OpenAI.h>
#include "camera.h"
#include "wav_header.h"
#include <Arduino.h>
#include <SPI.h>
#include "FS.h"
#include "SD.h"
#include "ESP_I2S.h"

#define BUTTON_PIN 0
#define LED_PIN 3
#define SAMPLE_RATE     (16000)
#define DATA_PIN        (GPIO_NUM_39)
#define CLOCK_PIN       (GPIO_NUM_38)

// ============= WiFi & API CREDENTIALS =============
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const char* api_key = "YOUR_OPENAI_API_KEY";  // Replace with your own key before uploading

// ============= TELEGRAM CREDENTIALS =============
const char* botToken = "YOUR_TELEGRAM_BOT_TOKEN";   // Replace with your bot token from @BotFather
const char* chatID = "YOUR_TELEGRAM_CHAT_ID";        // Replace with your chat ID from @myidbot

// ============= GLOBAL OBJECTS =============
OpenAI openai(api_key);
OpenAI_ChatCompletion chat(openai);
OpenAI_AudioTranscription audio(openai);
OpenAI_TTS tts(openai);
I2SClass I2S;

// Telegram objects
WiFiClientSecure secured_client;
UniversalTelegramBot bot(botToken, secured_client);

bool isRecording = false; 
bool isProcessing = false;
uint8_t *wavBuffer = NULL;
size_t wavBufferSize = 0; 

// ============= FORWARD DECLARATIONS (FIXED) =============
void sendTelegramMessage(String message);
void sendTelegramMessage(String message, String parseMode);
void sendTelegramPhoto(camera_fb_t* fb, String caption);

// ============= SETUP =============
void setup(){
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  
  audioInit();
  initCamera();
  
  // Connect WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting");
  while (WiFi.status() != WL_CONNECTED) { 
    delay(100);
    Serial.print(".");
  }
  Serial.println("success!");
  
  // Setup Telegram
  secured_client.setInsecure();
  
  chatInit();
  digitalWrite(LED_PIN, HIGH);
  
  // Send startup message
  sendTelegramMessage("🟢 DFR1154 AI Camera Online!\n\nPress the BOOT button and speak your question.");
  Serial.println("✅ Ready! Press BOOT button to ask a question.");
}

// ============= LOOP =============
void loop() {
  if (isProcessing) {
    delay(100);
    return;
  }
  
  if (digitalRead(BUTTON_PIN) == LOW) {
    if (!isRecording) {
      startRecording();
    }
  } else {
    if (isRecording) {
      stopRecording();
    }
  }
  
  if (isRecording) {
    size_t bytesAvailable = I2S.available();
    if (bytesAvailable > 0) {
      uint8_t *newBuffer = (uint8_t *)realloc(wavBuffer, wavBufferSize + bytesAvailable);
      if (newBuffer == NULL) {
        log_e("Failed to reallocate WAV buffer");
        stopRecording();
        return;
      }
      wavBuffer = newBuffer;
      
      size_t bytesRead = I2S.readBytes((char *)(wavBuffer + wavBufferSize), bytesAvailable);
      wavBufferSize += bytesRead;
    }
  }
  
  delay(10); 
}

// ============= AUDIO INIT =============
void audioInit()
{
  I2S.setPinsPdmRx(CLOCK_PIN, DATA_PIN);
  if (!I2S.begin(I2S_MODE_PDM_RX, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO)) {
    Serial.println("Failed to initialize I2S PDM RX");
  }
}

// ============= CHAT INIT =============
void chatInit()
{
  chat.setModel("gpt-4o-mini");
  chat.setSystem("You are a helpful assistant that describes images accurately.");
  chat.setMaxTokens(1000);
  chat.setTemperature(0.2);
  chat.setStop("\r");
  chat.setPresencePenalty(0);
  chat.setFrequencyPenalty(0);
  chat.setUser("OpenAI-ESP32-cam");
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
                "Content-Disposition: form-data; name=\"photo\"; filename=\"capture.jpg\"\r\n"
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
  
  // Send image binary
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

// ============= SPEECH TO TEXT =============
String SpeechToText()
{
  sendTelegramMessage("🎤 Transcribing your speech...");
  String txt = audio.file(wavBuffer, wavBufferSize, (OpenAI_Audio_Input_Format)5);
  free(wavBuffer);
  wavBuffer = NULL;
  wavBufferSize = 0;
  
  if (txt != NULL && txt != "") {
    sendTelegramMessage("🎤 You asked:\n" + txt);
  }
  return txt;
}

// ============= IMAGE ANSWERING =============
String imageAnswering(String txt)
{
  camera_fb_t *fb = NULL; 
  String response;
  
  // Take Picture with Camera
  fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("❌ Camera capture failed!");
    sendTelegramMessage("❌ Camera capture failed!");
    return "";
  }
  
  Serial.println("Capturing image");
  Serial.printf("Image size: %d bytes\n", fb->len);
  
  // Send the image to Telegram first
  sendTelegramPhoto(fb, "🤔 Analyzing this image for: " + txt);
  
  Serial.println("Sending image to OpenAI");
  OpenAI_StringResponse result = chat.message(txt, fb->buf, fb->len);
  
  esp_camera_fb_return(fb);
  
  if(result.length() >= 1){
    for (unsigned int i = 0; i < result.length(); ++i){
      response = result.getAt(i);
      response.trim();
    }
  }
  return response;
}

// ============= TEXT TO SPEECH =============
int TextToSpeech(String txt)
{
  return tts.message(txt);
}

// ============= RECORDING FUNCTIONS =============
void startRecording() {
    size_t sampleRate = I2S.rxSampleRate();
    uint16_t sampleWidth = (uint16_t)I2S.rxDataWidth();
    uint16_t numChannels = (uint16_t)I2S.rxSlotMode();

    wavBufferSize = 0;
    wavBuffer = (uint8_t *)malloc(PCM_WAV_HEADER_SIZE);
    if (wavBuffer == NULL) {
        log_e("Failed to allocate WAV buffer");
        return;
    }

    const pcm_wav_header_t wavHeader = PCM_WAV_HEADER_DEFAULT(0, sampleWidth, sampleRate, numChannels);
    memcpy(wavBuffer, &wavHeader, PCM_WAV_HEADER_SIZE);
    wavBufferSize = PCM_WAV_HEADER_SIZE;

    Serial.println("Start recording...");
    sendTelegramMessage("🔴 Recording... Speak your question.");
    isRecording = true;
}

void stopRecording() {
    if (!isRecording) return;

    isRecording = false;
    isProcessing = true;
    
    Serial.printf("Stop recording. Total recorded size: %u\n", wavBufferSize);
    sendTelegramMessage("⏹️ Recording stopped. Processing...");

    pcm_wav_header_t *header = (pcm_wav_header_t *)wavBuffer;
    header->descriptor_chunk.chunk_size =  (wavBufferSize) + sizeof(pcm_wav_header_t) - 8;
    header->data_chunk.subchunk_size = wavBufferSize - PCM_WAV_HEADER_SIZE;

    Serial.println("Start speech to text!");
    String txt = SpeechToText();
    
    if(txt != NULL && txt != ""){
        Serial.printf("SpeechToText Message:\n%s\n", txt.c_str());
        Serial.println("Start image Answering!");
        txt = imageAnswering(txt);
        
        if(txt != NULL && txt != ""){
          Serial.printf("imageAnswering Message:\n%s\n", txt.c_str());
          
          // === SEND AI RESPONSE TO TELEGRAM ===
          sendTelegramMessage("💬 AI Response:\n" + txt);
          
          Serial.println("Start text to audio!");
          if(TextToSpeech(txt) == -1){
            Serial.println("Audio reception failed!");
            sendTelegramMessage("⚠️ Speaker audio failed, but text response is above.");
          } else {
            Serial.println("✅ Speech played!");
          }
        } else {
          Serial.println("imageAnswering failed!");
          sendTelegramMessage("❌ Image analysis failed. Please try again.");
        }
    } else {
      Serial.println("speech to text failed!");
      sendTelegramMessage("❌ Could not understand audio. Please speak clearly and try again.");
    }
    
    isProcessing = false;
}