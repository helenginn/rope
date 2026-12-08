#include "StaticForceAnalysis.h"

#include "geometry/ForceGeometry.h"
#include "geometry/ForceTopology.h"
#include "scope/ScopeSelection.h"
#include "terms/BondAngleTorqueTerm.h"
#include "terms/BondLengthForceTerm.h"

#include <cstddef>
#include <utility>
#include <vector>
#include <vagabond/core/Atom.h>
#include <vagabond/core/AtomGroup.h>

namespace rope::force_calc
{
	Eigen::VectorXf StaticForceResult::estimates() const
	{
		return equations.matrix * solution.components;
	}

	std::vector<ProxyForce> StaticForceResult::proxyForces() const
	{
		std::vector<ProxyForce> forces;
		forces.reserve(equations.proxy_atoms.size());
		for (std::size_t i = 0; i < equations.proxy_atoms.size(); ++i)
		{
			const auto first_component = static_cast<Eigen::Index>(i) * 3;
			forces.push_back({equations.proxy_atoms[i],
			                  {solution.components(first_component),
			                   solution.components(first_component + 1),
			                   solution.components(first_component + 2)}});
		}
		return forces;
	}

	rope::utils::Result<StaticForceResult, std::string>
	analyzeStaticForces(const AtomGroup &group,
	                    const static_scope::ForceScope &solution_scope,
	                    StaticForceTerms terms)
	{
		return analyzeStaticForces(ForceGeometry::read(group), solution_scope,
		                           std::move(terms));
	}

	rope::utils::Result<StaticForceResult, std::string>
	analyzeStaticForces(const ForceGeometry &geometry,
	                    const static_scope::ForceScope &solution_scope,
	                    StaticForceTerms terms)
	{
		const auto &group = geometry.group();

		if (!std::in_range<int>(group.bondLengthCount()) ||
		    (terms.bond_angle_torques &&
		     !std::in_range<int>(group.bondAngleCount())))
		{
			return rope::utils::Err{
			    "too many restraints for static force analysis"};
		}

		auto topology_result =
		    readForceTopology(group, terms.bond_angle_torques);
		if (topology_result.is_err())
		{
			return rope::utils::Err{topology_result.unwrap_err().toString()};
		}
		auto &topology = topology_result.unwrap();
		const auto positions = geometry.initialPositions();
		topology.atom_count = positions.size();
		const auto scoped = static_scope::selectSystemForScope(
		    solution_scope, positions, topology, geometry.proxyCandidates());
		if (scoped.is_err())
		{
			return rope::utils::Err{std::string(scoped.unwrap_err())};
		}
		const auto &selection = scoped.unwrap();

		auto evaluate =
		    [&](const std::optional<static_scope::ForceScope> &scope,
			    const auto &term) -> rope::utils::Result<void, std::string>
		{
			if (scope)
			{
				const auto interactions =
				    static_scope::selectCovalentInteractions(*scope, positions,
					                                         topology);
				if (interactions.is_err())
				{
					return rope::utils::Err{
					    std::string(interactions.unwrap_err())};
				}
				return term(interactions.unwrap());
			}
			return term(selection.interactions);
		};

		std::vector<glm::vec3> torques(topology.bonds.size(), glm::vec3(0.f));
		if (terms.bond_angle_torques)
		{
			const auto added =
			    evaluate(terms.bond_angle_scope,
				         [&](const auto &ids)
				         {
				             return addBondAngleTorques(group, topology,
							                            ids.angle_ids, torques);
			             });
			if (added.is_err())
			{
				return rope::utils::Err{added.unwrap_err()};
			}
		}

		std::vector<glm::vec3> forces(positions.size(), glm::vec3(0.f));
		if (terms.bond_length_forces)
		{
			const auto added =
			    evaluate(terms.bond_length_scope,
				         [&](const auto &ids)
				         {
				             return addBondLengthForces(group, topology,
							                            ids.bond_ids, forces);
			             });
			if (added.is_err())
			{
				return rope::utils::Err{added.unwrap_err()};
			}
		}

		const BalanceInput input{positions, forces, torques,
		                         selection.solution.proxy_atoms,
		                         selection.solution.bond_ids};
		auto equations = buildBalanceEquations(topology, input);
		if (equations.is_err())
		{
			return rope::utils::Err{std::string(equations.unwrap_err())};
		}

		auto solution = solveProxyForces(equations.unwrap());
		if (solution.is_err())
		{
			return rope::utils::Err{std::string(solution.unwrap_err())};
		}

		return rope::utils::Ok{StaticForceResult{
		    std::move(equations.unwrap()),
		    std::move(solution.unwrap()),
		}};
	}
}

