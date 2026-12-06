#include <uvw/overte/OvertePlayerSessionRegistry.hpp>

#include <limits>

namespace uvw::overte {

OvertePlayerSessionRegistry::BindResult
OvertePlayerSessionRegistry::bind(PlayerId playerId, OverteSessionId sessionId) {
    if (playerId.isNull()) {
        return {SessionBindStatus::NullPlayerId, 0, std::nullopt};
    }
    if (sessionId.isNull()) {
        return {SessionBindStatus::NullSessionId, 0, std::nullopt};
    }

    const auto sessionOwner = _bySession.find(sessionId);
    if (sessionOwner != _bySession.end() && sessionOwner->second != playerId) {
        return {SessionBindStatus::SessionOwnedByAnotherPlayer, 0, std::nullopt};
    }

    const auto existing = _byPlayer.find(playerId);
    if (existing != _byPlayer.end() && existing->second.sessionId == sessionId) {
        return {SessionBindStatus::AlreadyBound, existing->second.generation, std::nullopt};
    }

    std::optional<OverteSessionId> replacedSession;
    if (existing != _byPlayer.end()) {
        replacedSession = existing->second.sessionId;
        _bySession.erase(existing->second.sessionId);
    }

    // Reserve zero as an invalid generation. Wrap is practically unreachable,
    // but keeping the sentinel invariant costs nothing.
    if (_nextGeneration == 0 || _nextGeneration == std::numeric_limits<std::uint64_t>::max()) {
        _nextGeneration = 1;
    }
    const auto generation = _nextGeneration++;

    const SessionBinding binding{playerId, sessionId, generation};
    _byPlayer.insert_or_assign(playerId, binding);
    _bySession.insert_or_assign(sessionId, playerId);

    return {
        replacedSession ? SessionBindStatus::Rebound : SessionBindStatus::Bound,
        generation,
        replacedSession
    };
}

bool OvertePlayerSessionRegistry::unbind(PlayerId playerId, std::uint64_t generation) noexcept {
    if (generation == 0) {
        return false;
    }

    const auto existing = _byPlayer.find(playerId);
    if (existing == _byPlayer.end() || existing->second.generation != generation) {
        return false;
    }

    _bySession.erase(existing->second.sessionId);
    _byPlayer.erase(existing);
    return true;
}

std::optional<SessionBinding>
OvertePlayerSessionRegistry::findByPlayer(PlayerId playerId) const {
    const auto existing = _byPlayer.find(playerId);
    if (existing == _byPlayer.end()) {
        return std::nullopt;
    }
    return existing->second;
}

std::optional<PlayerId>
OvertePlayerSessionRegistry::findPlayerBySession(OverteSessionId sessionId) const {
    const auto existing = _bySession.find(sessionId);
    if (existing == _bySession.end()) {
        return std::nullopt;
    }
    return existing->second;
}

void OvertePlayerSessionRegistry::clear() noexcept {
    _byPlayer.clear();
    _bySession.clear();
}

} // namespace uvw::overte
