#pragma once

#ifdef USE_ESP32

#include "emporia_vue.h"

#include "esphome/core/automation.h"

namespace esphome {
namespace emporia_vue {

// Trigger for after statistics sensors are updated
class EmporiaVueUpdateTrigger : public Trigger<> {
 public:
  explicit EmporiaVueUpdateTrigger(EmporiaVueComponent *parent) {
    parent->add_on_update_callback([this]() { this->trigger(); });
  }
};

// Trigger after a start has been captured. Variables: summary (JSON), trace (CSV, one line per cycle;
// empty unless event_trace: true and the heap allows it)
class EmporiaVueStartCapturedTrigger : public Trigger<std::string, std::string> {
 public:
  explicit EmporiaVueStartCapturedTrigger(CycleCaptureConfig *parent) {
    parent->add_on_start_callback(
        [this](std::string summary, std::string trace) { this->trigger(summary, trace); });
  }
};

// Trigger once per part of the trace of a captured start, part 1 first.
// Variables: trace (CSV lines of this part, part 1 starts with the header line), part (1..parts),
// parts, start (start number since boot, same as "start" in the summary)
class EmporiaVueTracePartTrigger : public Trigger<std::string, int, int, int> {
 public:
  explicit EmporiaVueTracePartTrigger(CycleCaptureConfig *parent) {
    parent->add_on_trace_part_callback(
        [this](std::string trace, int part, int parts, int start) { this->trigger(trace, part, parts, start); });
  }
};

}  // namespace emporia_vue
}  // namespace esphome

#endif  // ifdef USE_ESP32
