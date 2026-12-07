#pragma once

#include <span>
#include <string>
#include <vagabond/utils/ResultType.h>
#include <vagabond/utils/glm_import.h>

class AtomGroup;

namespace rope::force_calc
{
	struct ForceTopology;

	// Use the topology read from group and one slot per atom.
	// On error, discard the partially accumulated forces.
	rope::utils::Result<void, std::string>
	addBondLengthForces(const AtomGroup &group, const ForceTopology &topology,
	                    std::span<const std::size_t> bond_ids,
	                    std::span<glm::vec3> forces);
}
