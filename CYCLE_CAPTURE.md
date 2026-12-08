# Cycle capture: start / inrush measurements

To build one from a stock Vue 2 (flashing, wiring, Home Assistant logging), see [INRUSH_METER.md](INRUSH_METER.md).
Prebuilt SAMD09 firmware is in [`samd09/`](samd09).

With the **cycle-capture SAMD09 firmware** (`gekkehenkie11/emporia-samd09`, branch `cycle-capture`) the
Vue delivers one record per mains cycle: the RMS of the 3 voltages and 3 mains currents over that cycle, the
peak sample of the mains currents and two selectable 50A CT inputs. This component reads those records,
detects motor starts and reports for every start:

- the highest one-cycle RMS current
- the RMS over the first 100 ms (the same window a Fluke clamp uses for "inrush"; ±1 cycle)
- the highest instantaneous current
- the start duration (until the current stays below `settle_factor` x running current)
- the RMS current over the whole start (onset to end of the start): the number to hold against an inverter's
  overload rating (for example 150% for 10 s), together with the duration
- the voltage before the start, the lowest one-cycle voltage and the sag in %
- the frequency range during the start
- whether a CT reached the ADC limit (then the peak values are too low)

The regular sensors keep working exactly as before. Without the new SAMD09 firmware the component logs an
error once and disables only the cycle capture.

## Example

```yaml
sensor:
  - platform: emporia_vue
    i2c_id: i2c_a
    phases:
      - id: phase_a
        input: BLACK
        calibration: 0.022
      - id: phase_b
        input: RED
        calibration: 0.022
      - id: phase_c
        input: BLUE
        calibration: 0.022
    ct_clamps:
      - { phase_id: phase_a, input: "A", current: { name: "Compressor L1" } }
      - { phase_id: phase_b, input: "B", current: { name: "Compressor L2" } }
      - { phase_id: phase_c, input: "C", current: { name: "Compressor L3" } }
    cycle_capture:
      trigger_current: 100            # A, any mains phase; a start is captured when it rises above this
      mains_current_multiplier: 3.0   # 600A CTs on the mains inputs (stock CTs: 1.0)
      aux_inputs: [1, 2]              # optional: two 50A CT inputs recorded per cycle as well
      max_current:                    # live: highest one-cycle RMS since the last publish (every live_interval)
        name: "Compressor max cycle current"
      min_voltage:
        name: "Compressor min cycle voltage"
      start_peak_current:
        name: "Start peak current"
      start_inrush_100ms:
        name: "Start inrush 100 ms"
      start_peak_instant:
        name: "Start peak instant"
      start_running_current:
        name: "Start running current"
      start_rms_current:
        name: "Start RMS current"
      start_duration:
        name: "Start duration"
      start_voltage_min:
        name: "Start voltage min"
      start_voltage_sag:
        name: "Start voltage sag"
      start_clipped:
        name: "Start clipped"
      start_count:
        name: "Start count"
      on_start_captured:
        - homeassistant.event:
            event: esphome.compressor_start
            data:
              device: compressor-2
              summary: !lambda 'return summary;'
```

`summary` is a JSON string. `trace` is empty unless `event_trace: true`: the whole CSV trace is about
25-30 kB, the automation copies it a few times, and on a Vue 2 a failed allocation aborts the ESP32
(`Reason: Abort` in `operator new`, called from `HomeAssistantServiceCallAction`). With `event_trace: true`
it is only passed when the largest free heap block is at least 5x its size.

For the full trace use `on_trace_part`: the trace in parts of `trace_part_lines` lines (48 by default,
about 3.5 kB), one part per `trace_part_interval`. Part 1 starts with the header line. Each part checks
the heap first; if there is not enough room for 5 s, a placeholder line `# part N of M not sent` goes out instead.

```yaml
      on_trace_part:
        - homeassistant.event:
            event: esphome.compressor_trace
            data:
              device: compressor-2
              start: !lambda 'return to_string(start);'
              part: !lambda 'return to_string(part);'
              parts: !lambda 'return to_string(parts);'
              trace: !lambda 'return trace;'
```

With `log_trace: true` (default) the trace is also written to the log, 4 lines per loop so the loop never
blocks. Copy it from `esphome logs` into a spreadsheet.

Example log of a start (simulated: grid, 600A CTs, locked-rotor current 444 A):

```
Start 1: peak 442 A (one cycle), inrush 100 ms 266 A, instant 628 A, start RMS 315 A over 0.98 s, running 50.0 A,
         Vmin 116.7 V (sag 8.1%), f 59.85-60.12 Hz, clipped: -, gaps 0
start 1 trace: t_ms,i_A,i_B,i_C,pk_A,pk_B,pk_C,v_BLACK,v_RED,v_BLUE,hz,clip,flags,aux0,aux1
start 1 trace: 0,266.4,266.4,266.5,378,377,378,121.4,121.4,121.4,59.99,0,0,4.09,82.43
start 1 trace: 200,441.1,441.9,442.3,627,628,627,116.7,117.0,117.0,59.85,0,0,4.12,87.76
...
```

## Options

