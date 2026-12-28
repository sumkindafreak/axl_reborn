# AXL Brain Console v0.1.0-dev

The next integration stage uses the same S3 bench firmware. AXL combines a bounded conversation, one explicitly captured image or selected JPEG, and explicitly recalled facts from the S3 SD notebook. It does not control motors, listen automatically, write a PC transcript or make cloud calls. The ESP32-P4 remains the final controller; the temporary S3 is a proving ground. There is no integration with Showduino.

## Set up the PC first

Install Python 3.9+ and Ollama if needed; use official installers. Confirm `py -3 --version` works. Follow the vision README for Ollama's **local-only** setting (`OLLAMA_NO_CLOUD=1`, restart and verify logs), and the optional 1.7 GB Moondream download. For conversation, choose a local model already installed, or manually download `ollama pull qwen2.5:0.5b` as the small starter model. No automatic model download.

Double-click CHECK_MODELS.cmd or run:

```
py -3 brain_console.py --list-models
py -3 brain_console.py --model qwen2.5:0.5b
```

Use an exact installed chat model name from the list; the example may differ from your PC. Type a greeting. The conversation stays in RAM, with a small recent history; the model unloads after each successful turn. Real model performance depends on your PC. The system does not claim that it is conscious.

## Add one picture

- Type `/image C:\path\to\frame_000.jpg` to choose an existing safe object photo.
- Or, with the existing S3 CAMERA and PREVIEW running, join the correct private AXL AP from the PC. Disconnect your phone from that AP first (one station limit); stop any browser preview. Type `/look` and confirm. One JPEG is passed to the pinned local Moondream model. `/look What colour is the object?` asks a particular visual question. **No automatic capture or streaming to the AI.**
- Ask a follow-up in ordinary text. The chat model receives the last interpretation, labeled as uncertain and historical, not raw images. It does not have access to a live camera or other tools.

## Add AXL's SD notebook over USB (optional)

The notebook remains on AXL's SD card. Keep the robot motors disconnected, use the verified S3 V0.2.x firmware, and keep the spare card backed up. Install the USB library only if you choose to use this feature: `py -3 -m pip install pyserial==3.5` (free; no automatic package install).

Close Arduino Serial Monitor so the port is available. Find the S3 USB-UART COM port from Arduino IDE's Tools > Port and use the correct number:

```
py -3 brain_console.py --model qwen2.5:0.5b --port COM4
```

COM4 is illustrative, not a guessed port. A COM port can reset an ESP32 when opened even with DTR/RTS inactive; the application waits and checks the existing HELP/STATUS protocol before permitting commands. It will not attach to a different known firmware family. If the serial exchange fails or the device resets, it closes the link and never automatically retries a potentially committed write. Use the actual board and read back state before retrying.

1. `/mount` mounts the SD card. Do not format it if a mount fails.
2. `/remember test_object=red toy car` explicitly writes a new fact (choose an unused key).
3. `/recall test_object` reads that fact and includes it in subsequent conversation context. Ask AXL what you told it about the test object. The PC never invents or automatically writes a memory.
4. Optional: `/forget test_object`, confirm the one disposable key, and verify recall reports NOT FOUND. That clears the PC chat context, but does not securely erase SD sectors. Keep your first owner memory unchanged.
5. `/camera`, `/preview` and `/previewoff` are the same deliberate S3 commands as Serial Monitor. /preview prints temporary credentials only in your terminal (do not send them in chat or GitHub). Join the current AP, then use /look. Credentials never enter model context. If preview shutdown is unconfirmed, power cycle the board. Check the AP disappears; the firmware also has a five-minute timeout.
6. `/clear` clears only the PC session; `/quit` closes the console/serial connection. Stop any active preview first with /previewoff or Serial Monitor. Do not remove the SD card while powered.

## Verification and guardrails

Run `py -3 -m unittest -v test_brain_console test_vision_probe`. Twelve host tests passed (mock serial, malformed responses, model gate, bounded history, explicit memory writes/deletes, no execution of model replies, one-shot vision, and real local loopback HTTP with a fake model). No Windows serial hardware, real inference, or memory transfer was verified by host tests. The first real PC model and USB tests are still required.

All model requests use fixed localhost and require a selected installed local text model; no cloud alias or remote model selection. The actual Ollama instance is trusted and must be configured local only. No host PC memory files, no credential persistence, no automatic identity recognition, no hardware movement. The console uses only the existing S3 explicit commands; future P4 transport must separately be verified and use authenticated networking. Model output is always text and has no authority to issue a device command.
