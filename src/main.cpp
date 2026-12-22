#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
#include "task_queue.h"

using Clock = std::chrono::steady_clock;

struct Task
{
    int id = 0;
    int work = 0;
    Clock::time_point created;
};

struct Stats
{
    double seconds = 0;
    double avg_ms = 0;
    double p95_ms = 0;
    double max_ms = 0;
    bool ok = false;
};

int work_for(int id, int base)
{
    return base * (1 + id % 3);
}

unsigned long long do_work(int id, int work)
{
    unsigned long long h = 1469598103934665603ULL ^ (unsigned long long)id;
    for (int i = 0; i < work; i++)
    {
        h ^= (unsigned long long)(i + id);
        h *= 1099511628211ULL;
    }
    return h;
}

double to_ms(Clock::duration d)
{
    return std::chrono::duration<double, std::milli>(d).count();
}

unsigned long long run_serial(int total, int base, double& seconds)
{
    unsigned long long sum = 0;
    auto t0 = Clock::now();
    for (int id = 0; id < total; id++)
        sum += do_work(id, work_for(id, base));
    seconds = std::chrono::duration<double>(Clock::now() - t0).count();
    return sum;
}

Stats run_pipeline(int producers, int consumers, int per_producer, std::size_t capacity,
                   int base, unsigned long long expected)
{
    int total = producers * per_producer;
    BoundedQueue<Task> queue(capacity);

    std::vector<std::atomic<int>> seen(total);
    for (auto& s : seen)
        s = 0;
    std::atomic<unsigned long long> checksum{0};
    std::vector<std::vector<double>> latencies(consumers);

    std::vector<std::thread> producer_threads;
    std::vector<std::thread> consumer_threads;

    auto start = Clock::now();

    for (int c = 0; c < consumers; c++)
    {
        consumer_threads.emplace_back([&, c] {
            Task t;
            while (queue.pop(t))
            {
                unsigned long long r = do_work(t.id, t.work);
                checksum += r;
                seen[t.id]++;
                latencies[c].push_back(to_ms(Clock::now() - t.created));
            }
        });
    }

    for (int p = 0; p < producers; p++)
    {
        producer_threads.emplace_back([&, p] {
            for (int i = 0; i < per_producer; i++)
            {
                Task t;
                t.id = p * per_producer + i;
                t.work = work_for(t.id, base);
                t.created = Clock::now();
                queue.push(t);
            }
        });
    }

    for (auto& t : producer_threads)
        t.join();
    queue.close();
    for (auto& t : consumer_threads)
        t.join();

    Stats s;
    s.seconds = std::chrono::duration<double>(Clock::now() - start).count();

    std::vector<double> all;
    for (auto& v : latencies)
        all.insert(all.end(), v.begin(), v.end());
    std::sort(all.begin(), all.end());
    double sum = 0;
    for (double x : all)
        sum += x;
    if (!all.empty())
    {
        s.avg_ms = sum / all.size();
        s.p95_ms = all[(size_t)(all.size() * 0.95)];
        s.max_ms = all.back();
    }

    bool ok = (int)all.size() == total && checksum.load() == expected;
    for (auto& x : seen)
        if (x.load() != 1)
            ok = false;
    s.ok = ok;
    return s;
}

int main(int argc, char** argv)
{
    int producers = 2;
    int per_producer = 5000;
    int capacity = 64;
    int base = 20000;
    int repeats = 3;
    if (argc > 1) producers = std::atoi(argv[1]);
    if (argc > 2) per_producer = std::atoi(argv[2]);
    if (argc > 3) capacity = std::atoi(argv[3]);
    if (argc > 4) base = std::atoi(argv[4]);

    int total = producers * per_producer;
    std::printf("producers: %d  tasks: %d  queue capacity: %d  hardware threads: %u\n\n",
                producers, total, capacity, std::thread::hardware_concurrency());

    double serial_s = 0;
    unsigned long long expected = run_serial(total, base, serial_s);
    std::printf("serial baseline: %.3f s  (%.0f tasks/s)\n\n", serial_s, total / serial_s);

    std::printf("%-10s %-9s %-11s %-9s %-11s %-9s %-9s %-9s %s\n", "Consumers", "Time(s)",
                "Tasks/s", "Speedup", "Efficiency", "Avg(ms)", "P95(ms)", "Max(ms)", "Check");

    int counts[] = {1, 2, 4, 8};
    bool all_ok = true;
    for (int n : counts)
    {
        double secs = 0, avg = 0, p95 = 0, mx = 0;
        bool ok = true;
        for (int r = 0; r < repeats; r++)
        {
            Stats s = run_pipeline(producers, n, per_producer, capacity, base, expected);
            secs += s.seconds;
            avg += s.avg_ms;
            p95 += s.p95_ms;
            mx = std::max(mx, s.max_ms);
            ok = ok && s.ok;
        }
        secs /= repeats;
        avg /= repeats;
        p95 /= repeats;
        double speedup = serial_s / secs;
        all_ok = all_ok && ok;
        std::printf("%-10d %-9.3f %-11.0f %-9.2f %-10.1f%% %-9.2f %-9.2f %-9.2f %s\n", n, secs,
                    total / secs, speedup, speedup / n * 100.0, avg, p95, mx, ok ? "PASS" : "FAIL");
    }

    std::printf("\nValidation: %s\n", all_ok ? "every task processed exactly once, checksum matches"
                                              : "MISMATCH");
    return all_ok ? 0 : 1;
}
