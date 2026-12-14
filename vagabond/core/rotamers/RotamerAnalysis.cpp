//
// Created by romain on 01/12/2026.
//
#include <fstream>
#include <iostream>
#include <regex>

#include <vagabond/core/rotamers/RotamerAnalysis.h>
#include <vagabond/core/rotamers/RotamerAllowed.h>
#include <vagabond/core/rotamers/RotamerModifier.h>
#include <vagabond/core/rotamers/RotamerBouquet.h>

namespace RotamerAnalysis
{
    glm::vec3 analysisTest(RotamerModifier &mod, int timePoints, std::vector<glm::vec3> startPos, int willIterate, bool path)
    {
        auto &bouquet = mod.bouquet();
        std::string mainChain = mod.mainChainName();
        std::string secChain = mod.secChainName();
        std::string entityId = mod.entityId();
        glm::mat4x4 transform = mod.transform();

        // STEP 1: Initialisation
        std::vector<Bouquet *> resChainA{bouquet.bouquetsForChain(mainChain)};
        std::vector<Bouquet *> resChainB{bouquet.bouquetsForChain(secChain)};
        std::vector<std::string> resChainAstr{};
        for (Bouquet *const &b : resChainA)
        {
            for (int r = 0; r < b->storeSize(); r++)
                resChainAstr.push_back(b->name().first.as_string() + std::to_string(r));
        }
        std::vector<std::string> resChainBstr{};
        for (Bouquet *const &b : resChainB)
        {
            for (int r = 0; r < b->storeSize(); r++)
                resChainBstr.push_back(b->name().first.as_string() + std::to_string(r));
        }
        int sizeA{0}, sizeB{0};
        for (const auto &b : resChainA)
            sizeA += b->storeSize();
        for (const auto &b : resChainB)
            sizeB += b->storeSize();
        std::vector<Eigen::MatrixXi> allAnalysis{};
        std::map<int, std::vector<std::vector<float>>> CollidingRotamersA{};
        std::map<int, std::vector<std::vector<float>>> CollidingRotamersB{};
        int iteration{0};

        std::map<Bouquet *, std::vector<float>> firstRotamersChainA = RotamerAllowed::FirstRotamerMatrices(mod, resChainA);
        std::map<Bouquet *, std::vector<float>> firstRotamersChainB = RotamerAllowed::FirstRotamerMatrices(mod, resChainB);
        std::map<int, std::map<int, std::map<Bouquet *, std::vector<float>>>> TotalCollidingRotamersApaths{};
        std::map<int, std::map<int, std::map<Bouquet *, std::vector<float>>>> TotalCollidingRotamersBpaths{};

        std::map<Bouquet *, std::vector<std::vector<float>>> firstRotamersChainATest = RotamerAllowed::FirstRotamerMatricesTest(mod, resChainA);
        std::map<Bouquet *, std::vector<std::vector<float>>> firstRotamersChainBTest = RotamerAllowed::FirstRotamerMatricesTest(mod, resChainB);
        std::map<int, std::map<int, std::map<Bouquet *, std::vector<std::vector<float>>>>> TotalCollidingRotamersApathsTest{};
        std::map<int, std::map<int, std::map<Bouquet *, std::vector<std::vector<float>>>>> TotalCollidingRotamersBpathsTest{};

        // STEP 2: iteration for every vector given in input
        for (const auto translation : startPos)
        {
            Eigen::MatrixXi totalCollisions(sizeA, sizeB);
            totalCollisions.fill(0);
            std::cout << "startPos number: " << iteration + 1 << '/' << startPos.size() << std::endl;
            glm::mat4x4 stepTransform = glm::translate(glm::mat4x4(1.0f), -translation / glm::vec3(timePoints + 1));

            std::map<int, std::map<Bouquet *, std::vector<float>>> CollidingRotamersApaths{};
            std::map<int, std::map<Bouquet *, std::vector<float>>> CollidingRotamersBpaths{};
            std::map<int, std::map<Bouquet *, std::vector<std::vector<float>>>> CollidingRotamersApathsTest{};
            std::map<int, std::map<Bouquet *, std::vector<std::vector<float>>>> CollidingRotamersBpathsTest{};

            std::map<Bouquet *, std::vector<float>> nextRotamersChainA{};
            CollidingRotamersApaths[0] = firstRotamersChainA;
            nextRotamersChainA = RotamerAllowed::AllowedRotamerMatrices(mod, firstRotamersChainA);
            std::map<Bouquet *, std::vector<float>> nextRotamersChainB{};
            CollidingRotamersBpaths[0] = firstRotamersChainB;
            nextRotamersChainB = RotamerAllowed::AllowedRotamerMatrices(mod, firstRotamersChainB);

            std::map<Bouquet *, std::vector<std::vector<float>>> nextRotamersChainATest{};
            CollidingRotamersApathsTest[0] = firstRotamersChainATest;
            nextRotamersChainATest = RotamerAllowed::AllowedRotamerMatricesTest(mod, firstRotamersChainATest);
            std::map<Bouquet *, std::vector<std::vector<float>>> nextRotamersChainBTest{};
            CollidingRotamersBpathsTest[0] = firstRotamersChainBTest;
            nextRotamersChainBTest = RotamerAllowed::AllowedRotamerMatricesTest(mod, firstRotamersChainBTest);

            std::map<Bouquet *, int> offsetA{}, offsetB{};
            {
                int row{0};
                for (auto const &b : resChainA)
                {
                    offsetA[b] = row;
                    row += b->storeSize();
                }
            }
            {
                int col{0};
                for (auto const &b : resChainB)
                {
                    offsetB[b] = col;
                    col += b->storeSize();
                }
            }

            bouquet.moveNoMap(glm::translate(glm::mat4x4(1.0f), translation), secChain);
            for (int x = 0; x <= timePoints; x++)
            {
                bouquet.moveNoMap(stepTransform, secChain);

                Eigen::MatrixXi currentCollisions{bouquet.fullCollisionChecks(resChainA, resChainB, sizeA, sizeB)};
                totalCollisions += currentCollisions;

                // Per-bouquet collision scores for chain A
                std::vector<float> RotamersA{};
                int line{0};
                for (auto const &b : resChainA)
                {
                    float collisions{0};
                    for (int r = 0; r < b->storeSize(); r++)
                    {
                        float totColl{0.f}, totNumOfRot{0.f};
                        if (currentCollisions.row(line).sum() != 0)
                        {
                            int pos{0};
                            float coll{0.f}, numOfRot{0.f};
                            std::string bouquetB{};
                            std::regex rgx("\\d+[A-Z]");
                            for (auto values : currentCollisions.row(line))
                            {
                                std::string const &resi = resChainBstr[pos];
                                std::smatch match;
                                std::regex_search(resi, match, rgx);
                                if (bouquetB != match[0])
                                {
                                    if (coll != 0)
                                    {
                                        totColl += coll;
                                        totNumOfRot += numOfRot;
                                    }
                                    numOfRot = 1;
                                    (values == 1 ? coll = 1 : coll = 0);
                                    bouquetB = match[0];
                                }
                                else
                                {
                                    (values == 1 ? coll += 1 : coll += 0);
                                    numOfRot += 1;
                                }
                                pos++;
                            }
                            totColl += coll;
                            totNumOfRot += numOfRot;
                            collisions += totColl / totNumOfRot;
                        }
                        line++;
                    }
                    RotamersA.push_back(collisions / static_cast<float>(b->storeSize()));
                }
                CollidingRotamersA[iteration].push_back(RotamersA);

                // Per-bouquet collision scores for chain B
                std::vector<float> RotamersB{};
                int row{0};
                for (auto const &b : resChainB)
                {
                    float collisions{0};
                    for (int r = 0; r < b->storeSize(); r++)
                    {
                        float totColl{0.f}, totNumOfRot{0.f};
                        if (currentCollisions.col(row).sum() != 0)
                        {
                            int pos{0};
                            float coll{0.f}, numOfRot{0.f};
                            std::string bouquetA{};
                            std::regex rgx("\\d+[A-Z]");
                            for (auto values : currentCollisions.col(row))
                            {
                                std::string const &resi = resChainAstr[pos];
                                std::smatch match;
                                std::regex_search(resi, match, rgx);
                                if (bouquetA != match[0])
                                {
                                    if (coll != 0)
                                    {
                                        totColl += coll;
                                        totNumOfRot += numOfRot;
                                    }
                                    numOfRot = 1;
                                    (values == 1 ? coll = 1 : coll = 0);
                                    bouquetA = match[0];
                                }
                                else
                                {
                                    (values == 1 ? coll += 1 : coll += 0);
                                    numOfRot += 1;
                                }
                                pos++;
                            }
                            totColl += coll;
                            totNumOfRot += numOfRot;
                            collisions += totColl / totNumOfRot;
                        }
                        row++;
                    }
                    RotamersB.push_back(collisions / static_cast<float>(b->storeSize()));
                }
                //Matrices calculations for the allowed matrices oin the next step
                nextRotamersChainA = RotamerAllowed::newMatrix(mod, nextRotamersChainA, currentCollisions, offsetA);
                CollidingRotamersApaths[x + 1] = nextRotamersChainA;
                nextRotamersChainATest = RotamerAllowed::newMatrixTest(mod, nextRotamersChainATest, currentCollisions, offsetA);
                CollidingRotamersApathsTest[x + 1] = nextRotamersChainATest;
                nextRotamersChainB = RotamerAllowed::newMatrix(mod, nextRotamersChainB, currentCollisions, offsetB);
                CollidingRotamersBpaths[x + 1] = nextRotamersChainB;
                CollidingRotamersB[iteration].push_back(RotamersB);
                nextRotamersChainBTest = RotamerAllowed::newMatrixTest(mod, nextRotamersChainBTest, currentCollisions, offsetB);
                CollidingRotamersBpathsTest[x + 1] = nextRotamersChainBTest;
            }
            allAnalysis.push_back(totalCollisions);
            TotalCollidingRotamersApaths[iteration] = CollidingRotamersApaths;
            TotalCollidingRotamersBpaths[iteration] = CollidingRotamersBpaths;
            TotalCollidingRotamersApathsTest[iteration] = CollidingRotamersApathsTest;
            TotalCollidingRotamersBpathsTest[iteration] = CollidingRotamersBpathsTest;
            iteration++;
        }

        // --- CSV writers ---

        // --- WRITER 1 ---
        // writing out the totalCollisions for each of the paths, for chainA and chainB
        // format is: run/iter{number}{instanceName}_paths_number_{pathsNumber}-{timePointsNumber}.csv
        for (int iter = 0; iter < startPos.size(); iter++)
        {
            std::string fileName{};
            if (willIterate == 0)
                fileName = "run/FINAL_" + entityId + "_paths_number_" + std::to_string(iter) + '-' + std::to_string(timePoints) + ".csv";
            else
                fileName = "run/iter" + std::to_string(willIterate) + "_" + entityId + "_paths_number_" + std::to_string(iter) + '-' + std::to_string(timePoints) + ".csv";

            std::string csvContent{};
            csvContent += std::to_string(startPos[iter].x) + ',' + std::to_string(startPos[iter].y) + ',' + std::to_string(startPos[iter].z) + '\n';
            for (auto const &b : resChainB)
                for (int r = 0; r < b->storeSize(); r++)
                    csvContent += b->name().first.as_string() + std::to_string(r) + ',';
            csvContent = csvContent.substr(0, csvContent.length() - 1);
            csvContent += '\n';
            for (auto const &element : resChainAstr)
                csvContent += element + ',';
            csvContent = csvContent.substr(0, csvContent.length() - 1);
            for (int ra = 0; ra < sizeA; ra++)
            {
                csvContent += '\n';
                for (int rb = 0; rb < sizeB; rb++)
                    csvContent += std::to_string(allAnalysis[iter](ra, rb)) + ',';
                csvContent = csvContent.substr(0, csvContent.length() - 1);
            }
            std::ofstream file(fileName);
            if (file.is_open())
            {
                file << csvContent;
                file.close();
            }
        }

        // --- WRITER 2 ---
        // writing out the totalCollisions for each of the paths, for chainA
        // format is: run/iter{instanceName}_paths_number_{pathsNumber}-{timePointsNumber}availRotA.csv
        for (auto const &pairs : CollidingRotamersA)
        {
            std::string fileName{};
            if (willIterate == 0)
                fileName = "run/FINAL_" + entityId + "_paths_number_" + std::to_string(pairs.first) + '-' + std::to_string(timePoints) + "availRotA.csv";
            else
                fileName = "run/iter" + std::to_string(willIterate) + "_" + entityId + "_paths_number_" + std::to_string(pairs.first) + '-' + std::to_string(timePoints) + "availRotA.csv";

            std::string csvContent{};
            csvContent += std::to_string(startPos[pairs.first].x) + ',' + std::to_string(startPos[pairs.first].y) + ',' + std::to_string(startPos[pairs.first].z) + '\n';
            for (auto const &b : resChainA)
                csvContent += b->name().first.as_string() + ',';
            csvContent = csvContent.substr(0, csvContent.length() - 1);
            csvContent += '\n';
            for (auto const &vector : pairs.second)
            {
                for (auto value : vector)
                    csvContent += std::to_string(value) + ',';
                csvContent = csvContent.substr(0, csvContent.length() - 1);
                csvContent += '\n';
            }
            std::ofstream file(fileName);
            if (file.is_open())
            {
                file << csvContent;
                file.close();
            }
        }

        // --- WRITER 3 ---
        // writing out the totalCollisions for each of the paths, for chainB
        // format is: run/iter{instanceName}_paths_number_{pathsNumber}-{timePointsNumber}availRotB.csv
        for (auto const &pairs : CollidingRotamersB)
        {
            std::string fileName{};
            if (willIterate == 0)
                fileName = "run/FINAL_" + entityId + "_paths_number_" + std::to_string(pairs.first) + '-' + std::to_string(timePoints) + "availRotB.csv";
            else
                fileName = "run/iter" + std::to_string(willIterate) + "_" + entityId + "_paths_number_" + std::to_string(pairs.first) + '-' + std::to_string(timePoints) + "availRotB.csv";

            std::string csvContent{};
            csvContent += std::to_string(startPos[pairs.first].x) + ',' + std::to_string(startPos[pairs.first].y) + ',' + std::to_string(startPos[pairs.first].z) + '\n';
            for (auto const &b : resChainB)
                csvContent += b->name().first.as_string() + ',';
            csvContent = csvContent.substr(0, csvContent.length() - 1);
            csvContent += '\n';
            for (auto const &vector : pairs.second)
            {
                for (auto const &value : vector)
                    csvContent += std::to_string(value) + ',';
                csvContent = csvContent.substr(0, csvContent.length() - 1);
                csvContent += '\n';
            }
            std::ofstream file(fileName);
            if (file.is_open())
            {
                file << csvContent;
                file.close();
            }
        }

        // --- WRITER 4 ---
        // writing out the totalCollisions for each of the paths, for chainA
        // format is: run/iter{instanceName}_paths_number_{pathsNumber}-{timePointsNumber}availRotApaths.csv
        for (int counter{0}; counter < startPos.size(); counter++)
        {
            // A paths
            {
                std::string fileName{};
                if (willIterate == 0)
                    fileName = "run/rotaPaths/FINAL_" + entityId + "_paths_number_" + std::to_string(counter) + '-' + std::to_string(timePoints) + "availRotApaths.csv";
                else
                    fileName = "run/rotaPaths/iter" + std::to_string(willIterate) + "_" + entityId + "_paths_number_" + std::to_string(counter) + '-' + std::to_string(timePoints) + "availRotApaths.csv";

                std::string csvContent{};
                csvContent += std::to_string(startPos[counter].x) + ',' + std::to_string(startPos[counter].y) + ',' + std::to_string(startPos[counter].z) + '\n';
                csvContent += "step,";
                for (auto const &b : resChainA)
                    for (int rot = 0; rot < b->storeSize(); rot++)
                        csvContent += b->name().first.as_string() + '_' + std::to_string(rot) + ',';
                csvContent = csvContent.substr(0, csvContent.length() - 1);
                for (int x{0}; x <= timePoints; x++)
                {
                    csvContent += '\n' + std::to_string(x);
                    auto &map = TotalCollidingRotamersApaths[counter][x];
                    for (auto const &b : resChainA)
                    {
                        for (auto const &value : map[b])
                            csvContent += ',' + std::to_string(value);
                    }
                }
                if (!path)
                {
                    auto &map = TotalCollidingRotamersApaths[counter][timePoints];
                    std::cout << "PathA " << counter << " is\t" << (isTruePath(mod.rotModel(), map) == false ? "FALSE" : "TRUE") << std::endl;
                }
                std::ofstream file(fileName);
                if (file.is_open())
                {
                    file << csvContent;
                    file.close();
                }
            }
            // --- WRITER 5 ---
            // writing out the totalCollisions for each of the paths, for chainB
            // format is: run/iter{instanceName}_paths_number_{pathsNumber}-{timePointsNumber}availRotBpaths.csv
            {
                std::string fileName{};
                if (willIterate == 0)
                    fileName = "run/rotaPaths/FINAL_" + entityId + "_paths_number_" + std::to_string(counter) + '-' + std::to_string(timePoints) + "availRotBpaths.csv";
                else
                    fileName = "run/rotaPaths/iter" + std::to_string(willIterate) + "_" + entityId + "_paths_number_" + std::to_string(counter) + '-' + std::to_string(timePoints) + "availRotBpaths.csv";

                std::string csvContent{};
                csvContent += std::to_string(startPos[counter].x) + ',' + std::to_string(startPos[counter].y) + ',' + std::to_string(startPos[counter].z) + '\n';
                csvContent += "step,";
                for (auto const &b : resChainB)
                    for (int rot = 0; rot < b->storeSize(); rot++)
                        csvContent += b->name().first.as_string() + '_' + std::to_string(rot) + ',';
                csvContent = csvContent.substr(0, csvContent.length() - 1);
                for (int x{0}; x <= timePoints; x++)
                {
                    csvContent += '\n' + std::to_string(x);
                    auto &map = TotalCollidingRotamersBpaths[counter][x];
                    for (auto const &b : resChainB)
                    {
                        for (auto const &value : map[b])
                            csvContent += ',' + std::to_string(value);
                    }
                }
                if (!path)
                {
                    auto &map = TotalCollidingRotamersBpaths[counter][timePoints];
                    std::cout << "PathB " << counter << " is\t" << (isTruePath(mod.rotModel(), map) == false ? "FALSE" : "TRUE") << std::endl;
                }
                std::ofstream file(fileName);
                if (file.is_open())
                {
                    file << csvContent;
                    file.close();
                }
            }
            // --- WRITER 5 ---
            // writing out the totalCollisions for each of the paths using the topn matrices, for chainB
            // format is: run/iter_test_{testNumber}_{instanceName}_paths_number_{pathsNumber}-{timePointsNumber}availRotBpathsTest.csv
            for (int x{0}; x < 33; x++)
            {
                std::string fileName{};
                if (willIterate == 0)
                    fileName = "run/rotaPathsTests/FINAL_test_" + std::to_string(x) + '_' + entityId + "_paths_number_" + std::to_string(counter) + '-' + std::to_string(timePoints) + "availRotBpaths.csv";
                else
                    fileName = "run/rotaPathsTests/iter" + std::to_string(willIterate) + "_test_" + std::to_string(x) + "_" + entityId + "_paths_number_" + std::to_string(counter) + '-' + std::to_string(timePoints) + "availRotBpaths.csv";

                std::string csvContent{};
                csvContent += std::to_string(startPos[counter].x) + ',' + std::to_string(startPos[counter].y) + ',' + std::to_string(startPos[counter].z) + '\n';
                csvContent += "step,";
                for (auto const &b : resChainB)
                    for (int rot = 0; rot < b->storeSize(); rot++)
                        csvContent += b->name().first.as_string() + '_' + std::to_string(rot) + ',';
                for (int t{0}; t <= timePoints; t++)
                {
                    auto &map = TotalCollidingRotamersBpathsTest[counter][t];
                    csvContent += '\n' + std::to_string(t);
                    for (auto const &b : resChainB)
                    {
                        const auto &row = (x < static_cast<int>(map[b].size()) - 1 ? map[b][x] : map[b].back());
                        for (auto const &value : row)
                            csvContent += ',' + std::to_string(value);
                    }
                }
                std::ofstream file(fileName);
                if (file.is_open())
                {
                    file << csvContent;
                    file.close();
                }
            }
        }

        // --- WRITER 5 ---
        // Print the vectors of each path to Hedgehog CSV
        std::string fileNameSHH{};
        if (willIterate == 0)
            fileNameSHH = "run/FINAL_" + entityId + "_hedgehog.csv";
        else
            fileNameSHH = "run/iter" + std::to_string(willIterate) + "_" + entityId + "_hedgehog.csv";

        std::string csvContent{};
        std::vector<glm::vec3> axisMain = mod.axisForChain(mainChain);
        std::vector<glm::vec3> axisSec = mod.axisForChain(secChain);
        glm::mat4x4 reset = glm::inverse(transform);
        reset[0][3] = 0.f;
        reset[1][3] = 0.f;
        reset[2][3] = 0.f;
        axisMain[0] = glm::vec3(reset * glm::vec4(axisMain[0], 1.f));
        axisMain[1] = glm::vec3(reset * glm::vec4(axisMain[1], 1.f));
        axisSec[0] = glm::vec3(reset * glm::vec4(axisSec[0], 1.f));
        axisSec[1] = glm::vec3(reset * glm::vec4(axisSec[1], 1.f));

        csvContent += mod.mainChainAnchorChain() + ',' + std::to_string(axisMain[0][0]) + ',' + std::to_string(axisMain[0][1]) + ',' + std::to_string(axisMain[0][2]) + ',' + std::to_string(axisMain[1][0]) + ',' + std::to_string(axisMain[1][1]) + ',' + std::to_string(axisMain[1][2]) + ',' + mod.secChainAnchorChain() + ',' + std::to_string(axisSec[0][0]) + ',' + std::to_string(axisSec[0][1]) + ',' + std::to_string(axisSec[0][2]) + ',' + std::to_string(axisSec[1][0]) + ',' + std::to_string(axisSec[1][1]) + ',' + std::to_string(axisSec[1][2]) + ',' + '\n';
        std::vector<glm::vec4> vectorsWeighted{};
        for (auto const &pairs : CollidingRotamersB)
        {
            std::vector<float> means{};
            for (auto const &vector : pairs.second)
            {
                float sumValues{0}, numberValues{0};
                for (auto const &values : vector)
                {
                    sumValues += values;
                    numberValues += 1;
                }
                means.push_back(sumValues / numberValues);
            }
            float sumValues{0}, numberValues{0};
            for (auto const &values : means)
            {
                sumValues += values;
                numberValues += 1;
            }
            glm::vec3 currentVec{reset * glm::vec4(startPos[pairs.first], 0.f)};
            csvContent += std::to_string(currentVec.x) + ',' + std::to_string(currentVec.y) + ',' + std::to_string(currentVec.z) + ',' + std::to_string(sumValues / numberValues) + '\n';
            if (willIterate != 0)
                vectorsWeighted.push_back(glm::vec4(startPos[pairs.first], sumValues / numberValues));
        }
        std::cout << csvContent;
        std::ofstream file(fileNameSHH);
        if (file.is_open())
        {
            file << csvContent;
            file.close();
        }

        if (willIterate != 0)
            return minimumClashes(vectorsWeighted);
        return glm::vec3(0, 0, 0);
    }

