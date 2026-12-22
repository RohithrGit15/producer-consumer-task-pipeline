#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>
#include "task_queue.h"

#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main()
{
    {
        BoundedQueue<int> q(4);
        for (int i = 0; i < 4; i++)
            q.push(i);
        int v = -1;
        for (int i = 0; i < 4; i++)
        {
            CHECK(q.pop(v));
            CHECK(v == i);
        }
    }

    {
        BoundedQueue<int> q(4);
        q.push(7);
        q.close();
        int v = 0;
        CHECK(q.pop(v));
        CHECK(v == 7);
        CHECK(!q.pop(v));
        CHECK(!q.push(1));
    }

    {
        BoundedQueue<int> q(2);
        std::thread waiter([&] {
            int v;
            bool got = q.pop(v);
            if (got)
                std::printf("unexpected item\n");
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        q.close();
        waiter.join();
    }

    {
        BoundedQueue<int> q(8);
        const int producers = 4, consumers = 4, per = 10000;
        std::atomic<long long> sum{0};
        std::atomic<int> count{0};
        std::vector<std::thread> ps, cs;
        for (int c = 0; c < consumers; c++)
            cs.emplace_back([&] {
                int v;
                while (q.pop(v))
                {
                    sum += v;
                    count++;
                }
            });
        for (int p = 0; p < producers; p++)
            ps.emplace_back([&, p] {
                for (int i = 0; i < per; i++)
                    q.push(p * per + i);
            });
        for (auto& t : ps) t.join();
        q.close();
        for (auto& t : cs) t.join();
        long long n = producers * per;
        CHECK(count == n);
        CHECK(sum == n * (n - 1) / 2);
    }

    std::printf("queue_test: all checks passed\n");
    return 0;
}
