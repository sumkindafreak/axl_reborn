"use strict";

const byId = id => document.getElementById(id);
const model = byId("model"), input = byId("message"), voice = byId("voice");
const status = byId("state"), transcript = byId("transcript");
const recogType = window.SpeechRecognition || window.webkitSpeechRecognition;
const synth = window.speechSynthesis;
const language = "en-GB";
let history = [], generation = 0, pending = null, recognition = null;
let timer = 0, utterance = null;

function jaw(percent) {
  const n = Math.min(100, Math.max(0, percent));
  byId("jaw").textContent = n + "%";
  byId("jawGraphic").setAttribute("transform", "translate(0 " + (n * 0.13) + ")");
}
function add(role, text) {
  const row = document.createElement("p"), who = document.createElement("strong");
  who.textContent = role + ":";
  row.append(who, document.createTextNode(text));
  transcript.append(row);
  while (transcript.childElementCount > 24) transcript.firstElementChild.remove();
  transcript.scrollTop = transcript.scrollHeight;
}
function stopSpeech() {
  clearTimeout(timer);
  timer = 0;
  utterance = null;
  if (synth) synth.cancel();
  jaw(0);
}
function interrupt() {
  generation += 1;
  if (pending) pending.abort();
  pending = null;
  if (recognition) recognition.abort();
  recognition = null;
  stopSpeech();
  status.textContent = "Idle";
}
function localVoice() {
  if (!synth) return null;
  const safe = synth.getVoices().filter(v => v.localService === true && /^en(?:-|$)/i.test(v.lang));
  return safe.find(v => /^en-GB$/i.test(v.lang)) || safe[0] || null;
}
function speak(text, id) {
  if (!byId("speak").checked) return;
  const v = localVoice();
  if (!v || !window.SpeechSynthesisUtterance) {
    voice.textContent = "No on-device English voice found. AXL's answer is available as text.";
    return;
  }
  const said = new SpeechSynthesisUtterance(text);
  said.voice = v;
  said.lang = v.lang;
  utterance = said;
  function current() { return id === generation && said === utterance; }
  function pulse(n) {
    if (!current()) return;
    clearTimeout(timer);
    jaw(n);
    timer = setTimeout(() => { if (current()) jaw(0); }, 160);
  }
  said.onstart = () => { if (current()) { status.textContent = "Speaking · virtual jaw"; pulse(40); } };
  said.onboundary = e => {
    if (!current() || !e || e.name === "sentence") return;
    pulse(32 + Math.min(42, (e.charLength || 4) * 6));
  };
  function end() {
    if (!current()) return;
    clearTimeout(timer); timer = 0; utterance = null;
    jaw(0); status.textContent = "Idle";
  }
  said.onend = end;
  said.onerror = () => { if (current()) voice.textContent = "Local voice playback unavailable; text reply kept."; end(); };
  synth.speak(said);
}
async function json(url, options) {
  const r = await fetch(url, options);
  const body = await r.json();
  if (!r.ok) throw Error(body.error || "Studio request did not complete.");
  return body;
}
async function refresh() {
  const old = model.value;
  byId("refresh").disabled = true;
  try {
    const {models} = await json("/api/models");
    model.replaceChildren();
    for (const name of models) model.add(new Option(name, name));
    if (models.includes(old)) model.value = old;
    model.disabled = models.length === 0;
    byId("send").disabled = model.disabled;
    byId("connection").textContent = models.length ? "Connected to local Ollama." : "No installed local model. See Setup in the ZIP.";
  } catch (e) {
    model.replaceChildren();
    model.disabled = byId("send").disabled = true;
    byId("connection").textContent = e.message;
  } finally {
    byId("refresh").disabled = false;
  }
}
async function send(text) {
  const clean = text.trim();
  if (!clean || !model.value) return;
  interrupt();
  const id = generation;
  const abort = new AbortController();
  pending = abort;
  input.value = "";
  const turn = {role:"user", content:clean.slice(0, 450)};
  const messages = [...history.slice(-8), turn];
  add("You", turn.content);
  status.textContent = "Thinking";
  try {
    const {reply} = await json("/api/chat", {method:"POST", headers:{"Content-Type":"application/json"},
      body:JSON.stringify({model:model.value,messages}), signal:abort.signal});
    if (id !== generation) return;
    history = [...messages, {role:"assistant",content:reply}].slice(-8);
    add("AXL", reply);
    status.textContent = "Idle";
    speak(reply, id);
  } catch (e) {
    if (id === generation) { add("Studio", e.message); status.textContent = "Idle"; }
  } finally {
    if (id === generation) pending = null;
  }
}
async function micAvailable() {
  if (!recogType || typeof recogType.available !== "function" || !("processLocally" in recogType.prototype)) {
    voice.textContent = "On-device mic unavailable in this browser. Type to talk to AXL.";
    return;
  }
  try {
    const available = await recogType.available({langs:[language], processLocally:true});
    byId("mic").disabled = available !== "available";
    voice.textContent = available === "available"
      ? "Mic is push-to-talk and on-device. Review the words before sending."
      : "The on-device English (UK) speech pack is not installed. Type instead.";
  } catch (_) {
    voice.textContent = "On-device microphone unavailable. Type instead.";
  }
}
function listen() {
  if (byId("mic").disabled) return;
  interrupt();
  const id = generation;
  const r = new recogType();
  recognition = r;
  r.processLocally = true;
  r.lang = language;
  r.continuous = false;
  r.interimResults = false;
  r.onresult = event => {
    if (id !== generation) return;
    input.value = event.results[0][0].transcript.slice(0, 450);
    input.focus();
  };
  r.onend = () => { if (id === generation) { recognition = null; status.textContent = "Idle"; } };
  r.onerror = () => { if (id === generation) voice.textContent = "Local microphone unavailable; you can still type."; };
  try { r.start(); status.textContent = "Listening locally"; }
  catch (_) { recognition = null; status.textContent = "Idle"; voice.textContent = "Could not start the local microphone."; }
}
byId("ask").addEventListener("submit", e => { e.preventDefault(); void send(input.value); });
byId("refresh").addEventListener("click", () => void refresh());
byId("stop").addEventListener("click", interrupt);
byId("clear").addEventListener("click", () => { interrupt(); history = []; transcript.replaceChildren(); });
byId("mic").addEventListener("click", listen);
byId("speak").addEventListener("change", () => {
  if (!byId("speak").checked && utterance) { stopSpeech(); status.textContent = "Idle"; }
});
window.addEventListener("pagehide", interrupt);
void refresh();
void micAvailable();
