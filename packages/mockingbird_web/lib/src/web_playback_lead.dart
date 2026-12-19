/// How far ahead of the audio clock playback is scheduled. A page whose
/// timers run on time needs little, so the lead starts at 60 ms; each time
/// the timer comes too late to keep playback going it grows by half, up to
/// 250 ms, and after every 10 s without that it gives back 10 ms.
final class WebPlaybackLead {
  /// Starts at the initial lead.
  factory WebPlaybackLead() = WebPlaybackLead._;

  WebPlaybackLead._();

  /// The smallest lead, two timer ticks.
  static const double min = 0.04;

  /// The largest lead.
  static const double max = 0.25;

  static const _step = 0.01;
  static const _calmSeconds = 10.0;

  double _seconds = 0.06;
  double _calmSince = 0;

  /// The current lead.
  double get seconds => _seconds;

  /// Playback ran dry at [now] on the audio clock.
  void ranDry(double now) {
    _calmSince = now;
    final grown = _seconds * 1.5;
    _seconds = grown > max ? max : grown;
  }

  /// Playback was still ahead at [now].
  void onTime(double now) {
    if (now - _calmSince < _calmSeconds) return;
    _calmSince = now;
    final shrunk = _seconds - _step;
    _seconds = shrunk < min ? min : shrunk;
  }
}
