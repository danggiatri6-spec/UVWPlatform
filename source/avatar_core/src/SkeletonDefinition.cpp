#include "uvw/avatar/SkeletonDefinition.hpp"

namespace uvw::avatar {

JointIndex SkeletonDefinition::addJoint(std::string name, JointIndex parentIndex, const Transform& localBindTransform) {
    const JointIndex newIndex = static_cast<JointIndex>(_joints.size());
    if (name.empty() || _nameToIndex.contains(name)) {
        _hasDuplicateNames = true;
    } else {
        _nameToIndex.emplace(name, newIndex);
    }

    _joints.push_back(JointDefinition{
        std::move(name),
        parentIndex,
        localBindTransform
    });
    return newIndex;
}

void SkeletonDefinition::clear() noexcept {
    _joints.clear();
    _nameToIndex.clear();
    _hasDuplicateNames = false;
}

JointIndex SkeletonDefinition::findJoint(std::string_view name) const noexcept {
    // Heterogeneous lookup avoids allocating a temporary std::string when possible;
    // unordered_map<std::string, ...> without transparent hasher constructs a key.
    auto it = _nameToIndex.find(std::string(name));
    if (it == _nameToIndex.end()) {
        return kInvalidJointIndex;
    }
    return it->second;
}

} // namespace uvw::avatar
