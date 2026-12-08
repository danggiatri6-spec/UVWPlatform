#pragma once

#include <uvw/overte/OvertePlayerSessionRegistry.hpp>

#include <memory>

class AvatarData;
class AvatarManager;

namespace uvw::overte {

// Read-only bridge to Overte's existing AvatarManager. Calls must be made on
// AvatarManager's QObject thread. This class never creates or removes avatars.
class OverteAvatarSessionResolver final {
public:
    [[nodiscard]] static std::shared_ptr<AvatarData> resolvePlayer(
        AvatarManager& manager,
        const OvertePlayerSessionRegistry& registry,
        PlayerId playerId);

    [[nodiscard]] static std::shared_ptr<AvatarData> resolveSession(
        AvatarManager& manager,
        OverteSessionId sessionId);

    [[nodiscard]] static std::shared_ptr<AvatarData> localAvatar(
        AvatarManager& manager);
};

} // namespace uvw::overte
