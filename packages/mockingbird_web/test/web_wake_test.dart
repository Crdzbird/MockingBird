import 'package:flutter_test/flutter_test.dart';
import 'package:mockingbird_web/src/web_wake.dart';

void main() {
  test('pushes in one turn wake the listener once, after the turn', () async {
    var woken = 0;
    final wake = WebWake()
      ..listener = (() => woken++)
      ..signal()
      ..signal();
    expect(woken, 0);
    await Future<void>.delayed(Duration.zero);
    expect(woken, 1);
    wake.signal();
    await Future<void>.delayed(Duration.zero);
    expect(woken, 2);
  });

  test('a listener removed before the wake is not called', () async {
    var woken = 0;
    final wake = WebWake()
      ..listener = (() => woken++)
      ..signal()
      ..listener = null;
    await Future<void>.delayed(Duration.zero);
    expect(woken, 0);
    wake.signal();
    await Future<void>.delayed(Duration.zero);
    expect(woken, 0);
  });
}
