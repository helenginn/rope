#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <vector>
#include <vagabond/utils/ResultType.h>
#include <vagabond/utils/glm_import.h>

class AtomContent;
class AtomGroup;

namespace rope::force_calc
{
	// Borrows the group's covalent topology and snapshots its positions.
	// Keep the group alive and unchanged while the snapshot is used.
	class ForceGeometry
	{
	public:
		static ForceGeometry read(const AtomGroup &group);
		static rope::utils::Result<ForceGeometry, std::string>
		withSymmetry(const AtomContent &group, float radius_angstroms);

		const AtomGroup &group() const
		{
			return *_group;
		}
		std::span<const glm::vec3> initialPositions() const
		{
			return _positions;
		}
		std::span<const std::size_t> proxyCandidates() const
		{
			return _proxy_candidates;
		}

	private:
		explicit ForceGeometry(const AtomGroup &group);

		const AtomGroup *_group;
		std::vector<glm::vec3> _positions;
		std::vector<std::size_t> _proxy_candidates;
	};
}
