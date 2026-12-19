# Mockingbird demo

A complete app on the [mockingbird](https://pub.dev/packages/mockingbird) package.
Press Start, talk or play some music, and watch what it hears.

- Presets switch between detector recipes: Balanced, Voice only, Everything,
  Anomaly watch and Sound ID.
- The slider changes the sensitivity while the engine runs.
- It keeps the last ten seconds it captured and plays them back.

Run it with `flutter run`, or
[try it in your browser](https://crdzbird.github.io/MockingBird/). The code that
talks to the engine is in `lib/src/demo/engine_session.dart`.
