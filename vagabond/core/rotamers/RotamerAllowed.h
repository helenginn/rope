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
    std::map<Bouquet *, std::vector<float>> FirstRotamerMatrices(RotamerModifier &mod, std::vector<Bouquet *> resChain);
    std::map<Bouquet *, std::vector<float>> AllowedRotamerMatrices(RotamerModifier &mod, std::map<Bouquet *, std::vector<float>> rotamersStepN);
    std::map<Bouquet *, std::vector<float>> newMatrix(RotamerModifier &mod, std::map<Bouquet *, std::vector<float>> const &prevAllowed, Eigen::MatrixXi const &currentCollisions, std::map<Bouquet *, int> const &rowOffsets);

    std::map<Bouquet *, std::vector<std::vector<float>>> FirstRotamerMatricesTest(RotamerModifier &mod, std::vector<Bouquet *> resChain);
    std::map<Bouquet *, std::vector<std::vector<float>>> AllowedRotamerMatricesTest(RotamerModifier &mod, std::map<Bouquet *, std::vector<std::vector<float>>> rotamersStepN);
    std::map<Bouquet *, std::vector<std::vector<float>>> newMatrixTest(RotamerModifier &mod, std::map<Bouquet *, std::vector<std::vector<float>>> const &prevAllowed, Eigen::MatrixXi const &currentCollisions, std::map<Bouquet *, int> const &rowOffsets);

    std::map<std::string, Eigen::MatrixXf> proximityMatrix(RotamerModifier &mod);
    std::map<Bouquet *, std::vector<float>> rotamersFromModel(RotamerModifier &mod);
}

#endif