    void analysisPipeline(RotamerModifier &mod, int timePoints, std::vector<glm::vec3> startPos, int iterations)
    {
        while (iterations > 1)
        {
            glm::vec3 startPosIter{analysisTest(mod, timePoints, startPos, iterations, true)};
            startPos = newStartPos(startPos.size(), startPosIter, iterations);
            iterations -= 1;
        }
        analysisTest(mod, timePoints, startPos);
    }

    glm::vec3 minimumClashes(std::vector<glm::vec4> vectorsWeighted)
    {
        float sumOfWeight{0.f};
        glm::vec3 sumVectors{0.f};
        for (const auto &vectors : vectorsWeighted)
        {
            glm::vec3 current{glm::vec3(vectors)};
            float weight{1 / vectors.w};
            current = glm::normalize(current);
            sumVectors += current * glm::vec3(weight);
            sumOfWeight += weight;
        }
        return glm::normalize(sumVectors / sumOfWeight);
    }

    std::vector<glm::vec3> newStartPos(int numOfPos, glm::vec3 norm, int runNum)
    {
        std::vector<glm::vec3> newPos{};
        glm::vec3 currentPos{};
        glm::vec3 helper = (glm::abs(norm.x) < 0.9f) ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
        glm::vec3 ortho1 = glm::cross(norm, helper);
        glm::vec3 ortho2 = glm::cross(ortho1, norm);
        std::ofstream file{};
        std::string title{"Corrections_vectors_for_" + (runNum >= 2 ? "iter" + std::to_string(runNum) : "FINAL") + ".csv"};
        std::string csvContent{};
        csvContent += std::to_string(norm.x) + ',' + std::to_string(norm.y) + ',' + std::to_string(norm.z) + '\n';
        csvContent += std::to_string(ortho1.x) + ',' + std::to_string(ortho1.y) + ',' + std::to_string(ortho1.z) + '\n';
        csvContent += std::to_string(ortho2.x) + ',' + std::to_string(ortho2.y) + ',' + std::to_string(ortho2.z);
        file.open(title);
        if (file.is_open())
            file << csvContent;
        file.close();
        for (int counter = 0; counter < numOfPos; counter++)
        {
            currentPos = glm::normalize(norm * glm::vec3(RotamerModifier::RandGen(0, 1000)) + ortho1 * glm::vec3(RotamerModifier::RandGen(-1000, 1000)) + ortho2 * glm::vec3(RotamerModifier::RandGen(-1000, 1000))) * glm::vec3(10);
            newPos.push_back(currentPos);
        }
        return newPos;
    }

