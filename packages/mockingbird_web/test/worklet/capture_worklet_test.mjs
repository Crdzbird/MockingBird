// The capture worklet against the whole signal resampled in one piece: every
// rate must give the same samples, with none added or lost between blocks.
// Run with `node --test packages/mockingbird_web/test/worklet`.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';

const source = readFileSync(
  new URL('../../assets/mockingbird_capture_worklet.js', import.meta.url),
  'utf8',
);
const BLOCK = 128;
const OUTPUT_RATE = 16000;

function loadProcessor(samples) {
  class FakeWorkletProcessor {
    port = { postMessage: (chunk) => samples.push(...chunk) };
  }
  let processor;
  new Function('AudioWorkletProcessor', 'registerProcessor', 'sampleRate', source)(
    FakeWorkletProcessor,
    (_, type) => (processor = type),
    48000,
  );
  return processor;
}

function reference(signal, ratio, count) {
  return Array.from({ length: count }, (_, n) => {
    const at = n * ratio;
    const k = Math.floor(at);
    const next = at === k ? signal[k] : signal[k + 1];
    const v = signal[k] + (next - signal[k]) * (at - k);
    return Math.round(v * 32768);
  });
}

for (const inputRate of [8000, 16000, 44100, 48000, 96000]) {
  test(`resamples ${inputRate} Hz without gaps or repeats`, () => {
    const signal = Float32Array.from({ length: BLOCK * 2000 }, (_, i) => Math.sin(i * 0.07) * 0.9);
    const got = [];
    const Processor = loadProcessor(got);
    const worklet = new Processor({
      processorOptions: { inputRate, outputRate: OUTPUT_RATE, chunk: 320 },
    });
    for (let i = 0; i < signal.length; i += BLOCK) {
      worklet.process([[signal.subarray(i, i + BLOCK)]]);
    }
    const ratio = inputRate / OUTPUT_RATE;
    assert.ok(signal.length / ratio - got.length <= 321 + 1 / ratio);
    const expected = reference(signal, ratio, got.length);
    const worst = got.reduce((m, v, i) => Math.max(m, Math.abs(v - expected[i])), 0);
    assert.ok(worst <= 1, `worst difference ${worst}`);
  });
}
