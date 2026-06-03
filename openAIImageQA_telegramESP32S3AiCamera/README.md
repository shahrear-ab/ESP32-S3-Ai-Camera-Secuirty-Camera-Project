# openAIImageQA_telegramESP32S3AiCamera

Companion DFRobot ESP32-S3 camera project that adds Telegram and OpenAI-powered image Q&A to the overall security camera system.

## What it does

- Records audio from the onboard I2S microphone while the BOOT button is held.
- Transcribes the spoken question with OpenAI.
- Captures a camera frame and sends it to OpenAI together with the question.
- Sends the captured photo to Telegram for visibility.
- Returns the answer through Telegram and the speaker output.

## Project layout

- `examples/imageAnswering/` - example sketch that combines voice input, camera capture, Telegram, and OpenAI.
- `src/` - OpenAI helper library used by the example.
- `library.properties` - Arduino library metadata.

## Setup

1. Open `examples/imageAnswering/imageAnswering.ino`.
2. Replace `YOUR_WIFI_SSID`, `YOUR_WIFI_PASSWORD`, `YOUR_OPENAI_API_KEY`, `YOUR_TELEGRAM_BOT_TOKEN`, and `YOUR_TELEGRAM_CHAT_ID` with your own values.
3. Install the required Arduino libraries for ESP32-S3 camera, audio input, Telegram bot, and the OpenAI client.
4. Select the ESP32-S3 board and upload the sketch.

## Relationship to the main project

- This folder provides the Telegram + OpenAI image Q&A layer used to complement the main security camera project.
- The main build lives in `openAISecurityCamProject_ESP32S3AiCamera`.