import 'dart:async';

/// Tells the host that a push may have queued events or packets. The engine
/// runs inside the push, so the wake follows it in a microtask, once for
/// any number of pushes in the same turn.
final class WebWake {
  /// Creates a wake nobody listens to yet.
  factory WebWake() = WebWake._;

  WebWake._();

  /// Called after a push, or null when the host polls.
  void Function()? listener;

  bool _pending = false;

  /// Schedules one call to [listener].
  void signal() {
    if (listener == null || _pending) return;
    _pending = true;
    scheduleMicrotask(_deliver);
  }

  void _deliver() {
    _pending = false;
    listener?.call();
  }
}
