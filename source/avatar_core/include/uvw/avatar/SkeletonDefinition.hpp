#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "JointDefinition.hpp"

namespace uvw::avatar {

/// Hashes std::string and std::string_view identically for heterogeneous lookup.
struct TransparentStringHash {
    using is_transparent = void;

    [[nodiscard]] std::size_t operator()(std::string_view value) const noexcept {
        return std::hash<std::string_view>{}(value);
    }

    [[nodiscard]] std::size_t operator()(const std::string& value) const noexcept {
        return (*this)(std::string_view{value});
    }
};

/// Ordered skeleton topology where parent joints must precede child joints.
class SkeletonDefinition {
public:
    JointIndex addJoint(std::string name, JointIndex parentIndex, const Transform& localBindTransform);
    void clear() noexcept;

    [[nodiscard]] std::size_t jointCount() const noexcept { return _joints.size(); }
    [[nodiscard]] bool isEmpty() const noexcept { return _joints.empty(); }

    [[nodiscard]] const std::vector<JointDefinition>& joints() const noexcept { return _joints; }
    [[nodiscard]] const JointDefinition& joint(JointIndex index) const { return _joints.at(static_cast<std::size_t>(index)); }

    [[nodiscard]] JointIndex findJoint(std::string_view name) const noexcept;
    [[nodiscard]] bool hasDuplicateNames() const noexcept { return _hasDuplicateNames; }

private:
    std::vector<JointDefinition> _joints;
    std::unordered_map<std::string, JointIndex, TransparentStringHash, std::equal_to<>> _nameToIndex;
    bool _hasDuplicateNames = false;
};

} // namespace uvw::avatar
