#include "BondLengthGeometry.h"

#include <cmath>
#include <vagabond/core/BondLength.h>

namespace rope::force_calc
{
	rope::utils::Result<BondLengthGeometry, std::string_view>
	readBondLengthGeometry(const BondLength &bond,
	                       const glm::vec3 &initial_delta)
	{
		const double stdev = bond.stdev();
		if (!std::isfinite(stdev) || stdev <= 0.0)
		{
			return rope::utils::Err{
			    "standard deviation must be finite and positive"};
		}

		const double observed = bond.measurement();
		const double ideal = bond.expectation();
		if (!std::isfinite(observed) || !std::isfinite(ideal))
		{
			return rope::utils::Err{
			    "observed and ideal lengths must be finite"};
		}

		const float length_squared = glm::dot(initial_delta, initial_delta);
		if (!std::isfinite(length_squared) || length_squared == 0.f)
		{
			return rope::utils::Err{
			    "initial positions do not define a bond axis"};
		}

		return rope::utils::Ok{BondLengthGeometry{
		    observed,
		    ideal,
		    stdev,
		    glm::normalize(initial_delta),
		}};
	}
}
