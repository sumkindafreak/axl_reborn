// Standalone ESP32-P4 scheduling demonstration. No peripheral bus, PWM,
// motor power, servo control, PTT, camera, network or physical arming path.
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include "src/MotionScheduler.hpp"

using namespace axl::motion_sim;
constexpr UBaseType_t queueDepth = 8;
constexpr uint32_t STOP_BIT = 1, OVERFLOW_BIT = 2;
static QueueHandle_t events = nullptr, frames = nullptr;
static TaskHandle_t motionTask = nullptr;
static char line[48]{};
static size_t used = 0;
static bool discard = false;
static bool streamFrames = false;

static void runMotion(void*) {
  Scheduler scheduler;
  Journal journal;
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    uint32_t notices = 0;
    xTaskNotifyWait(0, UINT32_MAX, &notices, 0);
    if (notices) {
      xQueueReset(events);
      if (notices & OVERFLOW_BIT) scheduler.trip(Fault::Overflow);
      if (notices & STOP_BIT) scheduler.accept({Input::StopPreview}, millis());
    } else {
      // Bounded queue drain, one owner of scheduler and journal.
      for (UBaseType_t i = 0; i < queueDepth; ++i) {
        Event e;
        if (xQueueReceive(events, &e, 0) != pdPASS) break;
        scheduler.accept(e, millis());
      }
    }
    // The latest coherent preview overwrites an in-memory queue only.
    const Frame frame = scheduler.step(millis(), journal);
    xQueueOverwrite(frames, &frame);
    vTaskDelayUntil(&last, pdMS_TO_TICKS(tickMs));
  }
}

static void sendEvent(const Event& e) {
  if (!motionTask) return;
  if (xQueueSend(events, &e, 0) != pdPASS) {
    xTaskNotify(motionTask, OVERFLOW_BIT, eSetBits);
    Serial.println("SIM_ONLY overflow; preview fault pending");
  }
}
static void printFrame() {
  Frame f;
  if (!frames || xQueuePeek(frames, &f, 0) != pdPASS) {
    Serial.println("SIM_ONLY no frame available"); return;
  }
  Serial.printf("SIM_ONLY seq=%lu t=%lu state=%u fault=%u body=%u speech=%u eyeX=%d eyeY=%d jaw=%d yaw=%d pitch=%d roll=%d suppressed=%u\n",
    (unsigned long)f.sequence, (unsigned long)f.time, (unsigned)f.state, (unsigned)f.fault,
    (unsigned)f.bodyActive, (unsigned)f.speechActive, f.pose.eyeX, f.pose.eyeY, f.pose.jaw,
    f.pose.yaw, f.pose.pitch, f.pose.roll, (unsigned)f.suppressed);
}
static void dispatch(const char* s) {
  if (strcmp(s, "STATUS") == 0) { printFrame(); return; }
  if (strcmp(s, "STREAM ON") == 0) { streamFrames = true; return; }
  if (strcmp(s, "STREAM OFF") == 0) { streamFrames = false; return; }
  if (!motionTask) { Serial.println("SIM_ONLY unavailable"); return; }
  if (strcmp(s, "STOP") == 0) {
    xTaskNotify(motionTask, STOP_BIT, eSetBits);
    return;
  }
  Event e{};
  e.posted = millis();
  if (strcmp(s, "START") == 0) e.input = Input::StartPreview;
  else if (strcmp(s, "CLEAR") == 0) e.input = Input::ClearFault;
  else if (strcmp(s, "SILENCE") == 0) e.input = Input::Silence;
  else if (strncmp(s, "SPEECH ", 7) == 0) {
    const char* p = s + 7;
    int n = 0;
    if (!*p) { Serial.println("SIM_ONLY invalid speech level"); return; }
    for (; *p; ++p) {
      if (*p < '0' || *p > '9') { Serial.println("SIM_ONLY invalid speech level"); return; }
      n = n * 10 + *p - '0';
      if (n > 1000) { Serial.println("SIM_ONLY invalid speech level"); return; }
    }
    e.input = Input::Speech;
    e.level = static_cast<int16_t>(n);
  } else {
    if (!axl::preview::parse(s, e.gesture) || e.gesture == Gesture::Speaking) {
      Serial.println("SIM_ONLY unknown command"); return;
    }
    e.input = Input::Gesture;
    e.level = 700;
  }
  sendEvent(e);
}
void setup() {
  Serial.begin(115200);
  events = xQueueCreate(queueDepth, sizeof(Event));
  frames = xQueueCreate(1, sizeof(Frame));
  if (!events || !frames ||
      xTaskCreate(runMotion, "AXL-model", 4096, nullptr, 2, &motionTask) != pdPASS) {
    motionTask = nullptr;
    Serial.println("SIM_ONLY task setup failed; no preview"); return;
  }
  Serial.println("SIM_ONLY stopped; START, STOP, CLEAR, STATUS, STREAM ON/OFF, NOD, SHAKE, CURIOUS, THINKING, LISTENING, IDLE, SPEECH 0..1000, SILENCE");
}
void loop() {
  for (size_t n = 0; n < 64 && Serial.available(); ++n) {
    int b = Serial.read();
    if (b == '\r') continue;
    if (b == '\n') {
      if (!discard && used) { line[used] = 0; dispatch(line); }
      used = 0; discard = false;
    } else if (!discard) {
      if (b < 32 || b > 126 || used >= sizeof(line) - 1) discard = true;
      else line[used++] = static_cast<char>(b);
    }
  }
  static uint32_t lastPrint = 0;
  if (streamFrames && millis() - lastPrint >= 100) {
    lastPrint = millis(); printFrame();
  }
  delay(2);
}
