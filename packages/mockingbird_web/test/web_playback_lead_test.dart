import 'package:flutter_test/flutter_test.dart';
import 'package:mockingbird_web/src/web_playback_lead.dart';

void main() {
  test('the lead grows when playback runs dry, up to its largest', () {
    final lead = WebPlaybackLead();
    final first = lead.seconds;
    lead.ranDry(1);
    expect(lead.seconds, closeTo(first * 1.5, 1e-9));
    for (var i = 0; i < 10; i++) {
      lead.ranDry(2.0 + i);
    }
    expect(lead.seconds, WebPlaybackLead.max);
  });

  test('the lead shrinks slowly while the timer keeps up', () {
    final lead = WebPlaybackLead();
    final first = lead.seconds;
    lead
      ..onTime(5)
      ..onTime(9);
    expect(lead.seconds, first);
    lead.onTime(10);
    expect(lead.seconds, lessThan(first));
    for (var t = 20; t < 400; t += 10) {
      lead.onTime(t.toDouble());
    }
    expect(lead.seconds, WebPlaybackLead.min);
  });
}
