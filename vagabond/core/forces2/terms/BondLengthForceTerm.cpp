#include "BondLengthForceTerm.h"

#include "../geometry/BondLengthGeometry.h"
#include "../geometry/ForceTopology.h"
#include "../models/BondLengthForce.h"

#include <cstddef>
#include <utility>
#include <vagabond/core/Atom.h>
#include <vagabond/core/AtomGroup.h>
#include <vagabond/core/BondLength.h>

namespace rope::force_calc
{
	rope::utils::Result<void, std::string>
	addBondLengthForces(const AtomGroup &group, const ForceTopology &topology,
	                    std::span<const std::size_t> bond_ids,
	                    std::span<glm::vec3> forces)
	{
		const auto &atoms = group.atomVector();
		if (forces.size() != topology.atom_count ||
		    atoms.size() > topology.atom_count ||
		    topology.bonds.size() != group.bondLengthCount() ||
		    !std::in_range<int>(topology.bonds.size()))
		{
			return rope::utils::Err{
			    "bond-length inputs do not match the topology"};
		}

		for (const auto i : bond_ids)
		{
			if (i >= topology.bonds.size())
			{
				return rope::utils::Err{"invalid bond index"};
			}
			const auto [left, right] = topology.bonds[i];
			const Atom &left_atom = *atoms[left];
			const Atom &right_atom = *atoms[right];
			const auto &bond = *group.bondLength(static_cast<int>(i));
			// A zero standard deviation is the default for unparameterized bonds.
			if (left_atom.elementSymbol() == "H" ||
			    right_atom.elementSymbol() == "H" || bond.stdev() == 0.0)
			{
				continue;
			}

			const glm::vec3 initial_delta =
			    right_atom.initialPosition() - left_atom.initialPosition();
			const auto geometry = readBondLengthGeometry(bond, initial_delta);
			if (geometry.is_err())
			{
				return rope::utils::Err{"bond length " + std::to_string(i) +
				                        ": " +
				                        std::string(geometry.unwrap_err())};
			}

			const auto force = legacyBondLengthForce(geometry.unwrap());
			if (force.is_err())
			{
				return rope::utils::Err{"bond length " + std::to_string(i) +
				                        ": " + std::string(force.unwrap_err())};
			}

			forces[left] += force.unwrap();
			forces[right] -= force.unwrap();
		}

		return rope::utils::Ok{};
	}
}
