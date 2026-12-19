// Collects the input into fixed chunks of int16 samples at the engine's rate,
// resampling linearly when the AudioContext could not open at that rate. The
// read position counts from the current block's first sample; -1 is the last
// sample of the block before, so no block is copied or kept.
class MockingbirdCaptureProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const o = options.processorOptions || {};
    this.ratio = (o.inputRate || sampleRate) / (o.outputRate || sampleRate);
    this.chunk = o.chunk || 320;
    this.out = new Int16Array(this.chunk);
    this.fill = 0;
    this.pos = 0;
    this.last = 0;
  }

  process(inputs) {
    const channel = inputs[0] && inputs[0][0];
    if (!channel) return true;
    const end = channel.length - 1;
    let i = this.pos;
    while (i < end) {
      const k = Math.floor(i);
      const from = k < 0 ? this.last : channel[k];
      this.push(from + (channel[k + 1] - from) * (i - k));
      i += this.ratio;
    }
    this.last = channel[end];
    this.pos = i - channel.length;
    return true;
  }

  push(sample) {
    this.out[this.fill++] = Math.max(-32768, Math.min(32767, Math.round(sample * 32768)));
    if (this.fill < this.chunk) return;
    this.port.postMessage(this.out, [this.out.buffer]);
    this.out = new Int16Array(this.chunk);
    this.fill = 0;
  }
}

registerProcessor('mockingbird-capture', MockingbirdCaptureProcessor);
