#include <doctest/doctest.h>
#include <vagabond/core/FileManager.h>
#include <vagabond/core/Environment.h>
#include <vagabond/core/GeometryTable.h>
#include <vagabond/core/AtomContent.h>
#include <vagabond/core/BondLength.h>
#include <vagabond/core/files/File.h>
#include <vagabond/core/forces/ForceAnalysis.h>
#include <vagabond/core/forces2/StaticForceAnalysis.h>
#include <vagabond/core/forces2/StressStrain.h>
#include <vagabond/core/forces2/geometry/ForceGeometry.h>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <memory>

namespace
{
	std::unique_ptr<File> loadReferenceGeometry()
	{
		const char *directory = std::getenv("ROPE_FORCES_FIXTURES");
		REQUIRE(directory != nullptr);
		const std::filesystem::path fixtures{directory};

		const char *dataDirectory = std::getenv("ROPE_DATA_DIR");
		REQUIRE(dataDirectory != nullptr);
		Environment::fileManager()->setDataDirectory(dataDirectory);

		const auto dictionaryPath = fixtures / "MLE.cif";
		const auto pdbPath = fixtures / "6mw1.h.pdb";
		REQUIRE(std::filesystem::is_regular_file(dictionaryPath));
		REQUIRE(std::filesystem::is_regular_file(pdbPath));

		GeometryTable::loadExtraGeometries({dictionaryPath.string()});

		return std::unique_ptr<File>{File::loadUnknown(pdbPath.string())};
	}

	rope::force_calc::ForceCalcResultReport
	solveLegacy(AtomContent &atoms, bool include_bond_lengths)
	{
		ForceAnalysis analysis(&atoms);
		analysis.convert(false);
		analysis.toggleReason(AbstractForce::ReasonBondLength,
		                      include_bond_lengths);
		analysis.toggleReason(AbstractForce::ReasonBondTorsion, false);
		analysis.toggleReason(AbstractForce::ReasonVdwContact, false);
		analysis.toggleReason(AbstractForce::ReasonElectrostaticContact, false);
		analysis.toggleReason(AbstractForce::ReasonBondAngle, true);

		return analysis.calculate(false);
	}
}

TEST_CASE("A shell bond contributes a load without adding equilibrium rows" *
          doctest::test_suite("force-e2e"))
{
	using namespace rope::force_calc;
	Atom left("GLY", "N"), centre("GLY", "CA"), right("GLY", "C");
	left.setInitialPosition({0.f, 0.f, 0.f});
	centre.setInitialPosition({2.f, 0.f, 0.f});
	right.setInitialPosition({4.f, 0.f, 0.f});
	right.setDerivedPosition({4.25f, 0.f, 0.f});
	AtomGroup group;
	group.add(&left);
	group.add(&centre);
	group.add(&right);
	BondLength core_bond(&group, &left, &centre, 2.0, 0.125);
	BondLength shell_bond(&group, &centre, &right, 2.0, 0.125);

	const auto scope =
	    static_scope::SphereWithShell::create({1.f, 0.f, 0.f}, 1.0, 3.0);
	REQUIRE(scope.is_ok());
	const auto geometry = ForceGeometry::read(group);
	const auto analysis = analyzeStaticForces(geometry, scope.unwrap());
	REQUIRE_MESSAGE(analysis.is_ok(), analysis.unwrap_err());
	const auto &solved = analysis.unwrap();
	CHECK(solved.equations.bond_ids == std::vector<std::size_t>{0});
	CHECK(solved.equations.proxy_atoms == std::vector<std::size_t>{0, 1});
	REQUIRE(solved.equations.target.size() == 6);
	CHECK(solved.equations.target(0) == doctest::Approx(-2.f));
	CHECK(solved.estimates().isApprox(solved.equations.target));

	const auto result = analyzeStressStrain(geometry, scope.unwrap());
	REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
	const auto &report = result.unwrap();
	CHECK(report.prediction.equations.target.isZero());
	REQUIRE(report.bonds.size() == 1);
	CHECK(report.bonds[0].bond_id == 0);
	CHECK(report.bonds[0].stress == doctest::Approx(0.f));
	CHECK(report.bonds[0].strain == doctest::Approx(-4.f));
}

TEST_CASE("REFERENCE GEOMETRY" * doctest::test_suite("force-e2e"))
{
	auto file = loadReferenceGeometry();
	REQUIRE(file != nullptr);
	std::unique_ptr<AtomContent> atoms{file->atoms()};
	REQUIRE(atoms != nullptr);

	const auto report = solveLegacy(*atoms, false);

	CHECK(report.stress_strain.size() == 42);
	CHECK(report.target_estimate.size() == 516);
	REQUIRE(report.stress_strain_correlation.has_value());
	CHECK(*report.stress_strain_correlation ==
	      doctest::Approx(0.60945).epsilon(1e-4));

	const auto result = rope::force_calc::analyzeStressStrain(
	    rope::force_calc::ForceGeometry::read(*atoms));
	REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());
	const auto &rows = result.unwrap().bonds;
	REQUIRE(rows.size() == report.stress_strain.size());
	constexpr float tolerance = 1e-4f;
	for (std::size_t i = 0; i < rows.size(); ++i)
	{
		CAPTURE(rows[i].bond_id);
		CHECK(std::abs(rows[i].strain - report.stress_strain[i].strain) <=
		      tolerance);
		CHECK(std::abs(rows[i].stress - report.stress_strain[i].stress) <=
		      tolerance);
	}
}

TEST_CASE("Bond-length and bond-angle balance matches the legacy analysis" *
          doctest::test_suite("force-e2e"))
{
	auto file = loadReferenceGeometry();
	REQUIRE(file != nullptr);
	std::unique_ptr<AtomContent> atoms{file->atoms()};
	REQUIRE(atoms != nullptr);

	// The legacy conversion adds symmetry copies to the group used by both runs.
	const auto legacy = solveLegacy(*atoms, true);
	const auto result = rope::force_calc::analyzeStaticForces(*atoms);
	REQUIRE_MESSAGE(result.is_ok(), result.unwrap_err());

	const auto &analysis = result.unwrap();
	const auto &targets = analysis.equations.target;
	const auto estimates = analysis.estimates();
	REQUIRE_FALSE(legacy.target_estimate.empty());
	REQUIRE(static_cast<std::size_t>(targets.size()) ==
	        legacy.target_estimate.size());
	REQUIRE(estimates.size() == targets.size());

	// SparseQR can accumulate round-off differently for each column order.
	constexpr float tolerance = 1e-4f;
	for (Eigen::Index row = 0; row < targets.size(); ++row)
	{
		CAPTURE(row);
		const auto &expected =
		    legacy.target_estimate[static_cast<std::size_t>(row)];
		const float residual = estimates(row) - targets(row);
		const float legacy_residual = expected.estimate - expected.target;
		CHECK(std::abs(targets(row) - expected.target) <= tolerance);
		CHECK(std::abs(estimates(row) - expected.estimate) <= tolerance);
		CHECK(std::abs(residual - legacy_residual) <= tolerance);
	}
}
