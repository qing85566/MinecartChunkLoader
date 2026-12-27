#pragma once

#include <cstdint>

#include "ll/api/base/Containers.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/platform/UUID.h"
#include "mc/world/level/ChunkPos.h"
#include "mc/world/level/dimension/DimensionType.h"

#include "mod/Config.h"

class Level;

namespace minecart_chunk_loader {

class MinecartChunkLoader {
public:
    struct TrackedMinecart {
        DimensionType               dimensionId;
        ChunkPos                    chunkPos;
        Vec3                        lastPos;
        float                       lastSpeedSq;
        mce::UUID                   areaUuid;
        uint64_t                    lastActiveTick;
        uint64_t                    lastSeenTick;
        bool                        finalSyncSent;
        ll::DenseSet<ActorUniqueID> syncedPlayers;
    };

    void update(Level& level, Config const& config);

    void clearAll(Level& level);

    void reset();

    [[nodiscard]] size_t activeCount() const noexcept { return mTracked.size(); }

private:
    ll::DenseMap<ActorUniqueID, TrackedMinecart> mTracked;
    uint64_t                                     mTickCounter = 0;
};

} // namespace minecart_chunk_loader
