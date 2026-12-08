# UVW Player ↔ Overte Avatar Session Binding

## Source-verified Overte ownership model

Pinned host source: `overte-org/overte` at
`3b8f0feff1ef95a14d8d18030dee7601826138ba`.

- `AvatarManager` derives from `AvatarHashMap` and owns the Interface-side local
  `MyAvatar` plus remote `OtherAvatar` instances.
- The local avatar is inserted into the hash under a null `QUuid` key.
  `AvatarManager::getAvatarBySessionID()` is the lookup path; a null/default UUID
  is documented to resolve to `MyAvatar`.
- Remote avatars are created through the inherited AvatarHashMap packet/lifecycle
  path and associated with a weak pointer to the supplying Mixer Node.
- `AvatarManager::updateMyAvatar()`, `updateOtherAvatars()` and `postUpdate()`
  own the update/simulation/render submission lifecycle.
- `MyAvatar::sendAvatarDataPacket()` is the local avatar network-send path.
  Remote avatar presence and pose arrive through AvatarMixer/AvatarData.
- Therefore UVW must not manually insert a second remote avatar, run another
  AvatarMixer, or treat an EntityTree entity as a substitute for an Avatar.

## UVW identity contract

UVW's stable `PlayerId` identifies the platform player/account. Overte's
session UUID identifies one live connection and is transient. They are not
interchangeable and must not share storage semantics.

`OvertePlayerSessionRegistry` is a thread-confined, Qt-free adapter primitive:

- one active Overte session per UVW PlayerId;
- one UVW PlayerId per non-null Overte session UUID;
- a reconnect/replacement produces a new generation and invalidates the old
  session mapping;
- a delayed disconnect only unbinds when its generation still matches;
- all-zero session UUID is rejected because Overte uses the null UUID as the
  local-avatar lookup sentinel.

The registry only binds identities. It does not create, update, or destroy
AvatarManager objects. AvatarManager + AvatarMixer remain authoritative for
client-side avatar presence and pose. UVW Region Authority remains authoritative
for gameplay position, inventory, health, permissions, and persistence.

## Intended host integration

1. On authenticated UVW login, bind the stable PlayerId to the current non-null
   Overte Node/Avatar session UUID.
2. Resolve the local player's presentation through the existing local
   `MyAvatar` (AvatarManager's null-key path); do not create a second local
   Avatar object.
3. Resolve remote player presentation by the session UUID through
   `AvatarManager::getAvatarBySessionID()`, after the normal AvatarMixer packet
   lifecycle has created/updated that remote avatar.
4. On disconnect, unbind using the generation captured at login. A stale
   disconnect must not remove a replacement session.
5. Convert authoritative UVW world position to Region-local coordinates at the
   physics/presentation boundary. Never promote AvatarData's float position to
   the authoritative 64-bit-cell UVW WorldPosition.

## Verification boundary

The registry has standalone unit tests and is included in the Qt-free Overte
world adapter target. This verifies identity-map semantics only. It does not
prove a live AvatarManager lookup, a real NodeList session handshake, AvatarMixer
replication, or a working player controller. Those remain Host integration
acceptance tests.
