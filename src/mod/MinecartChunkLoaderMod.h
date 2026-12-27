#pragma once

#include "ll/api/event/ListenerBase.h"
#include "ll/api/mod/NativeMod.h"

#include "mod/Config.h"
#include "mod/MinecartChunkLoader.h"

namespace minecart_chunk_loader {

class MinecartChunkLoaderMod {

public:
    static MinecartChunkLoaderMod& getInstance();

    MinecartChunkLoaderMod() : mSelf(*ll::mod::NativeMod::current()) {}

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    /// @return True if the mod is loaded successfully.
    bool load();

    /// @return True if the mod is enabled successfully.
    bool enable();

    /// @return True if the mod is disabled successfully.
    bool disable();

private:
    ll::mod::NativeMod&    mSelf;
    Config                 mConfig;
    MinecartChunkLoader    mChunkLoader;
    ll::event::ListenerPtr mLevelTickListener;
};

} // namespace minecart_chunk_loader
