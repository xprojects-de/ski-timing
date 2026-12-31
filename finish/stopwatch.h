#ifndef STOPWATCH_H
#define STOPWATCH_H

#include <Wire.h>
#include "customFilesystem.h"
#include <freertos/queue.h>

// Racers on course at the same time. A start beyond this is ignored.
#define STOPWATCH_MAX_ON_COURSE 5

class StopWatch {

private:
  int64_t _lastTime;
  int64_t _offset;
  bool _isContinuousMode;
  QueueHandle_t _startTimeQueue;
  uint64_t _lastFinishTimestamp;

  // For the web page only, timing never reads it. The start queue shows just its oldest entry, the page lists
  // every racer on course. So the last starts are also kept here, newest last, in a queue of length 1 that always
  // holds the current list: written by the main loop only, read by the web server task without taking it out.
  struct RecentStarts {
    int count;
    int64_t times[STOPWATCH_MAX_ON_COURSE];
  };
  QueueHandle_t _recentStartsQueue;

  bool addStart(int64_t startTime);

public:
  StopWatch();
  ~StopWatch();

  void setOffset(int64_t offset);
  void triggerStart(uint64_t time);
  void triggerFinish(CFs* fs_instance);
  void triggerFinishWithTimestamp(CFs* fs_instance, uint64_t timestamp);
  String draw();
  void setContinuousMode(bool continuousMode);
  bool isContinuousMode();
  bool reset();
  int getQueueSize();
  int getRunningTimes(int64_t* runningMs, int maxCount);
  bool discardOldestStart();

  static String formatTime(int64_t ms);
};

#endif