/// How the platform runs live capture. The web and host PCM ignore it. Fixed
/// for the engine's life: `updateConfig` refuses a change.
enum MockingbirdCapturePerformance {
  /// The platform's normal capture path (`..._PERFORMANCE_DEFAULT`). On
  /// Android it is Oboe's `PerformanceMode::None`, which keeps real time
  /// while a camera pipeline shares the audio DSP.
  normal(0),

  /// The fast path (Oboe `LowLatency`, AAudio MMAP, 5 ms Core Audio
  /// buffers): lower latency, but on Android it can stall and drop audio
  /// when another heavy client shares the device.
  lowLatency(1),

  /// Large buffers (Oboe `PowerSaving`, 60 ms Core Audio buffers,
  /// miniaudio's conservative profile).
  powerSaving(2);

  const MockingbirdCapturePerformance(this.nativeValue);

  /// The `mockingbird_capture_performance_t` value.
  final int nativeValue;
}