#ifdef ROPE_INLINE_TESTS
#include <doctest/doctest.h>
#include <vagabond/core/BondAngle.h>
#include <vagabond/core/BondLength.h>

TEST_CASE("analyzeStaticForces solves the bond-angle balance")
{
	using rope::force_calc::analyzeStaticForces;
	namespace static_scope = rope::force_calc::static_scope;

	Atom left("GLY", "N"), centre("GLY", "CA"), right("GLY", "C");
	left.setInitialPosition({2.f, 0.f, 0.f});
	centre.setInitialPosition({0.f, 0.f, 0.f});
	right.setInitialPosition({0.f, 2.f, 0.f});

	AtomGroup group;
	group.add(&left);
	group.add(&centre);
	group.add(&right);
	BondLength left_bond(&group, &left, &centre, 2.0);
	BondLength right_bond(&group, &centre, &right, 2.0);
	BondAngle angle(&group, &left, &centre, &right, 100.0, 2.0);

	SUBCASE("balances opposite torques on the two bonds")
	{
		const auto result = analyzeStaticForces(group);
		REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
		const auto &analysis = result.unwrap();
		CHECK(analysis.equations.proxy_atoms ==
		      std::vector<std::size_t>{0, 1, 2});
		REQUIRE(analysis.equations.target.size() == 12);
		CHECK(analysis.equations.target(5) == doctest::Approx(-5.f));
		CHECK(analysis.equations.target(11) == doctest::Approx(5.f));
		CHECK(analysis.estimates().isApprox(analysis.equations.target));
	}

	SUBCASE("explicit All exposes the core proxy forces by atom ID")
	{
		const auto result = analyzeStaticForces(group, static_scope::All{});
		REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
		const auto forces = result.unwrap().coreProxyForces();
		REQUIRE(forces.size() == 3);
		CHECK(forces[0].atom_id == 0);
		CHECK(forces[1].atom_id == 1);
		CHECK(forces[2].atom_id == 2);
		CHECK(forces[1].force.x == doctest::Approx(2.5f));
		CHECK(forces[1].force.y == doctest::Approx(2.5f));
		CHECK(forces[1].force.z == doctest::Approx(0.f));
	}

	SUBCASE("a shell angle contributes a moment on the retained core bond")
	{
		const auto sphere_with_shell =
		    static_scope::SphereWithShell::create({1.f, 0.f, 0.f}, 1.0, 3.0);
		REQUIRE(sphere_with_shell.is_ok());
		const auto result =
		    analyzeStaticForces(group, sphere_with_shell.unwrap());
		REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
		const auto &equations = result.unwrap().equations;
		CHECK(equations.bond_ids == std::vector<std::size_t>{0});
		CHECK(equations.proxy_atoms == std::vector<std::size_t>{0, 1});
		CHECK(equations.matrix.rows() == 6);
		CHECK(equations.matrix.cols() == 6);
		CHECK(equations.target(5) == doctest::Approx(-5.f));
	}

	SUBCASE("an interaction override adds a shell to the solution sphere")
	{
		const auto core = static_scope::Sphere::create({1.f, 0.f, 0.f}, 1.0);
		const auto shell =
		    static_scope::SphereWithShell::create({1.f, 0.f, 0.f}, 1.0, 3.0);
		REQUIRE(core.is_ok());
		REQUIRE(shell.is_ok());
		const auto without_shell = analyzeStaticForces(group, core.unwrap());
		REQUIRE(without_shell.is_ok());
		CHECK(without_shell.unwrap().equations.target.isZero());

		const auto result = analyzeStaticForces(
		    group, core.unwrap(), {.bond_angle_scope = shell.unwrap()});
		REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
		CHECK(result.unwrap().equations.bond_ids ==
		      without_shell.unwrap().equations.bond_ids);
		CHECK(result.unwrap().equations.proxy_atoms ==
		      without_shell.unwrap().equations.proxy_atoms);
		CHECK(result.unwrap().equations.target(5) == doctest::Approx(-5.f));
	}

	SUBCASE("skips angles with hydrogen at an end")
	{
		right.setElementSymbol("H");
		const auto result = analyzeStaticForces(group);
		REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
		CHECK(result.unwrap().equations.target.isZero());
	}

	SUBCASE("disabling bond-length forces skips bond-length geometry")
	{
		BondLength invalid_bond(&group, &left, &right, 2.0, -1.0);
		CHECK(analyzeStaticForces(group).is_err());

		const auto result = analyzeStaticForces(group, static_scope::All{},
		                                        {.bond_length_forces = false});
		REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
		const auto &target = result.unwrap().equations.target;
		REQUIRE(target.size() == 18);
		CHECK(target(5) == doctest::Approx(-5.f));
		CHECK(target(11) == doctest::Approx(5.f));
	}
}

