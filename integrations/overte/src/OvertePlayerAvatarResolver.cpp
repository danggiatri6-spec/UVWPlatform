#include <uvw/overte/OvertePlayerAvatarResolver.hpp>

#include <QtCore/QByteArray>
#include <QtCore/QThread>
#include <QtCore/QUuid>

namespace uvw::overte {

AvatarLookupResult OvertePlayerAvatarResolver::resolve(PlayerId playerId) const {
    if (QThread::currentThread() != _avatarManager.thread()) {
        return {AvatarLookupStatus::WrongThread, {}};
    }

    const auto binding = _sessions.findByPlayer(playerId);
    if (!binding) {
        return {AvatarLookupStatus::PlayerNotBound, {}};
    }

    const auto& bytes = binding->sessionId.bytes;
    const QByteArray uuidBytes(
        reinterpret_cast<const char*>(bytes.data()),
        static_cast<int>(bytes.size()));
    const QUuid sessionUuid = QUuid::fromRfc4122(uuidBytes);

    // AvatarManager stores the local MyAvatar under its null UUID hash key;
    // getMyAvatar() is the explicit and stable local-avatar access path.
    const auto localAvatar = _avatarManager.getMyAvatar();
    if (localAvatar && localAvatar->getSessionUUID() == sessionUuid) {
        return {
            AvatarLookupStatus::ResolvedLocal,
            std::static_pointer_cast<AvatarData>(localAvatar)
        };
    }

    // Remote avatars are created/updated only by AvatarHashMap's normal
    // AvatarMixer packet lifecycle. This resolver never inserts an avatar.
    const auto remoteAvatar = _avatarManager.getAvatarBySessionID(sessionUuid);
    if (!remoteAvatar || remoteAvatar->getSessionUUID() != sessionUuid) {
        return {AvatarLookupStatus::AvatarNotPresent, {}};
    }

    return {AvatarLookupStatus::ResolvedRemote, remoteAvatar};
}

} // namespace uvw::overte
