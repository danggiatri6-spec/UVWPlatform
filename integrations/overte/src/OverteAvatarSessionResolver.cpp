#include <uvw/overte/OverteAvatarSessionResolver.hpp>

#include "avatar/AvatarManager.h"

#include <QByteArray>
#include <QThread>
#include <QUuid>

namespace uvw::overte {
namespace {

bool isOnManagerThread(const AvatarManager& manager) {
    return QThread::currentThread() == manager.thread();
}

QUuid toQUuid(OverteSessionId sessionId) {
    const auto* data = reinterpret_cast<const char*>(sessionId.bytes.data());
    return QUuid::fromRfc4122(QByteArray(data, static_cast<int>(sessionId.bytes.size())));
}

} // namespace

std::shared_ptr<AvatarData> OverteAvatarSessionResolver::resolvePlayer(
    AvatarManager& manager,
    const OvertePlayerSessionRegistry& registry,
    PlayerId playerId) {
    if (!isOnManagerThread(manager)) {
        return {};
    }
    const auto binding = registry.findByPlayer(playerId);
    if (!binding) {
        return {};
    }
    return resolveSession(manager, binding->sessionId);
}

std::shared_ptr<AvatarData> OverteAvatarSessionResolver::resolveSession(
    AvatarManager& manager,
    OverteSessionId sessionId) {
    if (!isOnManagerThread(manager) || sessionId.isNull()) {
        return {};
    }
    // AvatarManager delegates remote lookups to its AvatarHashMap and returns
    // its existing MyAvatar for the self session; this adapter adds no objects.
    return manager.getAvatarBySessionID(toQUuid(sessionId));
}

std::shared_ptr<AvatarData> OverteAvatarSessionResolver::localAvatar(
    AvatarManager& manager) {
    if (!isOnManagerThread(manager)) {
        return {};
    }
    return manager.getMyAvatar();
}

} // namespace uvw::overte
