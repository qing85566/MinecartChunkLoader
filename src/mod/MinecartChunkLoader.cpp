#include "mod/MinecartChunkLoader.h"

#include <algorithm>
#include <string>
#include <vector>

#include "ll/api/utils/HashUtils.h"
#include "mc/network/Packet.h"
#include "mc/util/Bounds.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorCategory.h"
#include "mc/world/actor/ActorType.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/ticking/TickingAreasManager.h"

namespace minecart_chunk_loader {

template <typename T>
static auto& unwrapStorage(T& value) {
    if constexpr (requires { value.get(); }) {
        return value.get();
    } else {
        return value;
    }
}

static uint64_t getScopeKey() {
    static uint64_t const scopeKey = ll::hash_utils::doHash("MinecartChunkLoader");
    return scopeKey;
}

static bool isMinecartActor(Actor const& actor) {
    if (actor.hasCategory(ActorCategory::Minecart)) {
        return true;
    }
    auto const type = actor.getEntityTypeId();
    return type == ActorType::MinecartRideable || type == ActorType::MinecartHopper || type == ActorType::MinecartTNT
        || type == ActorType::MinecartChest || type == ActorType::MinecartFurnace
        || type == ActorType::MinecartCommandBlock;
}

static Bounds makeChunkBounds(ChunkPos const& center, int radius) {
    Bounds bounds{};
    auto&  minPos = unwrapStorage(bounds.mMin);
    auto&  maxPos = unwrapStorage(bounds.mMax);
    auto&  dimPos = unwrapStorage(bounds.mDim);

    minPos.x = center.x - radius;
    minPos.y = 0;
    minPos.z = center.z - radius;
    maxPos.x = center.x + radius;
    maxPos.y = 0;
    maxPos.z = center.z + radius;
    dimPos.x = maxPos.x - minPos.x + 1;
    dimPos.y = 1;
    dimPos.z = maxPos.z - minPos.z + 1;

    unwrapStorage(bounds.mArea)   = dimPos.x * dimPos.z;
    unwrapStorage(bounds.mVolume) = unwrapStorage(bounds.mArea) * dimPos.y;
    unwrapStorage(bounds.mSide)   = 16;
    return bounds;
}

static TickingAreasManager::ScopedContext addAreaForMinecart(
    TickingAreasManager& mgr,
    ActorUniqueID const& actorId,
    DimensionType        dimensionId,
    ChunkPos const&      chunkPos,
    int                  radius
) {
    auto uuid = mce::UUID::random();
    auto name = std::string("minecart_chunk_loader_") + std::to_string(actorId.rawID);
    return mgr.addTransientScopedArea(dimensionId, name, getScopeKey(), uuid, makeChunkBounds(chunkPos, radius));
}

static float horizontalDistSq(Vec3 const& a, Vec3 const& b) {
    float const dx = a.x - b.x;
    float const dz = a.z - b.z;
    return dx * dx + dz * dz;
}

static void syncMinecartToNearbyPlayers(
    Level&                                level,
    Actor&                                actor,
    DimensionType                         dimId,
    Vec3 const&                           pos,
    MinecartChunkLoader::TrackedMinecart& entry,
    float                                 syncDist,
    bool                                  forceResync
) {
    float const enterSq = syncDist * syncDist;
    float const leaveSq = (syncDist * 1.25f) * (syncDist * 1.25f);

    std::vector<Player*> targets;
    level.forEachPlayer([&](Player& player) {
        if (player.getDimensionId() != dimId) {
            entry.syncedPlayers.erase(player.getOrCreateUniqueID());
            return true;
        }
        auto const  playerId = player.getOrCreateUniqueID();
        float const distSq   = horizontalDistSq(player.getPosition(), pos);
        if (distSq <= enterSq) {
            bool const newlyEntered = entry.syncedPlayers.insert(playerId).second;
            if (newlyEntered || forceResync) {
                targets.push_back(&player);
            }
        } else if (distSq > leaveSq) {
            entry.syncedPlayers.erase(playerId);
        }
        return true;
    });

    if (targets.empty()) {
        return;
    }

    auto pkt = actor.tryCreateAddActorPacket();
    if (!pkt) {
        return;
    }

    for (Player* player : targets) {
        player->sendNetworkPacket(*pkt);
    }
}

void MinecartChunkLoader::update(Level& level, Config const& config) {
    ++mTickCounter;

    int const interval = std::max(1, config.updateIntervalTicks);
    if ((mTickCounter % static_cast<uint64_t>(interval)) != 0) {
        return;
    }

    int const      radius           = std::clamp(config.loadRadius, 0, 4);
    uint64_t const idleTimeoutTicks = static_cast<uint64_t>(std::max(0, config.idleTimeoutTicks));
    float const    threshold        = std::max(0.0f, config.speedThreshold);
    float const    thresholdSq      = threshold * threshold;
    size_t const   maxActive        = static_cast<size_t>(std::max(0, config.maxActiveAreas));
    float const    syncDist         = static_cast<float>(std::max(4, radius + 3) * 16);

    auto& mgr = level.getTickingAreasMgr();

    std::vector<mce::UUID>      uuidsToRemove;
    ll::DenseSet<ActorUniqueID> seenIds;

    auto actors = level.getRuntimeActorList();
    for (Actor* actor : actors) {
        if (!actor || !isMinecartActor(*actor)) {
            continue;
        }

        auto const actorId = actor->getOrCreateUniqueID();
        seenIds.insert(actorId);

        auto const& delta    = actor->getPosDelta();
        float const speedSq  = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
        bool const  isMoving = speedSq >= thresholdSq;

        auto const     dimId = actor->getDimensionId();
        auto const&    pos   = actor->getPosition();
        ChunkPos const chunkPos(pos);

        auto it = mTracked.find(actorId);
        if (it != mTracked.end()) {
            auto& entry        = it->second;
            entry.lastSeenTick = mTickCounter;
            entry.lastPos      = pos;
            entry.lastSpeedSq  = speedSq;
            if (isMoving) {
                entry.lastActiveTick = mTickCounter;
                entry.finalSyncSent  = false;
            }

            if (entry.dimensionId != dimId || entry.chunkPos != chunkPos) {
                auto const ctx = addAreaForMinecart(mgr, actorId, dimId, chunkPos, radius);
                uuidsToRemove.push_back(entry.areaUuid);
                entry.dimensionId    = dimId;
                entry.chunkPos       = chunkPos;
                entry.areaUuid       = unwrapStorage(ctx.mUuid);
                entry.lastActiveTick = mTickCounter;
                entry.lastSeenTick   = mTickCounter;
            }

            // 矿车从临时常加载区驶入玩家范围时补发 AddActorPacket，停稳 1 秒后再确认同步一次。
            bool forceFinalSync = false;
            if (!isMoving && !entry.finalSyncSent && (mTickCounter - entry.lastActiveTick) >= 20) {
                forceFinalSync      = true;
                entry.finalSyncSent = true;
            }
            syncMinecartToNearbyPlayers(level, *actor, dimId, pos, entry, syncDist, forceFinalSync);
            continue;
        }

        if (!isMoving || mTracked.size() >= maxActive) {
            continue;
        }

        auto const ctx  = addAreaForMinecart(mgr, actorId, dimId, chunkPos, radius);
        auto const uuid = unwrapStorage(ctx.mUuid);

        TrackedMinecart entry{
            .dimensionId    = dimId,
            .chunkPos       = chunkPos,
            .lastPos        = pos,
            .lastSpeedSq    = speedSq,
            .areaUuid       = uuid,
            .lastActiveTick = mTickCounter,
            .lastSeenTick   = mTickCounter,
            .finalSyncSent  = false,
            .syncedPlayers  = {},
        };

        // 记录发车时已在附近的玩家，避免重复下发实体包。
        float const enterSq = syncDist * syncDist;
        level.forEachPlayer([&](Player& player) {
            if (player.getDimensionId() == dimId && horizontalDistSq(player.getPosition(), pos) <= enterSq) {
                entry.syncedPlayers.insert(player.getOrCreateUniqueID());
            }
            return true;
        });

        mTracked.emplace(actorId, std::move(entry));
    }

    for (auto it = mTracked.begin(); it != mTracked.end();) {
        bool const missing        = !seenIds.contains(it->first);
        bool const missingExpired = missing && (mTickCounter - it->second.lastSeenTick) > idleTimeoutTicks;
        bool const idleExpired    = !missing && (mTickCounter - it->second.lastActiveTick) > idleTimeoutTicks;
        if (missingExpired || idleExpired) {
            uuidsToRemove.push_back(it->second.areaUuid);
            it = mTracked.erase(it);
        } else {
            ++it;
        }
    }

    if (!uuidsToRemove.empty()) {
        mgr.removeScopedAreas(uuidsToRemove);
    }
}

void MinecartChunkLoader::clearAll(Level& level) {
    if (mTracked.empty()) {
        return;
    }

    std::vector<mce::UUID> uuidsToRemove;
    uuidsToRemove.reserve(mTracked.size());
    for (auto const& [actorId, entry] : mTracked) {
        uuidsToRemove.push_back(entry.areaUuid);
    }
    mTracked.clear();

    level.getTickingAreasMgr().removeScopedAreas(uuidsToRemove);
}

void MinecartChunkLoader::reset() {
    mTracked.clear();
    mTickCounter = 0;
}

} // namespace minecart_chunk_loader
