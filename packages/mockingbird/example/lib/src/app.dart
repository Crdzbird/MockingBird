import 'package:material_ui/material_ui.dart';
import 'package:mockingbird_example/src/demo/demo_page.dart';

/// The Mockingbird demo: start the microphone, pick a preset, watch detections.
final class MockingbirdDemoApp extends StatelessWidget {
  const factory MockingbirdDemoApp({Key? key}) = MockingbirdDemoApp._;

  const MockingbirdDemoApp._({super.key});

  @override
  Widget build(BuildContext context) => MaterialApp(
    title: 'Mockingbird Demo',
    theme: ThemeData(
      colorScheme: ColorScheme.fromSeed(
        seedColor: const Color(0xFF16262E),
        brightness: Brightness.dark,
        primary: const Color(0xFFF4A62A),
        onPrimary: const Color(0xFF16262E),
      ),
    ),
    home: const DemoPage(),
  );
}
