#include "stopwatch.h"

// Normal mode: one finish per racer - legs and trailing poles break the light barrier again within ~0.5 s.
// Continuous mode is timed by hand on the button, never with the light barrier, so it only filters bounce.
#define DEBOUNCE_TIME_NORMAL_US 1000000
#define DEBOUNCE_TIME_CONTINUOUS_US 50000

StopWatch::StopWatch() {
  _lastTime = 0;
  _offset = 0;
  _isContinuousMode = false;
  _lastFinishTimestamp = 0;
  _startTimeQueue = xQueueCreate(STOPWATCH_MAX_ON_COURSE, sizeof(int64_t));
  _recentStartsQueue = xQueueCreate(1, sizeof(RecentStarts));
}

StopWatch::~StopWatch() {
  if (_startTimeQueue != NULL) {
    vQueueDelete(_startTimeQueue);
    _startTimeQueue = NULL;
  }
  if (_recentStartsQueue != NULL) {
    vQueueDelete(_recentStartsQueue);
    _recentStartsQueue = NULL;
  }
}

// Puts a start into the start queue and, if it was accepted, appends it to the list for the web page.
bool StopWatch::addStart(int64_t startTime) {
  if (xQueueSend(_startTimeQueue, &startTime, 0) != pdTRUE) return false;
  if (_recentStartsQueue == NULL) return true;

  RecentStarts recent;
  if (xQueuePeek(_recentStartsQueue, &recent, 0) != pdTRUE) recent.count = 0;

  if (recent.count == STOPWATCH_MAX_ON_COURSE) {
    // Full: drop the oldest. It has left the start queue long ago, otherwise the start would not have fitted.
    for (int i = 1; i < recent.count; i++) {
      recent.times[i - 1] = recent.times[i];
    }
    recent.count--;
  }
  recent.times[recent.count++] = startTime;

  xQueueOverwrite(_recentStartsQueue, &recent);
  return true;
}

void StopWatch::setOffset(int64_t offset) {
  _offset = offset;
}

void StopWatch::triggerStart(uint64_t time) {

  if (_startTimeQueue == NULL) return;

  // Start-unit µs → finish-local µs, converted once on arrival: "time:" is only accepted while synced, so the
  // offset is valid now. Everything after this is finish-local, so a later re-sync (start unit rebooted) cannot
  // turn a racer already on course into a wrong time.
  int64_t startTime = (int64_t)time - _offset;

  if (_isContinuousMode) {

    if (uxQueueMessagesWaiting(_startTimeQueue) == 0) {
      addStart(startTime);
      Serial.println("[STOPWATCH] Continuous mode: set startTime");
    } else {
      Serial.println("[STOPWATCH] Continuous mode:startTime still triggered");
    }
    return;
  }

  if (!addStart(startTime)) {
    Serial.printf("[STOPWATCH] WARNING: start ignored, already %d racers on course\n", STOPWATCH_MAX_ON_COURSE);
  } else {
    Serial.printf("[STOPWATCH] Start time added to queue. Queue size: %d\n", uxQueueMessagesWaiting(_startTimeQueue));
  }
}

void StopWatch::triggerFinish(CFs* fs_instance) {
  triggerFinishWithTimestamp(fs_instance, (uint64_t)esp_timer_get_time());
}

void StopWatch::triggerFinishWithTimestamp(CFs* fs_instance, uint64_t timestamp) {

  const int64_t debounceTime = _isContinuousMode ? DEBOUNCE_TIME_CONTINUOUS_US : DEBOUNCE_TIME_NORMAL_US;

  // Signed: the button reports on release and the light barrier when the beam is free again, so a finish can
  // arrive after a later one. Its negative distance must count as "too close", not wrap to a huge value.
  const int64_t sinceLastFinish = (int64_t)(timestamp - _lastFinishTimestamp);

  if (_lastFinishTimestamp != 0 && sinceLastFinish < debounceTime) {
    Serial.printf("[STOPWATCH] Finish ignored: debounce active (%lld us since last trigger, mode: %s)\n", sinceLastFinish, _isContinuousMode ? "continuous" : "normal");
    return;
  }

  _lastFinishTimestamp = timestamp;

  const int64_t finishTime = (int64_t)timestamp;

  if (_startTimeQueue == NULL) return;

  int64_t startTime;

  if (_isContinuousMode) {

    if (xQueuePeek(_startTimeQueue, &startTime, 0) != pdTRUE) {

      if (addStart(finishTime)) {
        Serial.println("[STOPWATCH] Continuous mode: start time set");
      }
      return;
    }

  } else {

    if (xQueueReceive(_startTimeQueue, &startTime, 0) != pdTRUE) {
      Serial.println("[STOPWATCH] No start time in queue, finish ignored");
      return;
    }
  }

  int64_t elapsed = finishTime - startTime;
  _lastTime = elapsed / 1000;

  fs_instance->append(_lastTime);

  Serial.printf("[STOPWATCH] Finish recorded: %lld ms. Queue size: %d\n", _lastTime, uxQueueMessagesWaiting(_startTimeQueue));
}

