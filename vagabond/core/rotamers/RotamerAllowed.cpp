//
// Created by romain on 01/12/2026.
//
#include <cfloat>
#include <cmath>
#include <iostream>

#include <vagabond/core/rotamers/RotamerAllowed.h>
#include <vagabond/core/rotamers/RotamerModifier.h>
#include <vagabond/core/rotamers/RotamerBouquet.h>
#include <vagabond/core/rotamers/RotamerProxMatrix.h>

namespace RotamerAllowed
{
    std::map<Bouquet *, std::vector<float>> FirstRotamerMatrices(RotamerModifier &mod, std::vector<Bouquet *> resChain)
    {
        std::map<Bouquet *, std::vector<float>> firstRotamersChainA{};
        for (auto const &bouquet : resChain)
        {
            std::vector<float> vectorRot{};
            vectorRot.resize(bouquet->storeSize(), 1);
            vectorRot[0] = 2;
            firstRotamersChainA[bouquet] = vectorRot;
        }
        return firstRotamersChainA;
    }

    std::map<Bouquet *, std::vector<float>> AllowedRotamerMatrices(RotamerModifier &mod, std::map<Bouquet *, std::vector<float>> rotamersStepN)
    {
        auto &proxMatrices = mod.proximityMatrices();
        std::map<Bouquet *, std::vector<float>> nextRotamers{};
        for (const auto &[bouquet, rotPresent] : rotamersStepN)
        {
            std::vector<float> allowedNext{};
            allowedNext.resize(rotPresent.size());
            for (int x = 0; x < rotPresent.size(); x++)
            {
                if (rotPresent[x] == 2)
                {
                    allowedNext[x] = 2;
                }
                else if (rotPresent[x] == 1)
                {
                    Eigen::VectorXf rotMap = proxMatrices[bouquet->atomPos(0).begin()->first->code()].row(x - 1);
                    for (int pos{0}; pos < rotMap.size(); pos++)
                    {
                        if (rotMap(pos) == 1)
                        {
                            allowedNext[pos + 1] = 1;
                        }
                    }
                }
            }
            nextRotamers[bouquet] = allowedNext;
        }
        return nextRotamers;
    }

    std::map<Bouquet *, std::vector<float>> newMatrix(RotamerModifier &mod, std::map<Bouquet *, std::vector<float>> const &prevAllowed, Eigen::MatrixXi const &currentCollisions, std::map<Bouquet *, int> const &rowOffsets)
    {
        auto &proxMatrices = mod.proximityMatrices();
        std::string mainChain = mod.mainChainName();
        std::map<Bouquet *, std::vector<float>> nextRotamers{};
        int errorCount{0};
        for (const auto &[bouquet, rotPresent] : prevAllowed)
        {
            std::vector<float> allowedNext{};
            allowedNext.resize(rotPresent.size(), 0);
            int rowOffset = rowOffsets.at(bouquet);
            if (proxMatrices[bouquet->atomPos(0).begin()->first->code()].outerSize() != rotPresent.size() - 1)
            {
                std::cout << bouquet->name().first.as_string() << "\texpecting " << proxMatrices[bouquet->atomPos(0).begin()->first->code()].outerSize() << "\trotamers, having\t" << rotPresent.size() - 1;
                std::cout << std::endl;
            }
            if (rotPresent[0] != 2)
            {
                std::cout << "NOOOOOOOOOOOOOOOOOO\t" << bouquet->name().first.as_string() << '\t' << errorCount;
                errorCount++;
                std::cout << std::endl;
            }
            for (int x = 0; x < rotPresent.size(); x++)
            {
                if (rotPresent[x] == 2)
                {
                    allowedNext[x] = 2;
                }
                else if (rotPresent[x] == 1)
                {
                    Eigen::VectorXf rotMap = proxMatrices[bouquet->atomPos(0).begin()->first->code()].row(x - 1);
                    for (int pos{0}; pos < rotMap.size(); pos++)
                    {
                        if (rotMap(pos) == 1)
                        {
                            if (bouquet->atomPos(x).begin()->first->chain() == mainChain)
                            {
                                if (currentCollisions.row(rowOffset + pos).sum() < rotMap.size())
                                {
                                    allowedNext[pos + 1] = 1;
                                }
                            }
                            else
                            {
                                if (currentCollisions.col(rowOffset + pos).sum() < rotMap.size())
                                {
                                    allowedNext[pos + 1] = 1;
                                }
                            }
                        }
                    }
                }
            }
            nextRotamers[bouquet] = allowedNext;
        }
        return nextRotamers;
    }

