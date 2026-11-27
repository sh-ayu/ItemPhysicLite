#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <ll/api/memory/Hook.h>
#include <ll/api/mod/RegisterHelper.h>

#include <mc/client/gui/screens/ScreenContext.h>
#include <mc/client/renderer/BaseActorRenderContext.h>
#include <mc/client/renderer/actor/ActorRenderData.h>
#include <mc/client/renderer/actor/ItemRenderer.h>
#include <mc/client/renderer/block/BlockGraphics.h>
#include <mc/deps/renderer/Camera.h>
#include <mc/legacy/ActorRuntimeID.h>
#include <mc/world/actor/ActorType.h>
#include <mc/world/actor/item/ItemActor.h>
#include <mc/world/item/Item.h>
#include <mc/world/level/block/BlockShape.h>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

namespace {

constexpr ll::memory::SymbolView renderSymbol{
    "?render@ItemRenderer@@UEAAXAEAVBaseActorRenderContext@@AEAVActorRenderData@@@Z"
};

// Bedrock 26.60.5 calls GLM's out-of-line rotate helper just after adding the bob offset.
// Verify the call site and callee before hooking since the helper has no LeviLamina symbol.
std::uintptr_t findRotationHelper() {
    auto const* image  = reinterpret_cast<unsigned char const*>(GetModuleHandleW(nullptr));
    auto const* render = static_cast<unsigned char const*>(renderSymbol.resolve(true));
    if (!image || !render) return 0;

    constexpr unsigned char jump[] = {0xFF, 0x25, 0, 0, 0, 0};
    if (std::memcmp(render, jump, sizeof jump) == 0) {
        std::memcpy(&render, render + sizeof jump, sizeof render);
    }
    if (render != image + 0x6E70CD0) return 0;

    constexpr unsigned char callSite[] = {
        0x48, 0x8D, 0x4D, 0x60, 0x4C, 0x8D, 0x4D, 0xF0, 0x4C, 0x89, 0xEA, 0x0F,
        0x28, 0xD7, 0xE8, 0x32, 0x52, 0xDA, 0xF9, 0x90, 0xF3, 0x0F, 0x10, 0x45,
    };
    constexpr unsigned char helperPrologue[] = {0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x90, 0, 0, 0};
    auto const*             helper           = image + 0xC163F0;
    if (std::memcmp(render + 0x4DB, callSite, sizeof callSite) != 0 ||
        std::memcmp(helper, helperPrologue, sizeof helperPrologue) != 0) {
        return 0;
    }
    return reinterpret_cast<std::uintptr_t>(helper);
}

// Matches BlockTessellator::canRender(BlockShape) in Bedrock 26.60.5 so flat blocks
// like flowers, torches, doors, rails, and ladders are treated as thin 2D items.
bool is3DBlockShape(BlockShape shape) {
    switch (static_cast<int>(shape)) {
    case 0:
    case 10:
    case 11:
    case 13:
    case 21:
    case 22:
    case 26:
    case 31:
    case 32:
    case 43:
    case 44:
    case 48:
    case 67:
    case 68:
    case 75:
    case 76:
    case 77:
    case 78:
    case 79:
    case 81:
    case 83:
    case 84:
    case 85:
    case 86:
    case 87:
    case 89:
    case 93:
    case 94:
    case 99:
    case 101:
    case 110:
    case 111:
    case 114:
    case 115:
    case 117:
    case 118:
    case 119:
    case 120:
    case 124:
    case 125:
    case 127:
    case 128:
    case 130:
    case 131:
    case 132:
    case 138:
    case 142:
    case 143:
    case 144:
    case 147:
    case 151:
    case 152:
    case 153:
    case 157:
    case 158:
        return true;
    default:
        return false;
    }
}

// Cubic blocks can rest flat on any 90-degree face; non-cubic 3D blocks (stairs, slabs,
// fences, chests, skulls, etc.) settle upright onto their base so they do not float or clip.
bool isFullCubeShape(BlockShape shape) {
    switch (shape) {
    case BlockShape::Block:
    case BlockShape::Tree:
    case BlockShape::SlimeBlock:
    case BlockShape::FacingBlock:
    case BlockShape::CommandBlock:
    case BlockShape::Terracotta:
    case BlockShape::ShulkerBox:
    case BlockShape::ElementBlock:
        return true;
    default:
        return false;
    }
}

BlockShape resolveItemBlockShape(ItemStack const& stack) {
    if (auto const* block = stack.getBlockForRendering()) {
        if (auto const* graphics = BlockGraphics::getForBlock(*block)) {
            return graphics->mBlockShape;
        }
    }
    if (auto const* item = stack.mItem.get()) {
        return item->getBlockShape();
    }
    return BlockShape::Invisible;
}

struct DropState {
    float   rotX             = 0.0f;
    float   yaw              = 0.0f;
    float   randomYOffset    = 0.0f;
    float   lastTicks        = 0.0f;
    Vec3    lastFeetPos      = {0.0f, 0.0f, 0.0f};
    int64_t lastUpdateUs     = 0;
    int64_t lastTickChangeUs = 0;
    int64_t lastSeenUs       = 0;
    bool    initialized      = false;
    bool    yawFromVelocity  = false;
};

struct DropRender {
    MatrixStack& stack;
    glm::mat4    transform;
    bool         pending = true;
};

thread_local DropRender*                     currentDrop = nullptr;
std::mutex                                   stateMutex;
std::unordered_map<std::uint64_t, DropState> dropStates;
int64_t                                      lastCleanupUs  = 0;
std::atomic_bool                             enabled        = false;
std::uintptr_t                               rotationHelper = 0;

int64_t steadyNowUs() {
    using namespace std::chrono;
    return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}

void cleanupStaleStates(int64_t nowUs) {
    if (nowUs - lastCleanupUs < 2'000'000) return;
    lastCleanupUs = nowUs;
    for (auto it = dropStates.begin(); it != dropStates.end();) {
        if (nowUs - it->second.lastSeenUs > 5'000'000) {
            it = dropStates.erase(it);
        } else {
            ++it;
        }
    }
}

// The native helper returns a 64-byte matrix through an MS x64 return buffer.
LL_STATIC_HOOK_EX(
    DropRotationHook,
    ll::memory::HookPriority::Normal,
    ll::memory::SaveAll,
    rotationHelper,
    glm::mat4*,
    glm::mat4*       result,
    glm::mat4 const* matrix,
    float            angle,
    glm::vec3 const* axis
) {
    auto* drop = currentDrop;
    if (drop && drop->pending && matrix == &drop->stack.top()._m.get()) {
        drop->pending = false;
        *result       = drop->transform;
        return result;
    }
    return origin(result, matrix, angle, axis);
}

// Preserve the outer scope if the engine enters another actor render recursively.
struct DropRenderScope {
    DropRender* previous = currentDrop;
    explicit DropRenderScope(DropRender* drop) { currentDrop = drop; }
    ~DropRenderScope() { currentDrop = previous; }
};

DropState updateDropState(ItemActor const& actor, float frameAlpha, bool is3DBlock, bool fullCube) {
    auto const    id       = actor.getRuntimeID().rawID;
    int const     age      = std::max(0, actor.age());
    float const   ticks    = static_cast<float>(age) + frameAlpha;
    bool const    grounded = actor.isOnGround();
    Vec3 const    vel      = actor.getVelocity();
    Vec3 const    feetPos  = actor.getFeetPos();
    float const   horizSq  = vel.x * vel.x + vel.z * vel.z;
    int64_t const nowUs    = steadyNowUs();

    std::lock_guard lock{stateMutex};
    cleanupStaleStates(nowUs);

    auto& state      = dropStates[id];
    state.lastSeenUs = nowUs;

    if (!state.initialized || ticks < state.lastTicks - 2.0f) {
        auto const  hash      = static_cast<std::uint32_t>(id) * 2654435761u;
        float const randomYaw = static_cast<float>(hash >> 16) * (glm::two_pi<float>() / 65536.0f);
        state.randomYOffset   = static_cast<float>((hash >> 8) & 0xFFu) * (0.006f / 255.0f);
        if (horizSq > 0.0004f) {
            state.yaw             = std::atan2(vel.x, vel.z);
            state.yawFromVelocity = true;
        } else {
            state.yaw             = randomYaw;
            state.yawFromVelocity = false;
        }
        state.rotX             = 0.0f;
        state.lastTicks        = ticks;
        state.lastFeetPos      = feetPos;
        state.lastUpdateUs     = nowUs;
        state.lastTickChangeUs = nowUs;
        state.initialized      = true;
        return state;
    }

    int64_t const elapsedUs   = nowUs - state.lastUpdateUs;
    bool const    ticksMoved  = std::abs(ticks - state.lastTicks) > 1e-4f;
    if (ticksMoved) {
        state.lastTicks        = ticks;
        state.lastTickChangeUs = nowUs;
    }

    // Skip secondary render passes (e.g. shadow pass) within the same frame.
    if (!ticksMoved && elapsedUs < 2000) {
        return state;
    }
    state.lastUpdateUs = nowUs;

    // Pause rotation if game ticks have stopped advancing (pause menu / frozen world).
    if (!ticksMoved && (nowUs - state.lastTickChangeUs) > 150'000) {
        return state;
    }

    float const dt = std::clamp(static_cast<float>(elapsedUs) * 1e-6f, 0.0f, 0.05f);
    if (dt <= 0.0f) {
        return state;
    }

    Vec3 const moveDelta = {
        feetPos.x - state.lastFeetPos.x,
        feetPos.y - state.lastFeetPos.y,
        feetPos.z - state.lastFeetPos.z,
    };
    state.lastFeetPos = feetPos;

    if (!grounded) {
        if (!state.yawFromVelocity && age <= 8) {
            if (horizSq > 0.0004f) {
                state.yaw             = std::atan2(vel.x, vel.z);
                state.yawFromVelocity = true;
            } else {
                float const moveHorizSq = moveDelta.x * moveDelta.x + moveDelta.z * moveDelta.z;
                if (moveHorizSq > 0.000025f) {
                    state.yaw             = std::atan2(moveDelta.x, moveDelta.z);
                    state.yawFromVelocity = true;
                }
            }
        }

        // Moderate mid-air tumble rate (~5.5 rad/s, ~0.88 rev/s) with a subtle throw-speed boost
        // and liquid damping.
        float const velSpeed  = std::sqrt(horizSq + vel.y * vel.y);
        float const moveSpeed = std::sqrt(
            moveDelta.x * moveDelta.x + moveDelta.y * moveDelta.y + moveDelta.z * moveDelta.z
        ) / std::max(dt, 0.001f);
        float       factor = std::clamp(1.0f + std::max(velSpeed * 0.3f, moveSpeed * 0.015f), 1.0f, 1.15f);
        if (actor.isInWater()) {
            factor *= 0.3f;
        }
        state.rotX += 5.5f * factor * dt;
    } else {
        // Smoothly settle onto the nearest flat resting face without popping.
        float const snapUnit  = is3DBlock ? (fullCube ? glm::half_pi<float>() : glm::two_pi<float>()) : glm::pi<float>();
        float const targetRot = std::round(state.rotX / snapUnit) * snapUnit;
        float const diff      = targetRot - state.rotX;
        if (std::abs(diff) <= 0.002f) {
            state.rotX = std::remainder(targetRot, glm::two_pi<float>());
        } else {
            state.rotX += diff * (1.0f - std::exp(-22.0f * dt));
        }
    }

    return state;
}

glm::mat4 dropTransform(
    glm::mat4 const& parent, Vec3 const& position, ItemActor const& actor, float frameAlpha
) {
    BlockShape const shape     = resolveItemBlockShape(actor.item());
    bool const       is3DBlock = is3DBlockShape(shape);
    bool const       fullCube  = isFullCubeShape(shape);
    DropState const  state     = updateDropState(actor, frameAlpha, is3DBlock, fullCube);

    if (is3DBlock) {
        // Vanilla 3D block drops scale to 0.25 with their base at local y = 0 and center at y = +0.125.
        // Pivot around the block center so mid-air tumbling never orbits around the bottom face.
        constexpr float halfH        = 0.125f;
        float const     bottomExtent = halfH * (std::abs(std::cos(state.rotX)) + std::abs(std::sin(state.rotX)));
        float const     centerY      = bottomExtent + 0.004f + state.randomYOffset;

        auto pose = glm::translate(parent, {position.x, position.y + centerY, position.z});
        pose      = glm::rotate(pose, state.yaw, {0.0f, 1.0f, 0.0f});
        pose      = glm::rotate(pose, state.rotX, {1.0f, 0.0f, 0.0f});
        return glm::translate(pose, {0.0f, -halfH, 0.0f});
    }

    // Thin 2D items are centered on their mesh plane (scale 0.3 => half-extent ~0.15, half-thickness ~0.014).
    // Compute vertical clearance continuously from the current tilt so landing never snaps in height.
    constexpr float halfLen      = 0.15f;
    constexpr float halfThick    = 0.014f;
    float const     bottomExtent = halfLen * std::abs(std::sin(state.rotX)) + halfThick * std::abs(std::cos(state.rotX));
    float const     centerY      = bottomExtent + 0.012f + state.randomYOffset;
    float const     pitch        = glm::half_pi<float>() + state.rotX;

    auto pose = glm::translate(parent, {position.x, position.y + centerY, position.z});
    pose      = glm::rotate(pose, state.yaw, {0.0f, 1.0f, 0.0f});
    return glm::rotate(pose, pitch, {1.0f, 0.0f, 0.0f});
}

LL_TYPE_INSTANCE_HOOK(
    ItemRenderHook,
    ll::memory::HookPriority::Normal,
    ItemRenderer,
    renderSymbol,
    void,
    BaseActorRenderContext& context,
    ActorRenderData&        data
) {
    DropRenderScope scope{nullptr};
    auto*           actor  = data.mActor;
    auto&           screen = context.mScreenContext;
    if (!enabled.load(std::memory_order_relaxed) || !actor || data.mIsInUI || screen.isDrawingUI ||
        context.mIsRenderingOnMap || !actor->isType(ActorType::ItemEntity)) {
        return origin(context, data);
    }
    auto const& item  = static_cast<ItemActor const&>(*actor);
    auto&       stack = screen.camera.worldMatrixStack.get();
    if (item.isInItemFrame() || stack.stack->empty()) return origin(context, data);

    float const alpha = context.mFrameAlpha;
    DropRender  drop{
        stack,
        dropTransform(
            stack.top()._m.get(),
            data.position.get(),
            item,
            std::isfinite(alpha) ? std::clamp(alpha, 0.0f, 1.0f) : 0.0f
        ),
    };
    currentDrop = &drop;
    origin(context, data);
}

class ItemPhysicLiteMod {
public:
    bool load() {
        self           = ll::mod::NativeMod::current().get();
        rotationHelper = findRotationHelper();
        if (!rotationHelper) self->getLogger().warn("Unsupported Bedrock client renderer; expected 26.60.5.");
        return rotationHelper != 0;
    }

    bool enable() {
        if (DropRotationHook::hook() != 0) return false;
        if (ItemRenderHook::hook() != 0) {
            DropRotationHook::unhook();
            return false;
        }
        enabled.store(true, std::memory_order_relaxed);
        self->getLogger().info("Dropped item rendering enabled.");
        return true;
    }

    bool disable() {
        enabled.store(false, std::memory_order_relaxed);
        ItemRenderHook::unhook();
        DropRotationHook::unhook();
        std::lock_guard lock{stateMutex};
        dropStates.clear();
        return true;
    }

private:
    ll::mod::NativeMod* self = nullptr;
};

ItemPhysicLiteMod mod;

} // namespace

LL_REGISTER_MOD(ItemPhysicLiteMod, mod)
