import 'dart:io';

import 'package:harness/src/bench_result.dart';
import 'package:harness/src/cpu_clock.dart';
import 'package:harness/src/rss_sampler.dart';

typedef BenchBody = Future<Map<String, num>> Function();

class BenchRunner {
  BenchRunner(this.library);

  final String library;
  final CpuClock _cpu = CpuClock();

  Future<BenchResult> run(
    String scenario,
    double audioSeconds,
    BenchBody body,
  ) async {
    final rss = RssSampler()..start();
    final cpu0 = _cpu.nowSeconds();
    final wall = Stopwatch()..start();
    final counters = await body();
    wall.stop();
    final cpu1 = _cpu.nowSeconds();
    rss.stop();
    final result = BenchResult(
      library: library,
      scenario: scenario,
      audioSeconds: audioSeconds,
      cpuSeconds: cpu1 - cpu0,
      wallSeconds: wall.elapsedMilliseconds / 1000,
      rssBaseMb: rss.baseMb,
      rssPeakMb: rss.peakMb,
      counters: counters,
    );
    stdout.writeln('BENCH ${result.toJsonLine()}');
    return result;
  }

  Future<void> close() => stdout.flush();
}
