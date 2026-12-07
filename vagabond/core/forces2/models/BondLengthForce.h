#pragma once

#include "../geometry/BondLengthGeometry.h"

namespace rope::force_calc
{
	rope::utils::Result<glm::vec3, std::string_view>
	legacyBondLengthForce(const BondLengthGeometry &geometry);
}
