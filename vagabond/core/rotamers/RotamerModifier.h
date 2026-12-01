//
// Created by romain on 11/05/2026.
//

#ifndef __vagabond__RotamerModifier__
#define __vagabond__RotamerModifier__

#include "Rotamers.h"
#include "RotamerBouquet.h"
#include "StructureModification.h"
#include "AtomGroup.h"

class RotamerModifier : public StructureModification
{
protected:
    void prepareResources();

public:
    RotamerModifier(Instance *instMain, Instance *instSec, std::string &mainChain, std::string &secChain);
    void setup();
    ~RotamerModifier();
    enum points
    {
        Start,
        End
    };
    enum axis
    {
        X,
        Y
    };
    enum parameter
    {
        Default,
        Slider,
        Reset,
        Map,
        MoveX,
        MoveY
    };
    float submitJobAndRetrieve(float weight, parameter a = Default);
    void submitJob(float weight);
    void prepareMemory();
    void saveStructure(std::string const &name);
    void unifiedTorsionFetcher();
    void generateRotamerMapPosition();

    static void updatingAtomGroupPositions(glm::mat4x4 const &transformationMat, Atom *atom = nullptr);

    std::vector<glm::vec3> axisForChain(std::string const &chainName);

    void makePlan();
    std::vector<glm::vec3> drawChainAxis();
    std::vector<glm::vec3> drawAxis();
    std::vector<glm::vec3> RandStartPos(int const &numberPos);

    static int RandGen(int min, int max);

    void move(float weight, parameter xy);
    void moveDirection(const glm::vec3 &direction, float distance);
    glm::vec3 analysisTest(int timePoints, std::vector<glm::vec3> startPos, int willIterate = 0, bool path = false);
    glm::vec3 minimumClashes(std::vector<glm::vec4> vectorsWeighted);
    void analysisPipeline(int timePoints, std::vector<glm::vec3> startPos, int iterations = 1);
    std::vector<glm::vec3> newStartPos(int numOfPos, glm::vec3 norm, int runNum);

    std::vector<std::pair<glm::vec3, glm::vec3>> getVertices() const
    {
        return _bouquet->getVertices();
    };
    std::map<std::string, Eigen::MatrixXf> proximityMatrix();
    glm::mat4x4 _transform{};

private:
    std::map<Bouquet *, std::vector<int>> newMatrix(std::map<Bouquet *, std::vector<int>> const &prevAllowed, Eigen::MatrixXi const &totalCollisions, std::map<Bouquet *, int> const &rowOffsets);
    std::map<Bouquet *, std::vector<std::vector<int>>> newMatrixTest(std::map<Bouquet *, std::vector<std::vector<int>>> const &prevAllowed, Eigen::MatrixXi const &totalCollisions, std::map<Bouquet *, int> const &rowOffsets);
    std::map<Bouquet *, std::vector<int>> AllowedRotamerMatrices(std::map<Bouquet *, std::vector<int>> rotamersStepN, bool top = false);
    std::map<Bouquet *, std::vector<std::vector<int>>> AllowedRotamerMatricesTest(std::map<Bouquet *, std::vector<std::vector<int>>> rotamersStepN);
    std::map<Bouquet *, std::vector<int>> FirstRotamerMatrices(std::vector<Bouquet *> resChain, bool top = false);
    std::map<Bouquet *, std::vector<std::vector<int>>> FirstRotamerMatricesTest(std::vector<Bouquet *> resChain, bool top = false);
    Instance *_instMain{};
    Instance *_instSec{};
    std::string _mainChain{};
    std::string _secChain{};
    std::map<ResidueId, std::map<Atom *, std::vector<glm::vec3>>> _resBouquet{};
    AtomGroup *_group;
    std::vector<Parameter *> _params;
    RotamerLibrary *_lib;
    RotamerMap *Rot;
    std::map<int, RotamerMap> _RotMem;
    std::map<std::string, Eigen::MatrixXf> _proximityMatrices{};
    std::map<std::string, std::vector<Eigen::MatrixXf>> _proximityMatricesTop{};
    Bouquet *_bouquet;
    parameter _mode;
    glm::vec3 _axisMain{};
    glm::vec3 _axisSecondary{};
    glm::vec3 _y{};
    glm::vec3 _z{};
    glm::vec3 _normal{};
    float _memoryY{0};
    float _memoryX{0};
    bool _referential{false};
    bool _map{false};
};
#endif
