#pragma once

#include <uvw/overte/OvertePlayerSessionRegistry.hpp>

#include <AvatarManager.h>
#include <AvatarData.h>

#include <optional>

namespace uvw::overte {

enum class AvatarLookupStatus {
    ResolvedLocal,
    ResolvedRemote,
    PlayerNotBound,
    AvatarNotPresent,
    WrongThread
};

struct AvatarLookupResult {
    AvatarLookupStatus status{AvatarLookupStatus::PlayerNotBound};
    AvatarSharedPointer avatar{};
};

// Read-only bridge from UVW player identity to Overte's existing AvatarManager.
// Calls must be made on the AvatarManager/Interface thread. The returned shared
// pointer is for immediate use; callers must not retain it as a second avatar
// ownership registry.
class OvertePlayerAvatarResolver final {
public:
    OvertePlayerAvatarResolver(
        AvatarManager& avatarManager,
        const OvertePlayerSessionRegistry& sessions) noexcept
        : _avatarManager(avatarManager), _sessions(sessions) {}

    [[nodiscard]] AvatarLookupResult resolve(PlayerId playerId) const;

private:
    AvatarManager& _avatarManager;
    const OvertePlayerSessionRegistry& _sessions;
};

} // namespace uvw::overte
