#include "StressStrain.h"

#include "geometry/ForceGeometry.h"
#include "geometry/ForceTopology.h"
#include "scope/ScopeSelection.h"
#include "terms/BondLengthForceTerm.h"

#include <utility>
#include <vagabond/core/AtomGroup.h>

namespace rope::force_calc
{
	rope::utils::Result<StressStrainResult, std::string>
	analyzeStressStrain(const ForceGeometry &geometry,
	                    const static_scope::ForceScope &solution_scope,
	                    StaticForceTerms terms)
	{
		terms.bond_length_forces = false;
		auto prediction = analyzeStaticForces(geometry, solution_scope, terms);
		if (prediction.is_err())
		{
			return rope::utils::Err{std::move(prediction).unwrap_err()};
		}

		const auto &group = geometry.group();
		auto topology_result = readForceTopology(group, false);
		if (topology_result.is_err())
		{
			return rope::utils::Err{topology_result.unwrap_err().toString()};
		}
		auto &topology = topology_result.unwrap();
		const auto positions = geometry.initialPositions();
		topology.atom_count = positions.size();
		const auto &reference_scope =
		    terms.bond_length_scope ? *terms.bond_length_scope : solution_scope;
		const auto interactions = static_scope::selectCovalentInteractions(
		    reference_scope, positions, topology);
		if (interactions.is_err())
		{
			return rope::utils::Err{std::string(interactions.unwrap_err())};
		}

		std::vector<glm::vec3> reference(positions.size(), glm::vec3(0.f));
		const auto added = addBondLengthForces(
		    group, topology, interactions.unwrap().bond_ids, reference);
		if (added.is_err())
		{
			return rope::utils::Err{added.unwrap_err()};
		}

		const auto &solution = prediction.unwrap();
		std::vector<glm::vec3> proxy(positions.size(), glm::vec3(0.f));
		for (const auto &[atom_id, force] : solution.proxyForces())
		{
			proxy[atom_id] = force;
		}

		std::vector<BondStressStrain> bonds;
		bonds.reserve(solution.equations.bond_ids.size());
		const auto &atoms = group.atomVector();
		for (const auto bond_id : solution.equations.bond_ids)
		{
			const auto [left, right] = topology.bonds[bond_id];
			if (atoms[left]->elementSymbol() == "H" ||
			    atoms[right]->elementSymbol() == "H")
			{
				continue;
			}

			// Match Rod::calculatedAsTension, including its unnormalized bond vector.
			const glm::vec3 axis = positions[right] - positions[left];
			bonds.push_back(
			    {bond_id, glm::dot(proxy[left] - proxy[right], axis),
				 glm::dot(reference[left] - reference[right], axis)});
		}
		return rope::utils::Ok{StressStrainResult{
		    std::move(prediction).unwrap(), std::move(bonds)}};
	}
}
