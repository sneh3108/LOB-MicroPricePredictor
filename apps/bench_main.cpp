#include "lob/features.hpp"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <vector>

int main(int argc, char** argv) {
    const std::size_t n = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1000000;
    if (n < 1000) { std::cerr << "iterations must be >= 1000\n"; return 2; }
    lob::BookSnapshot book;
    book.bids[0] = {99999.0, 2.1}; book.asks[0] = {100001.0, 1.8};
    for (int i = 1; i < 5; ++i) {
        book.bids[i] = {99999.0 - i, 2.0 + i};
        book.asks[i] = {100001.0 + i, 1.5 + i};
    }
    constexpr std::size_t batch = 1000;
    const std::size_t batches = (n + batch - 1) / batch;
    std::vector<double> samples; samples.reserve(batches);
    volatile double checksum = 0.0;
    const auto total_start = std::chrono::steady_clock::now();
    std::size_t completed = 0;
    for (std::size_t b = 0; b < batches; ++b) {
        const std::size_t count = std::min(batch, n - completed);
        const auto start = std::chrono::steady_clock::now();
        double local = 0.0;
        for (std::size_t i = 0; i < count; ++i) {
            ++book.timestamp_ns;
            local += lob::compute_features(book).values[0];
        }
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - start).count();
        checksum = checksum + local;
        samples.push_back(static_cast<double>(elapsed) / static_cast<double>(count));
        completed += count;
    }
    const auto total_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now() - total_start).count();
    std::sort(samples.begin(), samples.end());
    auto percentile = [&](double p) { return samples[std::min(samples.size()-1,
        static_cast<std::size_t>(p * static_cast<double>(samples.size()-1)))]; };
    std::cout << "iterations=" << n << " total_ns=" << total_ns
              << " avg_ns_per_snapshot=" << static_cast<double>(total_ns) / n
              << " p50_batch_ns_per_snapshot=" << percentile(0.50)
              << " p95_batch_ns_per_snapshot=" << percentile(0.95)
              << " p99_batch_ns_per_snapshot=" << percentile(0.99)
              << " snapshots_per_sec=" << (1e9 * n / total_ns)
              << " checksum=" << checksum << '\n';
}
