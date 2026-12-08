#pragma once

#include "ForceScope.h"
#include "ScopeRegions.h"

#include <cstddef>
#include <span>
#include <string_view>
#include <vector>
#include <vagabond/utils/ResultType.h>
#include <vagabond/utils/glm_import.h>

namespace rope::force_calc
{
	struct ForceTopology;
}

namespace rope::force_calc::static_scope
{
	struct SolutionSelection
	{
		std::vector<std::size_t> bond_ids;
		std::vector<std::size_t> proxy_atoms;
	};

	struct CovalentInteractions
	{
		std::vector<std::size_t> bond_ids;
		std::vector<std::size_t> angle_ids;
	};

	struct ScopeSelection
	{
		std::vector<Region> atom_regions; // Indexed by original atom ID
		SolutionSelection solution;
		CovalentInteractions interactions;
	};

	// Bonds and angles whose atoms are all in the core or shell.
	rope::utils::Result<CovalentInteractions, std::string_view>
	selectCovalentInteractions(const ForceScope &interaction_scope,
	                           std::span<const glm::vec3> positions_angstroms,
	                           const ForceTopology &topology);

	// Use the topology from readForceTopology and unique proxy candidate IDs.
	rope::utils::Result<ScopeSelection, std::string_view>
	selectSystemForScope(const ForceScope &solution_scope,
	                     std::span<const glm::vec3> positions_angstroms,
	                     const ForceTopology &topology,
	                     std::span<const std::size_t> proxy_candidates);
}