TEST_CASE("analyzeStaticForces adds bond-length forces to the balance")
{
	using rope::force_calc::analyzeStaticForces;
	namespace static_scope = rope::force_calc::static_scope;

	Atom left("GLY", "N"), centre("GLY", "CA"), right("GLY", "C");
	left.setInitialPosition({0.f, 0.f, 0.f});
	centre.setInitialPosition({2.f, 0.f, 0.f});
	right.setInitialPosition({4.f, 0.f, 0.f});
	centre.setDerivedPosition({0.f, 2.25f, 0.f});
	right.setDerivedPosition({0.f, 4.25f, 0.f});

	AtomGroup group;
	group.add(&left);
	group.add(&centre);
	group.add(&right);
	BondLength left_bond(&group, &left, &centre, 2.0, 0.125);
	BondLength right_bond(&group, &centre, &right, 2.0, 0.125);

	SUBCASE("the stretched bond loads its neighbour along the initial axis")
	{
		const auto result = analyzeStaticForces(group);
		REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
		const auto &target = result.unwrap().equations.target;
		REQUIRE(target.size() == 12);
		CHECK(target.head<6>().isZero());
		CHECK(target(6) == doctest::Approx(2.f));
		CHECK(target.tail<5>().isZero());
	}

	SUBCASE("skips a stretched bond with hydrogen at an end")
	{
		left.setElementSymbol("H");
		const auto result = analyzeStaticForces(group);
		REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
		CHECK(result.unwrap().equations.target.isZero());
	}

	SUBCASE("disabling bond-angle torques skips angle topology")
	{
		BondAngle angle_with_missing_bond(&group, &left, &right, &centre, 100.0,
		                                  2.0);
		CHECK(analyzeStaticForces(group).is_err());

		const auto result = analyzeStaticForces(group, static_scope::All{},
		                                        {.bond_angle_torques = false});
		REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
		const auto &target = result.unwrap().equations.target;
		REQUIRE(target.size() == 12);
		CHECK(target(6) == doctest::Approx(2.f));
	}
}

TEST_CASE("a shell bridge leaves disconnected components in the solution")
{
	using namespace rope::force_calc;
	Atom a("GLY", "N"), b("GLY", "CA"), c("GLY", "C");
	Atom d("GLY", "O"), e("GLY", "CB");
	a.setInitialPosition({0.f, 0.f, 0.f});
	b.setInitialPosition({1.f, 0.f, 0.f});
	c.setInitialPosition({1.5f, 2.f, 0.f});
	d.setInitialPosition({2.f, 0.f, 0.f});
	e.setInitialPosition({3.f, 0.f, 0.f});
	AtomGroup group;
	group.add(&a);
	group.add(&b);
	group.add(&c);
	group.add(&d);
	group.add(&e);
	BondLength ab(&group, &a, &b, 1.0);
	BondLength bc(&group, &b, &c, 2.0);
	BondLength cd(&group, &c, &d, 2.0);
	BondLength de(&group, &d, &e, 1.0);

	const auto scope =
	    static_scope::SphereWithShell::create({1.5f, 0.f, 0.f}, 1.5, 2.);
	REQUIRE(scope.is_ok());
	const auto result = analyzeStaticForces(group, scope.unwrap());
	REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
	const auto &analysis = result.unwrap();
	CHECK(analysis.equations.bond_ids == std::vector<std::size_t>{0, 3});
	CHECK(analysis.equations.proxy_atoms ==
	      std::vector<std::size_t>{0, 1, 3, 4});
	const Eigen::MatrixXf matrix(analysis.equations.matrix);
	REQUIRE(matrix.rows() == 12);
	REQUIRE(matrix.cols() == 12);
	CHECK(matrix.topRightCorner(6, 6).isZero());
	CHECK(matrix.bottomLeftCorner(6, 6).isZero());
	CHECK(analysis.solution.rank == 10);
}
#endif // ROPE_INLINE_TESTS