    std::map<Bouquet *, std::vector<std::vector<float>>> FirstRotamerMatricesTest(RotamerModifier &mod, std::vector<Bouquet *> resChain)
    {
        auto &proxMatricesTop = mod.proximityMatricesTop();
        std::map<Bouquet *, std::vector<std::vector<float>>> firstRotamersChainATest{};
        for (auto const &bouquet : resChain)
        {
            std::map<Atom *, glm::vec3> initialAtomPos{bouquet->atomPos(0)};
            std::vector<float> vectorRot{};
            vectorRot.resize(bouquet->storeSize());
            float minDist{FLT_MAX};
            int rotamer{};
            for (int x = 1; x <= bouquet->storeSize() - 1; x++)
            {
                std::map<Atom *, glm::vec3> RotAtomPos{bouquet->atomPos(x)};
                float length{0};
                for (auto const &pairs : initialAtomPos)
                {
                    if (!pairs.first->isMainChain())
                        length += abs(glm::length(pairs.second - RotAtomPos[pairs.first]));
                }
                if (length < minDist)
                {
                    minDist = length;
                    rotamer = x;
                }
            }
            vectorRot[0] = 2;
            for (int x = 1; x <= bouquet->storeSize() - 1; x++)
            {
                if (rotamer == x)
                {
                    vectorRot[x] = 1;
                }
                else
                {
                    vectorRot[x] = 0;
                }
            }
            std::vector<std::vector<float>> vecVec{};
            for (int x{0}; x < proxMatricesTop[bouquet->atomPos(0).begin()->first->code()].size(); x++)
                vecVec.emplace_back(vectorRot);
            firstRotamersChainATest[bouquet] = vecVec;
        }
        return firstRotamersChainATest;
    }

    std::map<Bouquet *, std::vector<std::vector<float>>> AllowedRotamerMatricesTest(RotamerModifier &mod, std::map<Bouquet *, std::vector<std::vector<float>>> rotamersStepN)
    {
        auto &proxMatricesTop = mod.proximityMatricesTop();
        std::map<Bouquet *, std::vector<std::vector<float>>> nextRotamers{};
        for (const auto &[bouquet, rotPresent] : rotamersStepN)
        {
            int counter{0};
            std::vector<std::vector<float>> allowedNext{};
            for (auto rot : rotPresent)
            {
                std::vector<float> allowedRot{};
                allowedRot.resize(rot.size(), 0);
                for (int x = 0; x < rot.size(); x++)
                {
                    if (rot[x] == 2)
                    {
                        allowedRot[x] = 2;
                    }
                    else if (rot[x] == 1)
                    {
                        Eigen::VectorXf rotMap = proxMatricesTop[bouquet->atomPos(0).begin()->first->code()][counter].row(x - 1);
                        for (int pos{0}; pos < rotMap.size(); pos++)
                        {
                            if (rotMap(pos) == 1)
                            {
                                allowedRot[pos + 1] = 1;
                            }
                        }
                    }
                }
                allowedNext.emplace_back(allowedRot);
                counter++;
            }
            nextRotamers[bouquet] = allowedNext;
        }
        return nextRotamers;
    }

    std::map<Bouquet *, std::vector<std::vector<float>>> newMatrixTest(RotamerModifier &mod, std::map<Bouquet *, std::vector<std::vector<float>>> const &prevAllowed, Eigen::MatrixXi const &currentCollisions, std::map<Bouquet *, int> const &rowOffsets)
    {
        auto &proxMatricesTop = mod.proximityMatricesTop();
        std::string mainChain = mod.mainChainName();
        std::map<Bouquet *, std::vector<std::vector<float>>> nextRotamers{};
        int errorCount{0};
        for (const auto &[bouquet, rotPresent] : prevAllowed)
        {
            int counter{0};
            int rowOffset = rowOffsets.at(bouquet);
            std::vector<std::vector<float>> allowedNext{};
            for (auto rot : rotPresent)
            {
                std::vector<float> allowedRot{};
                allowedRot.resize(rot.size(), 0);
                if (proxMatricesTop[bouquet->atomPos(0).begin()->first->code()][0].outerSize() != rot.size() - 1)
                {
                    std::cout << bouquet->name().first.as_string() << "\texpecting " << proxMatricesTop[bouquet->atomPos(0).begin()->first->code()][0].outerSize() << "\trotamers, having\t" << rotPresent.size() - 1;
                    std::cout << std::endl;
                }
                if (rot[0] != 2)
                {
                    std::cout << "NOOOOOOOOOOOOOOOOOO\t" << bouquet->name().first.as_string() << '\t' << errorCount;
                    errorCount++;
                    std::cout << std::endl;
                }
                for (int x = 0; x < rot.size(); x++)
                {
                    if (rot[x] == 2)
                    {
                        allowedRot[x] = 2;
                    }
                    else if (rot[x] == 1)
                    {
                        Eigen::VectorXf rotMap = proxMatricesTop[bouquet->atomPos(0).begin()->first->code()][counter].row(x - 1);
                        for (int pos{0}; pos < rotMap.size(); pos++)
                        {
                            if (rotMap(pos) == 1)
                            {
                                if (bouquet->atomPos(x).begin()->first->chain() == mainChain)
                                {
                                    if (currentCollisions.row(rowOffset + pos).sum() < rotMap.size())
                                        allowedRot[pos + 1] = 1;
                                }
                                else
                                {
                                    if (currentCollisions.col(rowOffset + pos).sum() < rotMap.size())
                                        allowedRot[pos + 1] = 1;
                                }
                            }
                        }
                    }
                }
                allowedNext.emplace_back(allowedRot);
                counter++;
            }
            nextRotamers[bouquet] = allowedNext;
        }
        return nextRotamers;
    }

