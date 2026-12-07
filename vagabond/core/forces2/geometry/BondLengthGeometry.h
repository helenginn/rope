#pragma once

#include <string_view>
#include <vagabond/utils/ResultType.h>
#include <vagabond/utils/glm_import.h>

class BondLength;

namespace rope::force_calc
{
	struct BondLengthGeometry
	{
		double observed_angstroms;
		double ideal_angstroms;
		double standard_deviation_angstroms;
		glm::vec3 initial_axis;
	};

	rope::utils::Result<BondLengthGeometry, std::string_view>
	readBondLengthGeometry(const BondLength &bond,
	                       const glm::vec3 &initial_delta);
}