String StopWatch::formatTime(int64_t ms) {

  if (ms < 0) ms = 0;

  // Use a static buffer to avoid heap allocation on every call
  static char buf[16];
  int seconds = (int)(ms / 1000);
  int hundredths = (int)((ms % 1000) / 10);
  snprintf(buf, sizeof(buf), "%d.%02d", seconds, hundredths);
  return String(buf);
}

String StopWatch::draw() {

  int64_t currentElapsed = 0;

  if (_startTimeQueue != NULL) {
    int64_t oldestStartTime;
    if (xQueuePeek(_startTimeQueue, &oldestStartTime, 0) == pdTRUE) {
      int64_t currentTime = esp_timer_get_time();
      if (currentTime > oldestStartTime) {
        currentElapsed = (currentTime - oldestStartTime) / 1000;
      }
    }
  }

  // Use a static buffer to avoid two String temporaries per call
  static char drawBuf[32];
  int lSec = (int)(_lastTime / 1000);
  int lHun = (int)((_lastTime % 1000) / 10);
  int cSec = (int)(currentElapsed / 1000);
  int cHun = (int)((currentElapsed % 1000) / 10);
  snprintf(drawBuf, sizeof(drawBuf), "%d.%02d / %d.%02d", lSec, lHun, cSec, cHun);
  return String(drawBuf);
}

void StopWatch::setContinuousMode(bool continuousMode) {
  _isContinuousMode = continuousMode;
}

bool StopWatch::isContinuousMode() {
  return _isContinuousMode;
}

bool StopWatch::reset() {
  _lastTime = 0;
  _lastFinishTimestamp = 0;

  if (_startTimeQueue != NULL) {
    xQueueReset(_startTimeQueue);
  }

  return true;
}

int StopWatch::getQueueSize() {
  if (_startTimeQueue == NULL) return 0;
  return uxQueueMessagesWaiting(_startTimeQueue);
}

// Time on course so far of every racer in ms, oldest first. Returns how many were written.
int StopWatch::getRunningTimes(int64_t* runningMs, int maxCount) {
  if (_recentStartsQueue == NULL) return 0;

  RecentStarts recent;
  if (xQueuePeek(_recentStartsQueue, &recent, 0) != pdTRUE) return 0;

  // The start queue only ever loses its oldest entry (finish, fall) or all of them (reset), so the racers on
  // course are always the newest starts of the list - as many as the start queue holds. A start arriving between
  // the two reads can show a wrong line for one poll; the recorded times never come from here.
  int count = getQueueSize();
  if (count > recent.count) count = recent.count;
  if (count > maxCount) count = maxCount;

  const int64_t now = esp_timer_get_time();
  const int64_t* onCourse = &recent.times[recent.count - count];
  for (int i = 0; i < count; i++) {
    // A start can lie slightly in the future right after a re-sync; show 0 instead of a negative time.
    runningMs[i] = now > onCourse[i] ? (now - onCourse[i]) / 1000 : 0;
  }

  return count;
}

bool StopWatch::discardOldestStart() {
  if (_startTimeQueue == NULL) return false;

  int64_t discardedTime;
  if (xQueueReceive(_startTimeQueue, &discardedTime, 0) == pdTRUE) {
    Serial.printf("[STOPWATCH] Fall detected: remove oldest startTime (%lld us)\n", discardedTime);
    return true;
  }
  Serial.println("[STOPWATCH] discardOldestStart: Queue still empty.");
  return false;
}
