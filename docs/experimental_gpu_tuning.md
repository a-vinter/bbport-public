# Experimental GPU controls

The two-stage draw pipeline can reduce the CPU cost of command decoding and recording,
but its effect depends on the scene and GPU. It remains off in this local profile.
Relaxed readbacks and normal pre-upload remain the defaults.

## Changes

* Stage A briefly spins and then waits on a 32-bit progress generation when draining,
  waiting for a packet, or waiting for ring space. Stage B also announces ring wraps.
  GPU fences, packet ordering, and the existing stage-B sleep handshake are unchanged.
* Pre-upload bounds each request by its page coverage and remaining transfer budget.
  Zero budget submits no uploads. Partial regions resume from the saved cursor.
  A region only contributes to pre-upload churn tracking when bytes were uploaded.
* The launcher exposes a transfer budget of 4, 16 (default), or 32 MiB per frame.
  This limits speculative copies, not VRAM allocation in full pre-upload mode.
  It does not eliminate on-demand copies or guarantee shorter frames.

## Validation on Ryzen 5 5500 / RTX 3060

Queue tests cover packet order, ring wrapping, packet completion, a full queue,
sleep/wake, and shutdown. Repeated and single-core runs and ASan/UBSan passed.
During an artificial 80 ms consumer stall, producer CPU time falls from about
80 ms to about 0.1 ms. This is a CPU-wait result, not a game FPS prediction.

Three final stationary game captures used DLSS Balanced, 1080p output, a 120 FPS
cap, Relaxed readbacks, normal 16 MiB pre-upload, XWayland, identical mods, and
separate saves. Each capture had 10 warmed, focused five-second intervals:

| Build | Draws/frame | FPS | CPU command thread, one core | Median interval p99 |
| --- | ---: | ---: | ---: | ---: |
| Original, pipeline on | 2149 | 74.9 | 95.7% | 14.75 ms |
| Patched, pipeline on | 2106 | 73.5 | 68.0% | 14.65 ms |
| Patched, pipeline off | 1980 | 71.6 | 91.0% | 16.17 ms |

The manually repeated views differ in render workload. These captures confirm
reduced CPU use with the patched pipeline, but do not establish an FPS uplift
or a reliable percentage for pipeline on versus off. GPU utilisation was 95%.
Frame timings come from bbport, not hardware presentation measurements.
No crashes occurred during these short runs; long-session stability is not proven.
Normal pre-upload recorded no speculative bytes in these stationary scenes;
the transfer-budget boundary behavior was checked separately in the native tests.
Precise readbacks were inspected, not enabled or changed in this work.
