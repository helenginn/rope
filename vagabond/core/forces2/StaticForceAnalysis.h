#pragma once

#include "scope/ForceScope.h"
#include "static_balance/BalanceEquations.h"
#include "static_balance/ProxyForceSolver.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>
#include <vagabond/utils/ResultType.h>
#include <vagabond/utils/glm_import.h>

class AtomGroup;

namespace rope::force_calc
{
	class ForceGeometry;

	struct ProxyForce
	{
		std::size_t atom_id;
		glm::vec3 force;
	};

	struct StaticForceResult
	{
		BalanceEquations equations;
		ProxyForceSolution solution;

		[[nodiscard]] Eigen::VectorXf estimates() const;
		[[nodiscard]] std::vector<ProxyForce> proxyForces() const;
		[[nodiscard]] std::vector<ProxyForce> coreProxyForces() const
		{
			return proxyForces();
		}
	};

	struct StaticForceTerms
	{
		bool bond_length_forces = true;
		bool bond_angle_torques = true;
		// An override selects interactions independently of the solution scope.
		std::optional<static_scope::ForceScope> bond_length_scope{};
		std::optional<static_scope::ForceScope> bond_angle_scope{};
	};

	// Uses Z-scores for the enabled terms. Symmetry copies can be supplied.
	rope::utils::Result<StaticForceResult, std::string> analyzeStaticForces(
	    const AtomGroup &group,
	    const static_scope::ForceScope &solution_scope = static_scope::All{},
	    StaticForceTerms terms = {});

	rope::utils::Result<StaticForceResult, std::string> analyzeStaticForces(
	    const ForceGeometry &geometry,
	    const static_scope::ForceScope &solution_scope = static_scope::All{},
	    StaticForceTerms terms = {});
}
