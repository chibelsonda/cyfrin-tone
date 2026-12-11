# Performance

The baseline run used a Ryzen 9 9900X Linux x64 environment and a GCC 13.3 release build. The standalone command-line benchmark processed 12,000 synthetic stereo blocks of 64 samples at 48 kHz with the Singing Lead factory preset. Timing includes the shared engine and excludes native device scheduling.

```sh
build/core/cyfrin-render --bench singing-lead
```

The initial run recorded approximately 74 µs p50, 81 µs p95 and 96 µs p99. The maximum was 259 µs. Zero blocks exceeded the 1,333 µs buffer deadline in that run. Re-run under representative workloads and audio driver settings to establish capacity and underrun behavior.

Engine latency is 140 samples, or approximately 2.92 ms at 48 kHz. Hardware round-trip latency requires a physical loopback test. Host buffering, audio interface converters and driver settings contribute additional delay.
