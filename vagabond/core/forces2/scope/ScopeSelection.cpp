#include "ScopeSelection.h"

#include "../geometry/ForceTopology.h"

#include <utility>
#include <variant>

namespace rope::force_calc::static_scope
{
	namespace
	{
		CovalentInteractions
		selectCovalentInteractions(std::span<const Region> regions,
		                           const ForceTopology &topology)
		{
			CovalentInteractions interactions;
			std::vector<bool> included(topology.bonds.size());
			for (std::size_t i = 0; i < topology.bonds.size(); ++i)
			{
				const auto [left, right] = topology.bonds[i];
				if (regions[left] != Region::Outside &&
				    regions[right] != Region::Outside)
				{
					interactions.bond_ids.push_back(i);
					included[i] = true;
				}
			}

			for (std::size_t i = 0; i < topology.angles.size(); ++i)
			{
				const auto [left, right] = topology.angles[i];
				if (included[left] && included[right])
				{
					interactions.angle_ids.push_back(i);
				}
			}
			return interactions;
		}
	}

	rope::utils::Result<CovalentInteractions, std::string_view>
	selectCovalentInteractions(const ForceScope &force_scope,
	                           std::span<const glm::vec3> positions_angstroms,
	                           const ForceTopology &topology)
	{
		if (positions_angstroms.size() != topology.atom_count)
		{
			return rope::utils::Err{"positions must match the topology"};
		}
		const auto regions =
		    classifyAtomPositions(force_scope, positions_angstroms);
		if (regions.is_err())
		{
			return rope::utils::Err{regions.unwrap_err()};
		}
		return rope::utils::Ok{
		    selectCovalentInteractions(regions.unwrap(), topology)};
	}

	rope::utils::Result<ScopeSelection, std::string_view>
	selectSystemForScope(const ForceScope &force_scope,
	                     std::span<const glm::vec3> positions_angstroms,
	                     const ForceTopology &topology,
	                     std::span<const std::size_t> proxy_candidates)
	{
		if (positions_angstroms.size() != topology.atom_count)
		{
			return rope::utils::Err{"positions must match the topology"};
		}

		auto regions = classifyAtomPositions(force_scope, positions_angstroms);
		if (regions.is_err())
		{
			return rope::utils::Err{regions.unwrap_err()};
		}

		const auto &atom_regions = regions.unwrap();
		MechanicalSelection mechanical;
		std::vector<bool> has_mechanical_bond(topology.atom_count);

		for (std::size_t i = 0; i < topology.bonds.size(); ++i)
		{
			const auto [left, right] = topology.bonds[i];
			if (atom_regions[left] == Region::Core &&
			    atom_regions[right] == Region::Core)
			{
				mechanical.bond_ids.push_back(i);
				has_mechanical_bond[left] = true;
				has_mechanical_bond[right] = true;
			}
		}

		const bool all = std::holds_alternative<All>(force_scope);
		for (const auto atom : proxy_candidates)
		{
			if (atom >= topology.atom_count)
			{
				return rope::utils::Err{"invalid proxy candidate"};
			}
			if (all || has_mechanical_bond[atom])
			{
				mechanical.proxy_atoms.push_back(atom);
			}
		}

		auto interactions = selectCovalentInteractions(atom_regions, topology);
		return rope::utils::Ok{ScopeSelection{std::move(regions).unwrap(),
		                                      std::move(mechanical),
		                                      std::move(interactions)}};
	}
}

#ifdef ROPE_INLINE_TESTS
#include <array>
#include <doctest/doctest.h>

TEST_CASE("selectSystemForScope keeps original IDs across the outer cutoff")
{
	using rope::force_calc::ForceTopology;
	using namespace rope::force_calc::static_scope;

	const ForceTopology topology{
	    5,
	    {{0, 1}, {2, 3}, {1, 2}},
	    {{2, 1}, {0, 2}},
	};
	const std::array positions{
	    glm::vec3(0.f),
	    glm::vec3(2.f, 0.f, 0.f),
	    glm::vec3(3.f, 0.f, 0.f),
	    glm::vec3(4.f, 0.f, 0.f),
	    glm::vec3(0.5f, 0.f, 0.f),
	};
	const std::array<std::size_t, 5> candidates{0, 1, 2, 3, 4};

	SUBCASE("All keeps every bond, angle, and supplied proxy candidate")
	{
		const auto result =
		    selectSystemForScope(All{}, positions, topology, candidates);
		REQUIRE(result.is_ok());
		const auto &selection = result.unwrap();
		CHECK(selection.mechanical.bond_ids ==
		      std::vector<std::size_t>{0, 1, 2});
		CHECK(selection.interactions.bond_ids == selection.mechanical.bond_ids);
		CHECK(selection.interactions.angle_ids ==
		      std::vector<std::size_t>{0, 1});
		CHECK(selection.mechanical.proxy_atoms ==
		      std::vector<std::size_t>{0, 1, 2, 3, 4});
	}

	SUBCASE("The inner radius changes the mechanics at a fixed outer radius")
	{
		const auto sphere = SphereWithShell::create(glm::vec3(0.f), 2.0, 3.0);
		REQUIRE(sphere.is_ok());
		const auto result = selectSystemForScope(sphere.unwrap(), positions,
		                                         topology, candidates);
		REQUIRE(result.is_ok());
		const auto &selection = result.unwrap();
		CHECK(selection.atom_regions[1] == Region::Core);
		CHECK(selection.atom_regions[2] == Region::Shell);
		CHECK(selection.mechanical.bond_ids == std::vector<std::size_t>{0});
		CHECK(selection.mechanical.proxy_atoms ==
		      std::vector<std::size_t>{0, 1});
		CHECK(selection.interactions.bond_ids ==
		      std::vector<std::size_t>{0, 2});
		CHECK(selection.interactions.angle_ids == std::vector<std::size_t>{1});

		const auto smaller_core =
		    SphereWithShell::create(glm::vec3(0.f), 1.0, 3.0);
		REQUIRE(smaller_core.is_ok());
		const auto smaller = selectSystemForScope(
		    smaller_core.unwrap(), positions, topology, candidates);
		REQUIRE(smaller.is_ok());
		CHECK(smaller.unwrap().atom_regions[1] == Region::Shell);
		CHECK(smaller.unwrap().mechanical.bond_ids.empty());
		CHECK(smaller.unwrap().mechanical.proxy_atoms.empty());
		CHECK(smaller.unwrap().interactions.bond_ids ==
		      selection.interactions.bond_ids);
		CHECK(smaller.unwrap().interactions.angle_ids ==
		      selection.interactions.angle_ids);
	}
}
#endif // ROPE_INLINE_TESTS
