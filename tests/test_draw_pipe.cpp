// SPDX-License-Identifier: GPL-2.0-or-later
// Queue ordering, wraparound and backpressure without a game or Vulkan device.
#include <cassert>
#include <cstdio>
#include <semaphore>
#include <time.h>
#include "video_core/renderer_vulkan/vk_draw_pipe.h"

namespace Common {
void SetCurrentThreadName(const char* name) { pthread_setname_np(pthread_self(), name); }
namespace Log {
bool ShouldLog(Level) { return false; }
void Write(std::string_view, Level, const char*, int, const char*, std::string&&) {}
}
}
void assert_fail_impl() { std::abort(); }

namespace {
double CpuMilliseconds() {
    timespec value{};
    assert(clock_gettime(CLOCK_THREAD_CPUTIME_ID, &value) == 0);
    return value.tv_sec * 1000.0 + value.tv_nsec / 1e6;
}
struct Consumer {
    std::binary_semaphore entered{0}, release{0};
    bool pause_first = false;
    u64 expected = 0;
    static void Handle(void* context, const u8* bytes, u32 size) {
        auto& self = *static_cast<Consumer*>(context);
        assert(Vulkan::DrawPipe::OnStageB());
        assert(size == sizeof(u64));
        u64 number;
        std::memcpy(&number, bytes, sizeof(number));
        assert(number == self.expected);
        if (self.pause_first && number == 0) {
            self.entered.release();
            self.release.acquire();
        }
        ++self.expected;
    }
};
void Submit(Vulkan::DrawPipe& pipe, u64 number, u32 reservation = sizeof(u64)) {
    auto* packet = pipe.Begin(reservation);
    std::memcpy(packet, &number, sizeof(number));
    pipe.Commit(sizeof(number));
}
template <typename Wait>
double BlockedCpu(Wait&& wait) {
    Consumer consumer;
    consumer.pause_first = true;
    Vulkan::DrawPipe pipe(Consumer::Handle, &consumer);
    Submit(pipe, 0);
    consumer.entered.acquire();
    std::jthread release([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(80));
        consumer.release.release();
    });
    const auto start = CpuMilliseconds();
    wait(pipe);
    const auto cpu = CpuMilliseconds() - start;
    pipe.Drain();
    assert(consumer.expected == 1);
    return cpu;
}
}

int main() {
    setenv("BB_PIPE_SPIN_US", "0", 1);
    // Enough packets to reuse the 16 MiB ring repeatedly; verify before recycling slots.
    Consumer consumer;
    {
        Vulkan::DrawPipe pipe(Consumer::Handle, &consumer);
        for (u64 i = 0; i < 600000; ++i) {
            Submit(pipe, i);
            if (i % 7919 == 0) {
                pipe.WaitForPacket(i + 1, Vulkan::DrawPipe::ReasonDraw);
                assert(pipe.ReachedPacket(i + 1));
            }
        }
        pipe.Drain();
        assert(pipe.Idle() && pipe.Reached(pipe.Head()));
        assert(consumer.expected == 600000);
        assert(!Vulkan::DrawPipe::OnStageB());
    }
    // Variable sizes leave a short tail at wrap and exercise the zero-size wrap marker.
    consumer.expected = 0;
    {
        Vulkan::DrawPipe pipe(Consumer::Handle, &consumer);
        for (u64 i = 0; i < 12000; ++i) Submit(pipe, i, 511 + (i % 127) * 1024);
        pipe.Drain();
        assert(consumer.expected == 12000);
    }
    const double drain_cpu = BlockedCpu([](auto& pipe) { pipe.Drain(); });
    const double packet_cpu = BlockedCpu([](auto& pipe) {
        pipe.WaitForPacket(1, Vulkan::DrawPipe::ReasonDraw);
    });
    double space_cpu;
    {
        Consumer blocked;
        blocked.pause_first = true;
        Vulkan::DrawPipe pipe(Consumer::Handle, &blocked);
        constexpr u32 reservation = (1 << 20) - 64;
        Submit(pipe, 0, reservation);
        blocked.entered.acquire();
        for (u64 i = 1; i < 16; ++i) Submit(pipe, i, reservation);
        std::jthread release([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(80));
            blocked.release.release();
        });
        const auto start = CpuMilliseconds();
        Submit(pipe, 16, reservation);
        space_cpu = CpuMilliseconds() - start;
        pipe.Drain();
        assert(blocked.expected == 17);
    }
    // Repeated idle/sleep/wake and shutdown while the consumer is parked.
    for (int n = 0; n < 50; ++n) {
        Consumer idle;
        Vulkan::DrawPipe pipe(Consumer::Handle, &idle);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        Submit(pipe, 0);
        pipe.Drain();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::printf("draw-pipe ordering/wrap/wake/shutdown passed; blocked CPU ms: drain=%.3f packet=%.3f space=%.3f\n",
                drain_cpu, packet_cpu, space_cpu);
    // Each wait lasts 80 ms. It must release the core instead of spinning throughout it.
    return drain_cpu < 30 && packet_cpu < 30 && space_cpu < 30 ? 0 : 1;
}
