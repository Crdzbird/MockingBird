import 'dart:ffi';
import 'dart:typed_data';

import 'package:mockingbird_platform_interface/src/bindings.dart';
import 'package:mockingbird_platform_interface/src/ffi/ffi_engine_handle.dart';
import 'package:mockingbird_platform_interface/src/mockingbird_results.dart';
import 'package:mockingbird_platform_interface/src/mockingbird_status_code.dart';

/// The PCM push and tap paths over the FFI bindings.
final class FfiPcm {
  /// Wraps [_bindings].
  const factory FfiPcm(MockingbirdBindings bindings) = FfiPcm._;

  const FfiPcm._(this._bindings);

  final MockingbirdBindings _bindings;

  /// Pushes samples through the handle's native buffer.
  int push(FfiEngineHandle h, Int16List samples, int captureTsUs) {
    final count = samples.length;
    final buf = h.pcm.reserve(count == 0 ? 1 : count);
    buf.asTypedList(count).setAll(0, samples);
    return _bindings
        .mockingbird_push_pcm(h.pointer, buf, count, captureTsUs)
        .value;
  }

  /// Reads the PCM tap into a Dart-owned list.
  MockingbirdPcmResult read(FfiEngineHandle h, int maxSamples) {
    final buf = h.pcm.reserve(maxSamples);
    final written = h.pcm.written;
    final s = _bindings
        .mockingbird_read_pcm(h.pointer, buf, maxSamples, written)
        .value;
    if (s != MockingbirdStatusCode.ok) return (status: s, samples: _none);
    final samples = buf.asTypedList(written.value);
    return (status: s, samples: Int16List.fromList(samples));
  }

  static final Int16List _none = Int16List(0);
}
