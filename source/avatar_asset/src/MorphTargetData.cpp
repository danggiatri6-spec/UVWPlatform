#include "uvw/asset/MorphTargetData.hpp"

#include <cmath>

namespace uvw::asset {

bool MorphTargetData::hasValidWeightRange() const noexcept {
    return std::isfinite(defaultWeight) &&
           std::isfinite(minWeight) &&
           std::isfinite(maxWeight) &&
           minWeight <= defaultWeight &&
           defaultWeight <= maxWeight;
}

} // namespace uvw::asset
