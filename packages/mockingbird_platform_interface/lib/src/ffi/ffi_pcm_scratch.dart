import 'dart:ffi' as ffi;

import 'package:ffi/ffi.dart';

/// A native sample buffer that grows to the largest request and is reused, so
/// pushing and reading PCM allocates nothing once warm.
final class FfiPcmScratch {
  /// Starts without a buffer.
  factory FfiPcmScratch() = FfiPcmScratch._;

  FfiPcmScratch._();

  ffi.Pointer<ffi.Int16> _samples = ffi.nullptr;
  int _capacity = 0;

  /// Receives the count a native read writes.
  final ffi.Pointer<ffi.Uint32> written = malloc();

  /// The buffer, with room for at least [count] samples.
  ffi.Pointer<ffi.Int16> reserve(int count) {
    if (count <= _capacity) return _samples;
    final grown = malloc<ffi.Int16>(count);
    if (_samples != ffi.nullptr) malloc.free(_samples);
    _capacity = count;
    return _samples = grown;
  }

  /// Frees the buffer; the scratch must not be used afterwards.
  void free() {
    if (_samples != ffi.nullptr) malloc.free(_samples);
    malloc.free(written);
  }
}
