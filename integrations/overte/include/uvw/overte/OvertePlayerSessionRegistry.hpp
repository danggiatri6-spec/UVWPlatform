#pragma once

#include <array>
#include <cstddef>
#include <compare>
#include <cstdint>
#include <map>
#include <optional>

namespace uvw::overte {

// Stable UVW account/player identity. It is deliberately distinct from both
// WorldEntityId and Overte's connection-scoped session UUID.
struct PlayerId {
    std::uint64_t high{0};
    std::uint64_t low{0};

    [[nodiscard]] constexpr bool isNull() const noexcept {
        return high == 0 && low == 0;
    }
    auto operator<=>(const PlayerId&) const = default;
};

// RFC 4122 bytes of the Overte Node/Avatar session UUID. The all-zero value
// is reserved for AvatarManager's local-avatar lookup sentinel and must not
// be used as a connected remote session.
struct OverteSessionId {
    std::array<std::uint8_t, 16> bytes{};

    [[nodiscard]] constexpr bool isNull() const noexcept {
        for (const auto byte : bytes) {
            if (byte != 0) {
                return false;
            }
        }
        return true;
    }
    auto operator<=>(const OverteSessionId&) const = default;
};

enum class SessionBindStatus {
    Bound,
    Rebound,
    AlreadyBound,
    NullPlayerId,
    NullSessionId,
    SessionOwnedByAnotherPlayer
};

struct SessionBinding {
    PlayerId playerId{};
    OverteSessionId sessionId{};
    std::uint64_t generation{0};
};

// Thread-confined identity bridge. It does not create/remove Overte Avatar
// objects: AvatarManager + AvatarMixer remain the sole owner of avatar
// presence. Generation tokens make delayed disconnects harmless after a
// player's session has been replaced.
class OvertePlayerSessionRegistry final {
public:
    struct BindResult {
        SessionBindStatus status{SessionBindStatus::NullPlayerId};
        std::uint64_t generation{0};
        std::optional<OverteSessionId> replacedSession{};
    };

    [[nodiscard]] BindResult bind(PlayerId playerId, OverteSessionId sessionId);
    [[nodiscard]] bool unbind(PlayerId playerId, std::uint64_t generation) noexcept;

    [[nodiscard]] std::optional<SessionBinding> findByPlayer(PlayerId playerId) const;
    [[nodiscard]] std::optional<PlayerId> findPlayerBySession(OverteSessionId sessionId) const;

    [[nodiscard]] std::size_t size() const noexcept { return _byPlayer.size(); }
    void clear() noexcept;

private:
    std::map<PlayerId, SessionBinding> _byPlayer;
    std::map<OverteSessionId, PlayerId> _bySession;
    std::uint64_t _nextGeneration{1};
};

} // namespace uvw::overte
