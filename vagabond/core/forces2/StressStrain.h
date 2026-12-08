#pragma once

#include "StaticForceAnalysis.h"

namespace rope::force_calc
{
	struct BondStressStrain
	{
		std::size_t bond_id;
		float stress;
		float strain;
	};

	struct StressStrainResult
	{
		StaticForceResult prediction;
		std::vector<BondStressStrain> bonds;
	};

	// BLD supplies the reference strain using the bond-length interaction scope.
	rope::utils::Result<StressStrainResult, std::string> analyzeStressStrain(
	    const ForceGeometry &geometry,
	    const static_scope::ForceScope &solution_scope = static_scope::All{},
	    StaticForceTerms terms = {});
}
