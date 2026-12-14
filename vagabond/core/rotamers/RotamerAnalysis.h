//
// Created by romain on 01/12/2026.
//
#ifndef __vagabond__RotamerAnalysis__
#define __vagabond__RotamerAnalysis__

#include "rotamers/RotamerBouquet.h"
#include <vector>

#include <glm/glm.hpp>

class RotamerModifier;

namespace RotamerAnalysis
{
    glm::vec3 analysisTest(RotamerModifier &mod, int timePoints, std::vector<glm::vec3> startPos, int willIterate = 0, bool path = false);
    bool isTruePath(std::map<Bouquet *, std::vector<float>> &modelRot, std::map<Bouquet *, std::vector<float>> &currentRot);
    void analysisPipeline(RotamerModifier &mod, int timePoints, std::vector<glm::vec3> startPos, int iterations = 1);
    glm::vec3 minimumClashes(std::vector<glm::vec4> vectorsWeighted);
    std::vector<glm::vec3> newStartPos(int numOfPos, glm::vec3 norm, int runNum);
}

#endif