    bool isTruePath(std::map<Bouquet *, std::vector<float>> &modelRot, std::map<Bouquet *, std::vector<float>> &currentRot)
    {
        int vecNum{1};
        std::cout << "[DEBUG] modelRot has " << modelRot.size() << " bouquets, currentRot has " << currentRot.size() << " bouquets" << std::endl;
        for (auto [bouquet, vector] : currentRot)
        {
            // std::cout << "Vector " << vecNum << std::endl;
            // for (auto value : vector)
            //     std::cout << value << " ,";
            // std::cout << std::endl;
            int rotNum{0};
            // --- DEBUG START ---
            // for (auto [res, vec] : modelRot)
            // {
            //     std::cout << "[DEBUG] Bouquet " << res->name().first.as_string() << ": " << std::endl
            //               << "[DEBUG] ";
            //     for (int value : vec)
            //         std::cout << value << " ,";
            //     std::cout << std::endl;
            // }
            // std::cout << "[DEBUG] Bouquet " << bouquet->name().first.as_string() << std::endl;
            // --- DEBUG END ---
            for (auto startPos : modelRot[bouquet])
            {
                if (startPos == 1)
                {
                    // std::cout << "\tLe vecteur final a une valeur de " << vector[rotNum] << " et la pos originale : " << startPos << std::endl;
                    if (vector[rotNum] != 1)
                        return false;
                    else
                        break;
                }
                else
                {
                    // std::cout << "\tLe vecteur final a une valeur de " << vector[rotNum] << " et la pos originale : " << startPos << std::endl;
                }
                rotNum++;
            }
            // std::cout << std::endl
            //           << "Vector control above" << std::endl;
            vecNum++;
        }
        std::cout << "Should be true..." << std::endl;
        return true;
    }
}
