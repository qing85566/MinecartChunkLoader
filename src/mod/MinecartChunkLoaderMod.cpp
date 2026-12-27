#include "mod/MinecartChunkLoaderMod.h"

#include "ll/api/Config.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/world/ServerLevelTickEvent.h"
#include "ll/api/mod/RegisterHelper.h"
#include "ll/api/service/Bedrock.h"

namespace minecart_chunk_loader {

MinecartChunkLoaderMod& MinecartChunkLoaderMod::getInstance() {
    static MinecartChunkLoaderMod instance;
    return instance;
}

bool MinecartChunkLoaderMod::load() {
    auto configPath = getSelf().getConfigDir() / "config.json";
    if (!ll::config::loadConfig(mConfig, configPath)) {
        if (!ll::config::saveConfig(mConfig, configPath)) {
            getSelf().getLogger().warn("Failed to save updated config to {}", configPath.string());
        }
    }
    getSelf().getLogger().info(
        "Loaded config: loadRadius={}, updateIntervalTicks={}, idleTimeoutTicks={}, speedThreshold={}, maxActiveAreas={}",
        mConfig.loadRadius,
        mConfig.updateIntervalTicks,
        mConfig.idleTimeoutTicks,
        mConfig.speedThreshold,
        mConfig.maxActiveAreas
    );
    return true;
}

bool MinecartChunkLoaderMod::enable() {
    mChunkLoader.reset();

    mLevelTickListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::world::ServerLevelTickEvent>(
        [this](ll::event::world::ServerLevelTickEvent& event) { mChunkLoader.update(event.level(), mConfig); }
    );

    getSelf().getLogger().info("MinecartChunkLoader enabled.");
    return true;
}

bool MinecartChunkLoaderMod::disable() {
    if (mLevelTickListener) {
        ll::event::EventBus::getInstance().removeListener(mLevelTickListener);
        mLevelTickListener.reset();
    }

    if (auto level = ll::service::getLevel()) {
        mChunkLoader.clearAll(*level);
    } else {
        mChunkLoader.reset();
    }

    getSelf().getLogger().info("MinecartChunkLoader disabled.");
    return true;
}

} // namespace minecart_chunk_loader

LL_REGISTER_MOD(minecart_chunk_loader::MinecartChunkLoaderMod, minecart_chunk_loader::MinecartChunkLoaderMod::getInstance());
