#include <doctest/doctest.h>
#include <vagabond/core/FileManager.h>
#include <vagabond/core/Environment.h>
#include <vagabond/core/GeometryTable.h>
#include <vagabond/core/AtomContent.h>
#include <vagabond/core/files/File.h>
#include <vagabond/core/forces/ForceAnalysis.h>
#include <vagabond/core/forces2/StaticForceAnalysis.h>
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
