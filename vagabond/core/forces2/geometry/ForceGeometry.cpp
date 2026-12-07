#include "ForceGeometry.h"

#include <algorithm>
#include <cmath>
#include <gemmi/symmetry.hpp>
#include <memory>
#include <utility>
#include <vagabond/core/AtomContent.h>
#include <vagabond/core/SymMates.h>
#include <vagabond/core/matrix_functions.h>

namespace rope::force_calc
{
	namespace
	{
		struct DeleteSymmetryGroup
		{
			void operator()(AtomGroup *group) const
			{
				for (auto *atom : group->atomVector())
				{
					delete atom;
				}
				delete group;
			}
		};

		bool isFinite(const glm::vec3 &position)
		{
			return std::isfinite(position.x) && std::isfinite(position.y) &&
			       std::isfinite(position.z);
		}
	}

	ForceGeometry::ForceGeometry(const AtomGroup &group) : _group(&group)
	{
		const auto &atoms = group.atomVector();
		_positions.reserve(atoms.size());
		_proxy_candidates.reserve(atoms.size());
		for (std::size_t i = 0; i < atoms.size(); ++i)
		{
			const auto &atom = *atoms[i];
			_positions.push_back(atom.initialPosition());
			if (atom.bondLengthCount() > 0 && atom.symmetryCopyOf() == nullptr)
			{
				_proxy_candidates.push_back(i);
			}
		}
	}

	ForceGeometry ForceGeometry::read(const AtomGroup &group)
	{
		return ForceGeometry(group);
	}

	rope::utils::Result<ForceGeometry, std::string>
	ForceGeometry::withSymmetry(const AtomContent &group,
	                            float radius_angstroms)
	{
		if (!std::isfinite(radius_angstroms) || radius_angstroms < 0.f)
		{
			return rope::utils::Err{
			    "symmetry radius must be finite and nonnegative"};
		}

		auto geometry = read(group);
		if (group.spaceGroup().empty() || group.size() == 0 ||
		    radius_angstroms == 0.f)
		{
			return rope::utils::Ok{std::move(geometry)};
		}
		if (!gemmi::find_spacegroup_by_name(group.spaceGroup()))
		{
			return rope::utils::Err{"unknown space group"};
		}
		const auto &cell = group.unitCell();
		if (!std::all_of(cell.begin(), cell.end(), [](double value)
		                 { return std::isfinite(value) && value > 0.; }) ||
		    cell[3] >= 180. || cell[4] >= 180. || cell[5] >= 180.)
		{
			return rope::utils::Err{"invalid unit cell"};
		}
		const auto basis = mat3x3_from_unit_cell(cell[0], cell[1], cell[2],
		                                         cell[3], cell[4], cell[5]);
		const float volume = glm::determinant(basis);
		if (!std::isfinite(volume) || volume <= 0.f)
		{
			return rope::utils::Err{"invalid unit cell"};
		}

		// SymMates registers the copies on its source atoms. Use private copies
		// as the source, preserving the caller's atom group and restraints.
		std::vector<std::unique_ptr<Atom>> source;
		source.reserve(group.size());
		AtomGroup symmetry_input(group.size());
		for (auto *atom : group.atomVector())
		{
			if (atom->symmetryCopyOf() != nullptr)
			{
				return rope::utils::Err{
				    "symmetry expansion requires an unexpanded group"};
			}
			auto copy = std::make_unique<Atom>(*atom);
			copy->conformerPositions() = atom->conformerPositions();
			if (copy->conformerPositions().empty())
			{
				copy->conformerPositions()[""].pos.ave =
				    atom->initialPosition();
			}
			if (!isFinite(atom->initialPosition()) ||
			    !std::all_of(copy->conformerPositions().begin(),
			                 copy->conformerPositions().end(),
			                 [](const auto &entry)
			                 { return isFinite(entry.second.pos.ave); }))
			{
				return rope::utils::Err{"symmetry positions must be finite"};
			}
			symmetry_input.add(copy.get());
			source.push_back(std::move(copy));
		}

		const auto mates = SymMates::getSymmetryMates(
		    &symmetry_input, group.spaceGroup(), cell, radius_angstroms,
		    radius_angstroms, true);
		const std::unique_ptr<AtomGroup, DeleteSymmetryGroup> live(mates.live);
		const std::unique_ptr<AtomGroup, DeleteSymmetryGroup> dead(mates.dead);
		geometry._positions.reserve(geometry._positions.size() + live->size());
		for (const auto *atom : live->atomVector())
		{
			geometry._positions.push_back(atom->initialPosition());
		}
		return rope::utils::Ok{std::move(geometry)};
	}
}

#ifdef ROPE_INLINE_TESTS
#include "../StaticForceAnalysis.h"
#include <doctest/doctest.h>

TEST_CASE("prepared symmetry positions are separate from the source group")
{
	using namespace rope::force_calc;
	AtomContent group;
	group.setSpaceGroup("P -1");
	group.setUnitCell({20., 20., 20., 90., 90., 90.});
	auto atom = std::make_unique<Atom>("GLY", "N");
	atom->setInitialPosition({1.f, 1.f, 1.f});
	group.add(atom.release());

	const auto geometry = ForceGeometry::withSymmetry(group, 4.f);
	REQUIRE_MESSAGE(geometry.is_ok(), geometry.unwrap_err());
	const auto positions = geometry.unwrap().initialPositions();
	REQUIRE(positions.size() == 2);
	CHECK(positions[0] == glm::vec3(1.f));
	CHECK(glm::length(positions[1] - glm::vec3(-1.f)) < 1e-5f);
	CHECK(group.size() == 1);
	CHECK(group.atomVector()[0]->symmetryEquivalent({1, 0, 0, 0}) == nullptr);
	CHECK(geometry.unwrap().proxyCandidates().empty());

	const auto analysis = analyzeStaticForces(geometry.unwrap());
	REQUIRE_MESSAGE(analysis.is_ok(), analysis.unwrap_err());
	CHECK(analysis.unwrap().proxyForces().empty());
	CHECK(analysis.unwrap().equations.matrix.rows() == 0);
}
#endif // ROPE_INLINE_TESTS
