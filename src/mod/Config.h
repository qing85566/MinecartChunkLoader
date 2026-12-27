#pragma once

namespace minecart_chunk_loader {

struct Config {
    int   version             = 1;
    int   loadRadius          = 1;
    int   updateIntervalTicks = 1;
    int   idleTimeoutTicks    = 200;
    float speedThreshold      = 0.01f;
    int   maxActiveAreas      = 64;
};

} // namespace minecart_chunk_loader
