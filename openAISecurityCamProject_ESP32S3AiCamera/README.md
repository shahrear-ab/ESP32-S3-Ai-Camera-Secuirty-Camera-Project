# openAISecurityCamProject_ESP32S3AiCamera

Main DFRobot ESP32-S3 AI Security Camera project for detecting light changes, capturing images, enabling night vision, sending Telegram alerts, and analyzing scenes with OpenAI.

## What it does

- Monitors ambient light with the DFRobot LTR308 sensor.
- Turns IR night vision on automatically when the scene gets dark.
- Captures a camera frame when a significant light change is detected.
- Sends the image and an alert message to Telegram.
- Sends the image to OpenAI for a short security analysis.

## Project layout

- `examples/imageAnswering/` - main sketch for the security camera workflow.
- `src/` - OpenAI helper library used by the example.
- `library.properties` - Arduino library metadata.

## Setup

1. Open `examples/imageAnswering/imageAnswering.ino`.
2. Replace `YOUR_WIFI_SSID`, `YOUR_WIFI_PASSWORD`, `YOUR_OPENAI_API_KEY`, `YOUR_TELEGRAM_BOT_TOKEN`, and `YOUR_TELEGRAM_CHAT_ID` with your own values.
3. Install the required Arduino libraries for the ESP32-S3 camera, Telegram bot, OpenAI client, and LTR308 sensor.
4. Select the ESP32-S3 board and upload the sketch.

## Notes

- This project is the main security-camera build.
- The Telegram/OpenAI image Q&A flow is split into the companion project in `openAIImageQA_telegramESP32S3AiCamera`.
- Do not commit real API keys or Telegram credentials to GitHub.