| Option | Default | |
|---|---|---|
| `trigger_current` | 100 | A. Capture when any mains phase rises above this |
| `rearm_current` | trigger / 2 | A. All phases must be below this for 0.2 s before the next capture. The start onset (t = 0) is the first cycle above this level, so a part-winding first step or a current-limited start below the trigger is included |
| `pre_trigger` | 500ms | kept before the onset |
| `post_trigger` | 5s | recorded after the trigger |
| `settle_factor` | 1.3 | the start ends when the current stays below this x the running current (RMS of the last 0.5 s) |
| `mains_current_multiplier` | 1.0 | for mains CTs with another rating than the stock ones (600A: 3.0, if its output at 600 A equals the stock CT at 200 A — check with a clamp meter) |
| `aux_inputs` | none | up to two 50A CT inputs (1..16) recorded per cycle |
| `aux_current_multiplier` | 1.0 | |
| `poll_interval` | 50ms | how often the ring buffer is read (max 400ms; the ring holds ~0.5 s) |
| `live_interval` | 1s | publish interval of the live sensors |
| `log_trace` | true | write the trace to the log |
| `event_trace` | false | pass the whole trace to `on_start_captured` as `trace` (only when the heap allows it) |
| `on_trace_part` | | automation per part of the trace. Variables: `trace`, `part`, `parts`, `start` |
| `trace_part_lines` | 48 | lines per part (2..200) |
| `trace_part_interval` | 250ms | time between parts |
| `frame_rate` | measured | SAMD09 ADC frames per second. Leave out: it is measured against the ESP32 clock over 60 s windows |

Live sensors: `max_current`, `min_voltage`, `min_frequency`, `max_frequency`.
Per start: `start_peak_current`, `start_inrush_100ms`, `start_peak_instant`, `start_rms_current`, `start_running_current`,
`start_duration`, `start_voltage_min`, `start_voltage_sag`, `start_clipped` (0/1), `start_count`.
Per start values are the maximum over the phases (voltage: minimum over the wires); the JSON has them per phase.
SAMD09 health (needs SAMD09 firmware v2): `isr_max_time`, `isr_load`, `adc_overruns`, see below.

## SAMD09 interrupt timing

The SAMD09 processes every ADC frame (25974 per second, 38.5 us apart) in its DMA interrupt. That interrupt must
be finished before the next frame arrives, otherwise samples are lost. SAMD09 firmware v2 measures this itself
(SysTick, in CPU cycles) and reports it in the status message; nothing has to be connected to the board.

| Sensor | Meaning |
|---|---|
| `isr_max_time` | longest DMA interrupt since the previous publish (every `live_interval`), in us |
| `isr_load` | the same as a percentage of the ADC frame period. Must stay below 100%; aim for less than 90% |
| `adc_overruns` | ADC results that were overwritten before the DMA took them (= lost samples) since ESP boot. Must stay 0 |

The measurement covers the interrupt from its first to its last instruction; entry and exit add about 1 us
(~45 CPU cycles) on top. The conversion to us uses the measured frame rate (after the first minute).
The component also logs once a minute, as a warning above 90% or when overruns occur (example values):

```
Cycle capture: longest DMA interrupt 27.81 us = 72.2% of the 38.50 us ADC frame (since boot 28.02 us), ADC overruns 0
```

With one publish per second, a `max` filter keeps Home Assistant quiet:

```yaml
      isr_max_time:
        name: "SAMD09 interrupt max"
        filters:
          - max:
              window_size: 60
              send_every: 60
      isr_load:
        name: "SAMD09 interrupt load"
        filters:
          - max:
              window_size: 60
              send_every: 60
      adc_overruns:
        name: "SAMD09 ADC overruns"
```

## Reading the results

- **clipped**: the CT/ADC reached its limit. With the stock 200A CTs that happens at about 263 A RMS
  (372 A peak). Peak and inrush values are then lower than reality. Use higher rated CTs.
- **gaps**: records were lost (the ESP did not read in time). **merged**: the SAMD09 main loop was late and a
  record covers two cycles. Both should be 0.
- **settled: false**: the current was still above the settle level at the end of the trace (increase
  `post_trigger`, or the motor did not come up to speed).
- **100 ms vs the whole start**: `start_inrush_100ms` uses the same window as a Fluke clamp and is there to check
  the measurement against one. Whether an inverter can carry a start is decided by `start_rms_current` and
  `start_duration`, and the full trace shows how the current develops.
- **t = 0** is the first cycle above `rearm_current`. The start can begin mid-cycle, so the first cycle may be
  lower.

## Checking against a Fluke

Put the Fluke (inrush mode) and the Emporia CT on the same conductor and compare the Fluke value with
`inrush_100ms_a` of the same start. They should agree within a few percent; then the rest of the trace is right
as well.

## Implementation

- `cycle_capture.h/.cpp`: protocol, record checks and the start analysis. No ESPHome dependencies, unit tested
  on a PC together with the real SAMD09 firmware (see `test/` in the SAMD09 repository).
- The analyzer keeps raw 32-byte records (a 5 s trace is ~11 kB) and generates trace lines on demand.
