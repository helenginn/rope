#include "BondLengthForce.h"

#include <cmath>
#include <limits>

namespace rope::force_calc
{
	rope::utils::Result<glm::vec3, std::string_view>
	legacyBondLengthForce(const BondLengthGeometry &geometry)
	{
		const double z_score =
		    (geometry.observed_angstroms - geometry.ideal_angstroms) /
		    geometry.standard_deviation_angstroms;
		if (!std::isfinite(z_score) ||
		    std::abs(z_score) > std::numeric_limits<float>::max())
		{
			return rope::utils::Err{"bond-length Z-score exceeds float range"};
		}

		return rope::utils::Ok{static_cast<float>(z_score) *
		                       geometry.initial_axis};
	}
}
