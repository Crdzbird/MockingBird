import 'package:flutter/foundation.dart' show kIsWeb;
import 'package:flutter_test/flutter_test.dart';
import 'package:mockingbird/mockingbird.dart';

const _cycles = 1000;

/// Quick pauses and resumes. Android can still report a stream as running
/// after it was stopped, and refuses to start it then.
void pauseResumeTests() {
  test('a player survives quick pauses and resumes', () async {
    final player = MockingbirdPlayer.create()..muted = true;
    await player.start();
    final failures = <String>[];
    for (var i = 0; i < _cycles; i++) {
      try {
        await player.pause();
        await player.resume();
      } on MockingbirdException catch (e) {
        failures.add('cycle $i: $e');
      }
      await Future<void>.delayed(Duration(milliseconds: i % 7));
    }
    await player.dispose();
    expect(failures, isEmpty);
  }, skip: kIsWeb);
}
