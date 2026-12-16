package mockingbird

// CapturePerformance chooses how the platform runs live capture
// (mockingbird_config_t.capture_performance). Host PCM ignores it. It is
// not live-tunable: UpdateConfig refuses a change.
type CapturePerformance int32

const (
	// CaptureDefault is the platform's normal capture path. On Android it is
	// Oboe's PerformanceMode::None, which keeps real time while a camera
	// pipeline shares the audio DSP.
	CaptureDefault CapturePerformance = 0
	// CaptureLowLatency asks for the fast path (Oboe LowLatency, AAudio MMAP,
	// 5 ms Core Audio buffers), which on Android can stall and drop audio when
	// another heavy client shares it.
	CaptureLowLatency CapturePerformance = 1
	// CapturePowerSaving asks for large buffers (Oboe PowerSaving, 60 ms Core
	// Audio buffers, miniaudio's conservative profile).
	CapturePowerSaving CapturePerformance = 2
)
