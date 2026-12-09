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
    // Transparent hashing/equality lets C++20 unordered_map::find consume string_view
    // directly, without allocating a temporary std::string inside this noexcept API.
    const auto it = _nameToIndex.find(name);
    if (it == _nameToIndex.end()) {
        return kInvalidJointIndex;
    }
    return it->second;
}

} // namespace uvw::avatar