    std::map<std::string, Eigen::MatrixXf> proximityMatrix(RotamerModifier &mod)
    {
        auto &proxMatrices = mod.proximityMatrices();
        auto &proxMatricesTop = mod.proximityMatricesTop();
        auto &lib = mod.rotamerLibrary();
        RotMatrix *rotMat = new RotMatrix(lib._allRotamers);
        proxMatrices = rotMat->getPossibleRotamers(false);
        std::map<std::string, Eigen::MatrixXf> tempProxMatrices = rotMat->getPossibleRotamers(true);
        for (auto [bouquet, matrix] : tempProxMatrices)
            for (int counter{0}; counter < matrix.outerSize(); counter++)
            {
                Eigen::MatrixXf modified = matrix;
                const float threshold = static_cast<float>(matrix.outerSize() - counter);
                for (int i = 0; i < modified.rows(); i++)
                    for (int j = 0; j < modified.cols(); j++)
                        modified(i, j) = (modified(i, j) <= threshold) ? 1.0f : 0.0f;
                proxMatricesTop[bouquet].emplace_back(modified);
            }
        return proxMatrices;
    }

    std::map<Bouquet *, std::vector<float>> rotamersFromModel(RotamerModifier &mod)
    {
        std::map<Bouquet *, std::vector<float>> closestRotList{};
        std::vector<Bouquet *> resChain{mod.bouquet().bouquetsForChain(mod.mainChainName())};
        std::vector<Bouquet *> resChainTemp{mod.bouquet().bouquetsForChain(mod.secChainName())};
        std::vector<Bouquet *> resAllChain{};
        for (auto ele : resChain)
            resAllChain.emplace_back(ele);
        for (auto ele : resChainTemp)
            resAllChain.emplace_back(ele);
        for (auto const &bouquet : resAllChain)
        {
            std::map<Atom *, glm::vec3> initialAtomPos{bouquet->atomPos(0)};
            std::vector<float> vectorRot{};
            vectorRot.resize(bouquet->storeSize());
            float minDist{FLT_MAX};
            float secondminDist{FLT_MAX};
            int closestrotamer{}; // Working here with the 2 closest rotamer to allow for a better flexibility when deciding if the paths are true or not
            int secondrotamer{};
            for (int x = 1; x <= bouquet->storeSize() - 1; x++)
            {
                std::map<Atom *, glm::vec3> RotAtomPos{bouquet->atomPos(x)};
                float length{0};
                for (auto const &pairs : initialAtomPos)
                {
                    if (!pairs.first->isMainChain())
                        length += abs(glm::length(pairs.second - RotAtomPos[pairs.first]));
                }
                if (length < minDist)
                {
                    secondminDist = minDist;
                    minDist = length;
                    secondrotamer = closestrotamer;
                    closestrotamer = x;
                }
                else if (length < secondminDist)
                {
                    secondminDist = length;
                    secondrotamer = x;
                }
            }
            vectorRot[0] = 2;
            for (int x = 1; x <= bouquet->storeSize() - 1; x++)
            {
                if (closestrotamer == x || secondrotamer == x)
                {
                    vectorRot[x] = 1;
                }
                else
                {
                    vectorRot[x] = 0;
                }
            }
            closestRotList[bouquet] = vectorRot;
        }
        return closestRotList;
    }
}
