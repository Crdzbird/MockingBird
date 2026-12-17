// Config construction for the WebAssembly shim: defaults, the two model
// paths, which the config owns copies of, and create() with the status
// returned by pointer.
#ifdef __EMSCRIPTEN__

#include "mockingbird/mockingbird.h"

#include <emscripten/emscripten.h>

#include <cstdlib>
#include <cstring>

extern "C" {
EMSCRIPTEN_KEEPALIVE mockingbird_config_t* mockingbird_web_config_new(void) {
    auto* cfg = static_cast<mockingbird_config_t*>(std::calloc(1, sizeof(mockingbird_config_t)));
    if (cfg != nullptr) mockingbird_config_defaults(cfg);
    return cfg;
}

EMSCRIPTEN_KEEPALIVE void mockingbird_web_config_free(mockingbird_config_t* cfg) {
    if (cfg == nullptr) return;
    std::free(const_cast<char*>(cfg->neural_vad_model_path));
    std::free(const_cast<char*>(cfg->sound_class_model_path));
    std::free(cfg);
}

EMSCRIPTEN_KEEPALIVE int mockingbird_web_config_set_path(mockingbird_config_t* c, int which,
                                                         const char* path) {
    if (c == nullptr || path == nullptr) return -1;
    const char** slot = which == 0 ? &c->neural_vad_model_path
                      : which == 1 ? &c->sound_class_model_path
                                   : nullptr;
    if (slot == nullptr) return -1;
    std::free(const_cast<char*>(*slot));
    *slot = strdup(path);
    return *slot == nullptr ? -3 : 0;
}

EMSCRIPTEN_KEEPALIVE mockingbird_engine_t* mockingbird_web_create(const mockingbird_config_t* cfg, int* out_status) {
    mockingbird_engine_t* engine = nullptr;
    const mockingbird_status_t s = mockingbird_create(cfg, &engine);
    if (out_status != nullptr) *out_status = static_cast<int>(s);
    return s == MOCKINGBIRD_OK ? engine : nullptr;
}

}

#endif
