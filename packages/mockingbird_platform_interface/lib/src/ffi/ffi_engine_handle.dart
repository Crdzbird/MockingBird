import 'dart:ffi' as ffi;
import 'dart:isolate';

import 'package:ffi/ffi.dart';
import 'package:mockingbird_platform_interface/src/bindings.dart';
import 'package:mockingbird_platform_interface/src/ffi/ffi_lifecycle.dart';
import 'package:mockingbird_platform_interface/src/ffi/ffi_pcm_scratch.dart';
import 'package:mockingbird_platform_interface/src/mockingbird_engine_handle.dart';

/// A native engine pointer plus the scratch records polling reuses.
final class FfiEngineHandle extends MockingbirdEngineHandle {
  /// Wraps [pointer] and allocates the scratch records once.
  factory FfiEngineHandle(ffi.Pointer<mockingbird_engine_t> pointer) =
      FfiEngineHandle._;

  FfiEngineHandle._(this.pointer)
    : event = calloc(),
      packet = calloc(),
      stats = calloc();

  /// The engine.
  final ffi.Pointer<mockingbird_engine_t> pointer;

  /// Scratch event record.
  final ffi.Pointer<mockingbird_event_t> event;

  /// Scratch packet record.
  final ffi.Pointer<mockingbird_packet_t> packet;

  /// Scratch stats record.
  final ffi.Pointer<mockingbird_stats_t> stats;

  /// Sample buffer for the PCM push and tap.
  final FfiPcmScratch pcm = FfiPcmScratch();

  /// Reports start and stop calls queued on the engine's own thread.
  final FfiLifecycle lifecycle = FfiLifecycle();

  /// The port the engine's wake is posted to, if registered.
  RawReceivePort? wake;

  /// Frees the scratch records; the engine itself is destroyed separately.
  void free() {
    pcm.free();
    calloc
      ..free(event)
      ..free(packet)
      ..free(stats);
  }
}
