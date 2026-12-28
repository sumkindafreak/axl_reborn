# AXL Local Vision Probe v0.1.0-dev

**Goal:** AXL interprets one intentionally selected image using a vision model on the PC. The tested ESP32-S3 is only a temporary camera/SD bench; the final controller remains the ESP32-P4. This package does not change any firmware, SD record, motor output or Showduino project.

## Windows setup (once)

1. Python 3.9+ from https://www.python.org/downloads/windows/ (if already installed, skip).
2. Install and start local Ollama from https://ollama.com/download/windows if you do not already have it. Keep it bound to localhost; do not enable LAN access, API keys or tunnels.
3. Disable cloud features for this local-only experiment. In Windows user environment variables set `OLLAMA_NO_CLOUD=1`, then quit Ollama from its tray icon and restart. Verify its server log says cloud is disabled. Do not replace an existing server JSON file. See [Ollama local FAQ](https://docs.ollama.com/faq).
4. When connected to normal home internet, optionally download the pinned small vision model: run `ollama pull moondream:1.8b` yourself (approximately **1.7 GB**, free local model). It can still be slow or unsupported on an older PC; RAM/GPU and Windows runtime must be checked on your machine. The tool never installs or pulls models. Model reference: https://ollama.com/library/moondream:1.8b. The script checks the published digest prefix `55fc3abd3867` and expected local model size; if those change it deliberately refuses the model.
5. Extract this ZIP into its own folder. Double-click `CHECK_PC.cmd` or open Command Prompt in this folder and run:

   ```
   py -3 vision_probe.py --check
   ```

   Expected: PASS: local Ollama lists pinned moondream:1.8b. This checks presence, not actual inference speed or quality.

## First experiment (recommended: one saved photo)

Use a harmless image of an object on a desk, not a person or private item. After downloading the model, you can disconnect the PC from the internet for the first test. Open Command Prompt in this folder:

```
py -3 vision_probe.py --image "C:\path\to\frame_000.jpg"
```

The PC reads this one selected JPEG in RAM and prints an AI interpretation and elapsed time. It does not overwrite or save the image or answer. No camera/network request is sent to the S3 in this mode. The model may misidentify objects; compare with the real image.

## Second experiment (one current AXL camera image)

1. Keep the servos disconnected. Use the already installed V0.2.0 or V0.2.1 firmware, Serial Monitor at 115200/Newline. Run CAMERA and PREVIEW. There is no need to flash anything new.
2. Stop any browser preview and disconnect the phone from the private AP (one station maximum). Join the **current AXL-Bench** network on the PC using the temporary credentials printed by the device. Do not share those credentials. Verify it is the intended AXL AP (address 192.168.4.1), not another network. The PC may lose normal internet temporarily; local Ollama still runs.
3. Double-click `AXL_LOOK.cmd` and confirm one image, or run `py -3 vision_probe.py --camera`. The tool checks the local model first and fetches **one** JPEG from the known local camera endpoint. No repeated captures, no auto-run, no storage, no facial identification or motor commands.
4. To ask a specific question: `py -3 vision_probe.py --camera --question "What colour is the object in front of you?"`
5. Stop the AP with PREVIEWOFF in Serial Monitor and reconnect your PC to normal Wi-Fi. The existing five-minute expiry also limits the session. For V0.2.1 repeat start/stop and confirm the AP disappears. The tool does not control or extend the session.

If the model is missing, the tool stops before capturing. If camera reports 429, stop browser preview, wait a second and retry manually. No retries occur automatically. If an HTTP connection or model request fails, check Ollama is running and Wi-Fi is joined; local inference timeout is 180 seconds of HTTP inactivity, not a strict total execution deadline. If Python is missing, install it manually before retrying.

## Scope and verification

- Fixed destinations only: camera HTTP 192.168.4.1:80/frame on the manually enabled protected AP; local Ollama HTTP 127.0.0.1:11434. No web calls, external proxy, remote model selection, model autoinstall or redirect following. Ollama local-only configuration and trusted installed model are prerequisites, not independently verified by this app. HTTP on the isolated WPA2 AP is not end-to-end TLS; a final home-LAN bridge will need authenticated transport.
- The script bounds responses and checks JPEG markers, not full decoding. Model text is displayed only; never executed or interpreted as a motion command. No persistence in the script. Windows, Python and Ollama may retain their own normal runtime logs/caches.
- Run `py -3 -m unittest -v test_vision_probe` for offline mock and real loopback HTTP checks. No real model, camera or Windows hardware verified by these tests. Live AXL frame → real local vision model is the next physical gate.
- Official API: https://docs.ollama.com/capabilities/vision and https://docs.ollama.com/api/generate.
