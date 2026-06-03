# ESP32-S3 AI Camera Security Project

This repository contains the DFRobot ESP32-S3 AI Camera security build plus a companion OpenAI and Telegram image Q&A project.

## Included projects

- [openAISecurityCamProject_ESP32S3AiCamera](openAISecurityCamProject_ESP32S3AiCamera)
- [openAIImageQA_telegramESP32S3AiCamera](openAIImageQA_telegramESP32S3AiCamera)
- [ambient_light_sensor_data](ambient_light_sensor_data) - supporting sensor sketch

## Overview

The main project watches ambient light with the DFRobot LTR308 sensor, switches IR night vision on in the dark, captures camera frames on significant changes, and sends alerts plus image analysis through Telegram and OpenAI.

The companion project adds the voice-driven Telegram/OpenAI image Q&A workflow that complements the main security camera build.

## Folder map

- `openAISecurityCamProject_ESP32S3AiCamera/` - main security camera project.
- `openAIImageQA_telegramESP32S3AiCamera/` - Telegram and OpenAI image Q&A companion.
- `ambient_light_sensor_data/` - standalone ambient light example.

## Setup

1. Open the sketch inside the project you want to use.
2. Replace the placeholder WiFi, OpenAI, and Telegram values with your own credentials.
3. Install the required ESP32-S3 camera, audio, sensor, Telegram, and OpenAI Arduino libraries.
4. Select the correct ESP32-S3 board and upload the sketch.

## Security note

- Never commit real API keys, WiFi credentials, or Telegram tokens.
- The repository uses placeholder strings so it can be published safely.