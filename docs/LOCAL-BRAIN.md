# AXL Local Brain Studio · development preview

AXL can have a real conversation through an **installed local Ollama model**.
The Studio runs on your Windows PC. It does not connect to Arduino, PCA9685,
Showduino, paid AI APIs, or cloud voice services. No model weights are bundled.

## Windows: start with typed chat

1. Install [Python 3](https://www.python.org/downloads/windows/) if you don't
   already have it, and [Ollama for Windows](https://docs.ollama.com/windows).
   Use Ollama's local-only setting. In `%USERPROFILE%\.ollama\server.json`, add
   `"disable_ollama_cloud": true` to the existing JSON object (preserve other
   settings), then quit and restart Ollama. Alternatively launch Ollama with
   `OLLAMA_NO_CLOUD=1`. Check `Ollama cloud disabled: true` in its log before
   entering private dialogue. See [Ollama’s official local-only guide](https://docs.ollama.com/faq).
2. If you already have a local chat model, use it. Otherwise, on the older PC
   start with `ollama pull qwen2.5:0.5b` to check responsiveness; on the gaming
   PC try `ollama pull qwen2.5:3b` for better conversation. These downloads
   are manual and model behaviour/performance still needs checking on your PC.
   A local model does not need a paid API key. Check the chosen model's licence
   before redistributing it.
3. Extract the full ZIP and double-click `studio\start-windows.cmd`. If you
   prefer a terminal, run `py -3 studio/serve.py --open` from the project
   root. Open the printed `http://127.0.0.1:8765` address. Do **not** expose
   that port to the LAN or Internet. If 8765 is in use, add `--port 8766`.
4. Choose a model and ask “AXL, what are you curious about?” Use **Interrupt**
   to stop speech, close the virtual jaw and ignore a pending answer. The
   disconnected browser does not guarantee immediate cancellation inside Ollama;
   if a new request finds the previous inference still running, wait and retry.
   **Clear chat** discards the recent dialogue from this page. Reloading also
   discards it. No transcript file or durable memory is created by Studio.

## Voice and virtual expression

- Answers are always displayed as text. A browser-advertised **local** English
  system voice is used when available; no cloud voice fallback is selected.
- **Use local mic** appears enabled only where the browser reports on-device
  English (UK) speech recognition ready. It listens once after a click,
  puts the transcript into the input, and lets you review it before sending.
  Studio never auto-installs a speech pack or falls back to remote recognition.
  If unsupported, type the message instead.
- The illustrated jaw follows word boundary events when the voice supplies them.
  This is a timing preview, **not** phoneme matching, waveform analysis, or
  hardware calibration. It closes on interruption, completion, or a lost
  boundary event. Listening and thinking are status indicators, not movements.
- AXL's tone comes from a short system prompt, and the browser sends a bounded
  recent history to the local model. It receives no browser tools, no camera,
  no actuator commands, no tool results, and no stored identities.

## Verification and what remains

Run `python -m unittest discover -s studio -v` from the project root. These
tests use a loopback Ollama fixture; they test model selection, requests, local
access limits and rejection of cloud aliases, not the quality of a real model.
The optional Playwright check tests the browser UI using simulated mic and
system voice, including interruption and closing the virtual jaw. Run
`node studio/browser-smoke.cjs` with Playwright plus a Chromium install;
`AXL_CHROMIUM` can point to an existing browser binary.

Ollama inference, voice quality and microphone permissions on Toby’s Windows
PC are a separate verification step. Physical motion is unchanged and still
requires the [bench commissioning gates](BENCH-COMMISSIONING.md). No servo
power, Arduino flash, link or actuator calibration is needed for this trial.

References: [Ollama Chat API](https://docs.ollama.com/api/chat),
[model list API](https://docs.ollama.com/api/tags),
[Qwen2.5 model sizes](https://ollama.com/library/qwen2.5).
