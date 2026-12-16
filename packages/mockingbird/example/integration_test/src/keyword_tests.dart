import 'package:flutter_test/flutter_test.dart';
import 'package:mockingbird/mockingbird.dart';

import 'host_audio.dart';

/// Keyword spotting loads the bundled front end and a keyword model.
void keywordTests() {
  test('keyword spotting loads its models and runs', () async {
    final engine = MockingbirdEngine.create(hostConfig())
      ..setKeywordFrontend(
        melspectrogram: await MockingbirdModels.keywordMelspectrogramPath(),
        embedding: await MockingbirdModels.keywordEmbeddingPath(),
      );
    addTearDown(engine.dispose);
    final model = await MockingbirdModels.fromAsset('assets/keyword_test.ort');
    expect(engine.addKeyword(model, threshold: 0.9), 0);
    final errors = <MockingbirdBackendErrorEvent>[];
    addTearDown(
      engine.events.listen((e) {
        if (e case final MockingbirdBackendErrorEvent error) errors.add(error);
      }).cancel,
    );
    engine.start();
    await push(engine, 150, amplitude: 9000);
    final stats = await statsWhen(engine, (s) => s.packetsEmitted == 150);
    expect(stats.framesCaptured, 150 * 320);
    expect(errors, isEmpty);
  });
}
