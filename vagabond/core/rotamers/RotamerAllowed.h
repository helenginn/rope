//
// Created by romain on 01/12/2026.
//
#ifndef __vagabond__RotamerAllowed__
#define __vagabond__RotamerAllowed__

#include <map>
#include <vector>
#include <string>

#include <glm/glm.hpp>
#include <vagabond/utils/Eigen/Core>

class RotamerModifier;
class Bouquet;

namespace RotamerAllowed
{
    std::map<Bouquet *, std::vector<int>> FirstRotamerMatrices(RotamerModifier &mod, std::vector<Bouquet *> resChain);
    std::map<Bouquet *, std::vector<int>> AllowedRotamerMatrices(RotamerModifier &mod, std::map<Bouquet *, std::vector<int>> rotamersStepN);
    std::map<Bouquet *, std::vector<int>> newMatrix(RotamerModifier &mod, std::map<Bouquet *, std::vector<int>> const &prevAllowed, Eigen::MatrixXi const &currentCollisions, std::map<Bouquet *, int> const &rowOffsets);

    std::map<Bouquet *, std::vector<std::vector<int>>> FirstRotamerMatricesTest(RotamerModifier &mod, std::vector<Bouquet *> resChain);
    std::map<Bouquet *, std::vector<std::vector<int>>> AllowedRotamerMatricesTest(RotamerModifier &mod, std::map<Bouquet *, std::vector<std::vector<int>>> rotamersStepN);
    std::map<Bouquet *, std::vector<std::vector<int>>> newMatrixTest(RotamerModifier &mod, std::map<Bouquet *, std::vector<std::vector<int>>> const &prevAllowed, Eigen::MatrixXi const &currentCollisions, std::map<Bouquet *, int> const &rowOffsets);

    std::map<std::string, Eigen::MatrixXf> proximityMatrix(RotamerModifier &mod);
    std::map<Bouquet *, std::vector<int>> rotamersFromModel(RotamerModifier &mod);
}

#endif
