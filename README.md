# MinecartChunkLoader

基于 [LeviLamina](https://github.com/LiteLDev/LeviLamina) 的客户端 / 服务端双端模组，使移动中的矿车像玩家一样动态加载周围区块，避免长距离运输时卡在未加载区块边缘。

## 功能特性

- **临时常加载区**：使用 `TickingAreasManager::addTransientScopedArea` 为移动中的矿车维护临时作用域常加载区，不写入存档，禁用模组或重启后自动清理。
- **平滑跨区块迁移**：矿车跨区块时先创建新区域再移除旧区域，防止在区块边缘失活。
- **自动回收**：矿车停止或消失超过 `idleTimeoutTicks` 后自动释放临时加载区，并支持 `maxActiveAreas` 并发上限保护。
- **全矿车类型兼容**：同时匹配 `ActorCategory::Minecart` 及普通、漏斗、TNT、箱子、熔炉、命令方块矿车。
- **玩家视距实体同步**：矿车从临时常加载区驶入玩家水平范围时自动补发 `AddActorPacket`，并在停稳 1 秒后再确认同步一次，确保客户端无需重进世界即可实时看到矿车到达。
- **双端支持**：
  - **独立服务端（BDS）**：安装在服务端即可为所有在线玩家提供远程矿车运输。
  - **Windows 客户端（单人/本地房主世界）**：通过集成 `ServerLevel` 直接生效；连接远程服务器时由服务端权威负责区块加载。

## 配置文件

首次加载会在 `mods/MinecartChunkLoader/config/config.json` 生成默认配置：

```json
{
    "version": 1,
    "loadRadius": 1,
    "updateIntervalTicks": 1,
    "idleTimeoutTicks": 200,
    "speedThreshold": 0.01,
    "maxActiveAreas": 64
}
```

| 配置项 | 默认值 | 说明 |
| --- | --- | --- |
| `version` | `1` | 配置文件版本号 |
| `loadRadius` | `1` | 以矿车当前区块为中心的加载半径（范围 `0~4`，`1` 表示 `3×3` 区块） |
| `updateIntervalTicks` | `1` | 更新检测间隔（单位：tick） |
| `idleTimeoutTicks` | `200` | 矿车停止或短暂丢失后保留加载区的 tick 数（`200` tick = 10 秒） |
| `speedThreshold` | `0.01` | 判定矿车处于移动状态的速度阈值 |
| `maxActiveAreas` | `64` | 同时激活的矿车临时加载区上限 |

## 安装

- **服务端**：将 `server` 端构建产物 `MinecartChunkLoader/` 放入 BDS 的 `mods/` 目录。
- **客户端**：将 `client` 端构建产物 `MinecartChunkLoader/` 放入客户端的 `mods/` 目录。

## 构建

需要已安装 `xmake` 与 `clang-cl`（Windows x64）：

```powershell
# 构建服务端
xmake f -y -p windows -a x64 -m release --target_type=server
xmake

# 构建客户端
xmake f -y -p windows -a x64 -m release --target_type=client
xmake
```

> 提示：`@levibuildscript/modpacker` 默认输出到 `bin/MinecartChunkLoader/`，连续构建双端时请先将上一次产物另存归档。

## 许可

请查看 [LICENSE](LICENSE)。
